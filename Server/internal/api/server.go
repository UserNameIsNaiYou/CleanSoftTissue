package api

import (
	"encoding/json"
	"errors"
	"io"
	"log"
	"net/http"
	"strings"
	"sync"
	"time"

	"cleansofttissue/server/internal/auth"
	"cleansofttissue/server/internal/battle"
	"cleansofttissue/server/internal/config"
	"cleansofttissue/server/internal/match"
	"cleansofttissue/server/internal/shop"
	"cleansofttissue/server/internal/store"
	"cleansofttissue/server/internal/ws"
)

const (
	maxRequestBytes         = 1 << 20
	maxSimulateRequestBytes = 256 * 1024
	maxRequestIDLen         = 128
	maxConcurrentSimulates  = 4
	roomJoinMaxAttempts     = 10
	roomJoinWindow          = 60 * time.Second
)

//Server封装全部HTTP业务路由，JWT鉴权，WebSocket长连接与请求幂等处理
type Server struct {
	cfg                 *config.Config
	store               *store.Store
	authService         *auth.Service
	matchService        *match.Service
	wsHub               *ws.Hub
	mux                 *http.ServeMux
	enableDebugSimulate bool
	simSem              chan struct{}
	joinRateMu          sync.Mutex
	joinAttempts        map[string][]time.Time
}

//NewServer装配全部REST端点与WebSocket入口并返回HTTP处理器
func NewServer(cfg *config.Config, dataStore *store.Store, authService *auth.Service, matchService *match.Service, wsHub *ws.Hub, enableDebugSimulate bool) *Server {
	s := &Server{
		cfg:                 cfg,
		store:               dataStore,
		authService:         authService,
		matchService:        matchService,
		wsHub:               wsHub,
		mux:                 http.NewServeMux(),
		enableDebugSimulate: enableDebugSimulate,
		simSem:              make(chan struct{}, maxConcurrentSimulates),
		joinAttempts:        map[string][]time.Time{},
	}
	s.registerRoutes()
	return s
}

//ServeHTTP实现http.Handler接口
func (s *Server) ServeHTTP(writer http.ResponseWriter, request *http.Request) {
	s.mux.ServeHTTP(writer, request)
}

//registerRoutes注册全部M0至M4 HTTP与WebSocket端点
func (s *Server) registerRoutes() {
	s.mux.HandleFunc("/health", s.handleHealth)
	s.mux.HandleFunc("/ws", s.handleWebSocket)
	if s.enableDebugSimulate {
		s.mux.HandleFunc("/api/debug/simulate", s.handleSimulate)
	}

	s.mux.HandleFunc("/api/auth/guest", s.handleGuestLogin)
	s.mux.HandleFunc("/api/auth/steam", s.handleSteamStub)
	s.mux.HandleFunc("/api/user/profile", s.withAuth(s.handleUpdateProfile))
	s.mux.HandleFunc("/api/user/stats", s.withAuth(s.handleUserStats))

	s.mux.HandleFunc("/api/room/create", s.withAuth(s.handleRoomCreate))
	s.mux.HandleFunc("/api/room/join", s.withAuth(s.handleRoomJoin))
	s.mux.HandleFunc("/api/room/start", s.withAuth(s.handleRoomStart))
	s.mux.HandleFunc("/api/room/leave", s.withAuth(s.handleRoomLeave))
	s.mux.HandleFunc("/api/room/current", s.withAuth(s.handleRoomCurrent))

	s.mux.HandleFunc("/api/match/start", s.withAuth(s.handleMatchStart))
	s.mux.HandleFunc("/api/match/watch_done", s.withAuth(s.handleWatchDone))
	s.mux.HandleFunc("/api/match/abandon", s.withAuth(s.handleAbandon))
	s.mux.HandleFunc("/api/match/", s.withAuth(s.handleGetMatch))

	s.mux.HandleFunc("/api/build/roll", s.withAuth(s.handleBuildRoll))
	s.mux.HandleFunc("/api/build/freeze", s.withAuth(s.handleBuildFreeze))
	s.mux.HandleFunc("/api/build/buy", s.withAuth(s.handleBuildBuy))
	s.mux.HandleFunc("/api/build/sell", s.withAuth(s.handleBuildSell))
	s.mux.HandleFunc("/api/build/choose", s.withAuth(s.handleBuildChoose))
	s.mux.HandleFunc("/api/build/end_turn", s.withAuth(s.handleEndTurn))

	s.mux.HandleFunc("/api/battle/", s.withAuth(s.handleGetBattle))
	s.mux.HandleFunc("/api/history/matches", s.withAuth(s.handleHistoryMatches))
}

//authedHandler表示已通过JWT鉴权的业务处理函数
type authedHandler func(writer http.ResponseWriter, request *http.Request, claims *auth.Claims)

//withAuth校验Authorization Bearer令牌并向处理函数传入用户身份
func (s *Server) withAuth(next authedHandler) http.HandlerFunc {
	return func(writer http.ResponseWriter, request *http.Request) {
		authHeader := strings.TrimSpace(request.Header.Get("Authorization"))
		if !strings.HasPrefix(authHeader, "Bearer ") {
			writeJSON(writer, http.StatusUnauthorized, map[string]string{"error": "missing bearer token"})
			return
		}
		token := strings.TrimSpace(strings.TrimPrefix(authHeader, "Bearer "))
		claims, err := s.authService.VerifyToken(token)
		if err != nil {
			writeJSON(writer, http.StatusUnauthorized, map[string]string{"error": err.Error()})
			return
		}
		next(writer, request, claims)
	}
}

//handleHealth返回服务端与配置加载状态
func (s *Server) handleHealth(writer http.ResponseWriter, request *http.Request) {
	if request.Method != http.MethodGet {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	writeJSON(writer, http.StatusOK, map[string]interface{}{
		"status":  "ok",
		"csv_dir": s.cfg.Dir,
		"tables": map[string]int{
			"characters": len(s.cfg.Characters),
			"pets":       len(s.cfg.Pets),
			"tricks":     len(s.cfg.Tricks),
			"occultisms": len(s.cfg.Occultisms),
			"effects":    len(s.cfg.Effects),
			"pills":      len(s.cfg.Pills),
			"shopRules":  len(s.cfg.ShopRules),
			"soloStages": len(s.cfg.SoloStages),
			"daoBodies":  len(s.cfg.DaoBodies),
		},
	})
}

//handleSimulate按演武测试请求执行一次权威战斗演算并返回战报剧本（仅限开发开启且受并发与输入上限保护）
func (s *Server) handleSimulate(writer http.ResponseWriter, request *http.Request) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	select {
	case s.simSem <- struct{}{}:
		defer func() { <-s.simSem }()
	default:
		writeJSON(writer, http.StatusTooManyRequests, map[string]string{"error": "simulate concurrency limit reached"})
		return
	}

	simulateRequest := &battle.Request{}
	if !decodeJSONBodyWithLimit(writer, request, simulateRequest, maxSimulateRequestBytes) {
		return
	}
	packet, err := battle.Simulate(s.cfg, simulateRequest)
	if err != nil {
		log.Printf("simulate rejected: %v", err)
		writeJSON(writer, http.StatusBadRequest, map[string]string{"error": err.Error()})
		return
	}
	log.Printf("simulate done battle_id=%s seed=%d steps=%d reason=%s winner=%s round=%d",
		packet.BattleID, packet.Seed, len(packet.Steps), packet.Result.EndReason, packet.Result.Winner, packet.Result.EndRound)
	writeJSON(writer, http.StatusOK, packet)
}

//handleGuestLogin处理一键游客登录与续登
func (s *Server) handleGuestLogin(writer http.ResponseWriter, request *http.Request) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		DeviceID    string `json:"device_id"`
		DisplayName string `json:"display_name"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	result, err := s.authService.GuestLogin(body.DeviceID, body.DisplayName)
	if err != nil {
		writeJSON(writer, http.StatusBadRequest, map[string]string{"error": err.Error()})
		return
	}
	log.Printf("guest login ok user=%s name=%s active_match=%s", result.UserID, result.DisplayName, result.ActiveMatchID)
	writeJSON(writer, http.StatusOK, result)
}

//handleSteamStub预留M5阶段Steam票据登录入口
func (s *Server) handleSteamStub(writer http.ResponseWriter, request *http.Request) {
	writeJSON(writer, http.StatusNotImplemented, map[string]string{"error": "steam auth will be enabled in M5"})
}

//handleUpdateProfile修改当前登录玩家昵称
func (s *Server) handleUpdateProfile(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		DisplayName string `json:"display_name"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	result, err := s.authService.UpdateDisplayName(claims.UserID, body.DisplayName)
	if err != nil {
		writeJSON(writer, http.StatusBadRequest, map[string]string{"error": err.Error()})
		return
	}
	writeJSON(writer, http.StatusOK, result)
}

//handleMatchStart开启单机对局
func (s *Server) handleMatchStart(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		Mode string `json:"mode"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	payload, activeMatchID, err := s.matchService.StartMatch(claims.UserID, body.Mode)
	if errors.Is(err, match.ErrActiveMatchExists) {
		writeJSON(writer, http.StatusConflict, map[string]string{
			"error":           err.Error(),
			"active_match_id": activeMatchID,
		})
		return
	}
	if err != nil {
		writeJSON(writer, http.StatusBadRequest, map[string]string{"error": err.Error()})
		return
	}
	log.Printf("match started id=%s mode=%s user=%s", payload.Match.MatchID, payload.Match.Mode, claims.UserID)
	writeJSON(writer, http.StatusOK, payload)
}

//handleGetMatch按路径参数读取对局最新状态
func (s *Server) handleGetMatch(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodGet {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	matchID := strings.TrimSpace(strings.TrimPrefix(request.URL.Path, "/api/match/"))
	if matchID == "" || strings.Contains(matchID, "/") {
		writeJSON(writer, http.StatusBadRequest, map[string]string{"error": "invalid match id"})
		return
	}
	payload, err := s.matchService.GetMatch(claims.UserID, matchID)
	if errors.Is(err, store.ErrNotFound) {
		writeJSON(writer, http.StatusNotFound, map[string]string{"error": "match not found"})
		return
	}
	if err != nil {
		writeJSON(writer, http.StatusInternalServerError, map[string]string{"error": err.Error()})
		return
	}
	writeJSON(writer, http.StatusOK, payload)
}

//handleBuildRoll刷新商店
func (s *Server) handleBuildRoll(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		MatchID   string `json:"match_id"`
		Version   int    `json:"version"`
		RequestID string `json:"request_id"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	if s.tryServeIdempotent(writer, claims.UserID, body.RequestID, "/api/build/roll") {
		return
	}
	payload, err := s.matchService.Roll(claims.UserID, body.MatchID, body.Version)
	s.writeMatchMutationResult(writer, claims.UserID, body.RequestID, "/api/build/roll", payload, err)
}

//handleBuildFreeze冻结或解冻商店槽位
func (s *Server) handleBuildFreeze(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		MatchID   string `json:"match_id"`
		Version   int    `json:"version"`
		SlotIndex int    `json:"slot_index"`
		RequestID string `json:"request_id"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	if s.tryServeIdempotent(writer, claims.UserID, body.RequestID, "/api/build/freeze") {
		return
	}
	payload, err := s.matchService.Freeze(claims.UserID, body.MatchID, body.Version, body.SlotIndex)
	s.writeMatchMutationResult(writer, claims.UserID, body.RequestID, "/api/build/freeze", payload, err)
}

//handleBuildBuy购买商店槽位
func (s *Server) handleBuildBuy(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		MatchID   string `json:"match_id"`
		Version   int    `json:"version"`
		SlotIndex int    `json:"slot_index"`
		RequestID string `json:"request_id"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	if s.tryServeIdempotent(writer, claims.UserID, body.RequestID, "/api/build/buy") {
		return
	}
	payload, err := s.matchService.Buy(claims.UserID, body.MatchID, body.Version, body.SlotIndex)
	s.writeMatchMutationResult(writer, claims.UserID, body.RequestID, "/api/build/buy", payload, err)
}

//handleBuildSell卖出已持有灵宠，招式或秘术
func (s *Server) handleBuildSell(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		MatchID   string `json:"match_id"`
		Version   int    `json:"version"`
		ItemKind  string `json:"item_kind"`
		ItemTag   string `json:"item_tag"`
		RequestID string `json:"request_id"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	if s.tryServeIdempotent(writer, claims.UserID, body.RequestID, "/api/build/sell") {
		return
	}
	payload, err := s.matchService.Sell(claims.UserID, body.MatchID, body.Version, body.ItemKind, body.ItemTag)
	s.writeMatchMutationResult(writer, claims.UserID, body.RequestID, "/api/build/sell", payload, err)
}

//handleBuildChoose提交当前待确认的通用PendingChoice选择（如开局道体3选1）
func (s *Server) handleBuildChoose(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		MatchID   string `json:"match_id"`
		Version   int    `json:"version"`
		ChoiceID  string `json:"choice_id"`
		OptionTag string `json:"option_tag"`
		RequestID string `json:"request_id"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	if s.tryServeIdempotent(writer, claims.UserID, body.RequestID, "/api/build/choose") {
		return
	}
	payload, err := s.matchService.Choose(claims.UserID, body.MatchID, body.Version, body.ChoiceID, body.OptionTag)
	s.writeMatchMutationResult(writer, claims.UserID, body.RequestID, "/api/build/choose", payload, err)
}

//handleEndTurn锁定阵容并即时演算本回合单机战斗
func (s *Server) handleEndTurn(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		MatchID   string `json:"match_id"`
		Version   int    `json:"version"`
		RequestID string `json:"request_id"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	if s.tryServeIdempotent(writer, claims.UserID, body.RequestID, "/api/build/end_turn") {
		return
	}
	resp, err := s.matchService.EndTurn(claims.UserID, body.MatchID, body.Version)
	if err != nil {
		statusCode := mapMatchErrorStatus(err)
		if statusCode == http.StatusConflict && resp != nil {
			writeJSON(writer, statusCode, map[string]interface{}{
				"error": err.Error(),
				"match": resp.Match,
				"build": resp.Build,
			})
			return
		}
		writeJSON(writer, statusCode, map[string]string{"error": err.Error()})
		return
	}
	log.Printf("end_turn done match=%s turn=%d battle=%s lives=%d victories=%d",
		resp.Match.MatchID, resp.Match.CurrentTurn, resp.BattleID, resp.Match.Lives, resp.Match.Victories)
	s.writeAndCacheJSON(writer, claims.UserID, body.RequestID, "/api/build/end_turn", http.StatusOK, resp)
}

//handleGetBattle下发指定战报的权威FBattleReplayPacket JSON
func (s *Server) handleGetBattle(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodGet {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	battleID := strings.TrimSpace(strings.TrimPrefix(request.URL.Path, "/api/battle/"))
	if battleID == "" || strings.Contains(battleID, "/") {
		writeJSON(writer, http.StatusBadRequest, map[string]string{"error": "invalid battle id"})
		return
	}
	replayJSON, err := s.matchService.GetBattleReplayForUser(claims.UserID, battleID)
	if errors.Is(err, store.ErrNotFound) {
		writeJSON(writer, http.StatusNotFound, map[string]string{"error": "battle not found"})
		return
	}
	if err != nil {
		writeJSON(writer, http.StatusInternalServerError, map[string]string{"error": err.Error()})
		return
	}
	writer.Header().Set("Content-Type", "application/json; charset=utf-8")
	writer.WriteHeader(http.StatusOK)
	_, _ = writer.Write([]byte(replayJSON))
}

//handleWatchDone推进下一回合或进入终局结算
func (s *Server) handleWatchDone(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		MatchID string `json:"match_id"`
		Turn    int    `json:"turn"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	payload, err := s.matchService.WatchDone(claims.UserID, body.MatchID, body.Turn)
	if err != nil {
		writeJSON(writer, mapMatchErrorStatus(err), map[string]string{"error": err.Error()})
		return
	}
	log.Printf("watch_done match=%s state=%s turn=%d outcome=%s",
		payload.Match.MatchID, payload.Match.State, payload.Match.CurrentTurn, payload.Match.Outcome)
	writeJSON(writer, http.StatusOK, payload)
}

//handleAbandon中途认输并结束对局
func (s *Server) handleAbandon(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		MatchID string `json:"match_id"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	payload, err := s.matchService.Abandon(claims.UserID, body.MatchID)
	if err != nil {
		writeJSON(writer, mapMatchErrorStatus(err), map[string]string{"error": err.Error()})
		return
	}
	writeJSON(writer, http.StatusOK, payload)
}

//handleUserStats查询当前玩家随机匹配战绩，连胜与幽灵池规模
func (s *Server) handleUserStats(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodGet {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	stats, err := s.matchService.GetUserStats(claims.UserID)
	if err != nil {
		writeJSON(writer, http.StatusInternalServerError, map[string]string{"error": err.Error()})
		return
	}
	writeJSON(writer, http.StatusOK, stats)
}

//handleWebSocket校验查询参数token后建立WebSocket长连接推送事件
func (s *Server) handleWebSocket(writer http.ResponseWriter, request *http.Request) {
	token := strings.TrimSpace(request.URL.Query().Get("token"))
	if token == "" {
		authHeader := strings.TrimSpace(request.Header.Get("Authorization"))
		if strings.HasPrefix(authHeader, "Bearer ") {
			token = strings.TrimSpace(strings.TrimPrefix(authHeader, "Bearer "))
		}
	}
	claims, err := s.authService.VerifyToken(token)
	if err != nil {
		writeJSON(writer, http.StatusUnauthorized, map[string]string{"error": err.Error()})
		return
	}
	if s.wsHub == nil {
		writeJSON(writer, http.StatusServiceUnavailable, map[string]string{"error": "websocket hub unavailable"})
		return
	}
	s.wsHub.ServeClient(writer, request, claims.UserID)
}

//handleRoomCreate创建4位房间码好友双人房
func (s *Server) handleRoomCreate(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		MaxLives        int `json:"max_lives"`
		TurnDurationSec int `json:"turn_duration_sec"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	roomView, activeMatchID, err := s.matchService.CreateRoom(claims.UserID, body.MaxLives, body.TurnDurationSec)
	if errors.Is(err, match.ErrActiveMatchExists) {
		writeJSON(writer, http.StatusConflict, map[string]string{
			"error":           err.Error(),
			"active_match_id": activeMatchID,
		})
		return
	}
	if err != nil {
		writeJSON(writer, mapMatchErrorStatus(err), map[string]string{"error": err.Error()})
		return
	}
	log.Printf("room created code=%s host=%s lives=%d turnSec=%d", roomView.RoomCode, claims.UserID, roomView.MaxLives, roomView.TurnDurationSec)
	writeJSON(writer, http.StatusOK, map[string]interface{}{
		"room_code": roomView.RoomCode,
		"room":      roomView,
	})
}

//handleRoomJoin输入4位房间码加入好友双人房（按用户限流防止房间码暴力枚举）
func (s *Server) handleRoomJoin(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	if !s.allowRoomJoinAttempt(claims.UserID) {
		writeJSON(writer, http.StatusTooManyRequests, map[string]string{"error": "too many room join attempts, try again later"})
		return
	}
	var body struct {
		RoomCode string `json:"room_code"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	roomView, activeMatchID, err := s.matchService.JoinRoom(claims.UserID, body.RoomCode)
	if errors.Is(err, match.ErrActiveMatchExists) {
		writeJSON(writer, http.StatusConflict, map[string]string{
			"error":           err.Error(),
			"active_match_id": activeMatchID,
		})
		return
	}
	if err != nil {
		writeJSON(writer, mapMatchErrorStatus(err), map[string]string{"error": err.Error()})
		return
	}
	log.Printf("room joined code=%s guest=%s", roomView.RoomCode, claims.UserID)
	writeJSON(writer, http.StatusOK, map[string]interface{}{
		"room_code": roomView.RoomCode,
		"room":      roomView,
	})
}

//handleRoomStart由房主开始双人1v1实时对局
func (s *Server) handleRoomStart(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		RoomCode string `json:"room_code"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	payload, err := s.matchService.StartRoomMatch(claims.UserID, body.RoomCode)
	if err != nil {
		writeJSON(writer, mapMatchErrorStatus(err), map[string]string{"error": err.Error()})
		return
	}
	log.Printf("duo match started code=%s match=%s host=%s", body.RoomCode, payload.Match.MatchID, claims.UserID)
	writeJSON(writer, http.StatusOK, payload)
}

//handleRoomLeave离开当前等待中的双人房间
func (s *Server) handleRoomLeave(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	var body struct {
		RoomCode string `json:"room_code"`
	}
	if !decodeJSONBody(writer, request, &body) {
		return
	}
	roomView, err := s.matchService.LeaveRoom(claims.UserID, body.RoomCode)
	if err != nil {
		writeJSON(writer, mapMatchErrorStatus(err), map[string]string{"error": err.Error()})
		return
	}
	writeJSON(writer, http.StatusOK, map[string]interface{}{"room": roomView})
}

//handleRoomCurrent查询当前所在的等待房间（断线重连与轮询兜底）
func (s *Server) handleRoomCurrent(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodGet {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	roomView, err := s.matchService.GetCurrentRoom(claims.UserID)
	if err != nil {
		writeJSON(writer, http.StatusInternalServerError, map[string]string{"error": err.Error()})
		return
	}
	writeJSON(writer, http.StatusOK, map[string]interface{}{"room": roomView})
}

//handleHistoryMatches查询近期对局，战绩统计与战报列表
func (s *Server) handleHistoryMatches(writer http.ResponseWriter, request *http.Request, claims *auth.Claims) {
	if request.Method != http.MethodGet {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	items, err := s.matchService.ListHistory(claims.UserID)
	if err != nil {
		writeJSON(writer, http.StatusInternalServerError, map[string]string{"error": err.Error()})
		return
	}
	stats, err := s.matchService.GetUserStats(claims.UserID)
	if err != nil {
		writeJSON(writer, http.StatusInternalServerError, map[string]string{"error": err.Error()})
		return
	}
	writeJSON(writer, http.StatusOK, map[string]interface{}{
		"stats":   stats,
		"matches": items,
	})
}

//tryServeIdempotent检查幂等表并重放历史响应
func (s *Server) tryServeIdempotent(writer http.ResponseWriter, userID string, requestID string, endpoint string) bool {
	trimmed := strings.TrimSpace(requestID)
	if trimmed == "" || len(trimmed) > maxRequestIDLen {
		return false
	}
	record, found, err := s.store.GetIdempotency(userID, trimmed, endpoint)
	if err != nil || !found {
		return false
	}
	writer.Header().Set("Content-Type", "application/json; charset=utf-8")
	writer.WriteHeader(record.StatusCode)
	_, _ = writer.Write([]byte(record.ResponseJSON))
	return true
}

//writeMatchMutationResult统一输出商店写操作的成功与错误响应
func (s *Server) writeMatchMutationResult(writer http.ResponseWriter, userID string, requestID string, endpoint string, payload *match.MatchPayload, err error) {
	if err != nil {
		statusCode := mapMatchErrorStatus(err)
		if statusCode == http.StatusConflict && payload != nil {
			writeJSON(writer, statusCode, map[string]interface{}{
				"error": err.Error(),
				"match": payload.Match,
				"build": payload.Build,
			})
			return
		}
		writeJSON(writer, statusCode, map[string]string{"error": err.Error()})
		return
	}
	s.writeAndCacheJSON(writer, userID, requestID, endpoint, http.StatusOK, payload)
}

//writeAndCacheJSON写出JSON响应并在存在合法request_id时缓存幂等快照
func (s *Server) writeAndCacheJSON(writer http.ResponseWriter, userID string, requestID string, endpoint string, statusCode int, payload interface{}) {
	rawBytes, err := json.Marshal(payload)
	if err != nil {
		writeJSON(writer, http.StatusInternalServerError, map[string]string{"error": "encode response failed"})
		return
	}
	trimmed := strings.TrimSpace(requestID)
	if trimmed != "" && len(trimmed) <= maxRequestIDLen {
		_ = s.store.SaveIdempotency(userID, trimmed, endpoint, statusCode, string(rawBytes))
	}
	writer.Header().Set("Content-Type", "application/json; charset=utf-8")
	writer.WriteHeader(statusCode)
	_, _ = writer.Write(rawBytes)
}

//allowRoomJoinAttempt滑动窗口限制单用户60秒内加入房间尝试次数
func (s *Server) allowRoomJoinAttempt(userID string) bool {
	s.joinRateMu.Lock()
	defer s.joinRateMu.Unlock()

	now := time.Now()
	cutoff := now.Add(-roomJoinWindow)
	prev := s.joinAttempts[userID]
	kept := prev[:0]
	for _, ts := range prev {
		if ts.After(cutoff) {
			kept = append(kept, ts)
		}
	}
	if len(kept) >= roomJoinMaxAttempts {
		s.joinAttempts[userID] = kept
		return false
	}
	kept = append(kept, now)
	s.joinAttempts[userID] = kept
	return true
}

//mapMatchErrorStatus把业务错误映射为标准HTTP状态码
func mapMatchErrorStatus(err error) int {
	switch {
	case errors.Is(err, store.ErrNotFound), errors.Is(err, match.ErrRoomNotFound):
		return http.StatusNotFound
	case errors.Is(err, match.ErrVersionConflict), errors.Is(err, match.ErrInvalidPhase),
		errors.Is(err, match.ErrActiveMatchExists), errors.Is(err, match.ErrRoomNotWaiting),
		errors.Is(err, match.ErrRoomFull), errors.Is(err, shop.ErrChoiceAlreadyResolved):
		return http.StatusConflict
	case errors.Is(err, shop.ErrInvalidSlot), errors.Is(err, shop.ErrSlotAlreadySold),
		errors.Is(err, shop.ErrNotEnoughGold), errors.Is(err, shop.ErrAlreadyMaxStar),
		errors.Is(err, shop.ErrOccultismFull), errors.Is(err, shop.ErrItemNotOwned),
		errors.Is(err, shop.ErrInvalidItemKind), errors.Is(err, shop.ErrNoPendingChoice),
		errors.Is(err, shop.ErrChoiceMismatch), errors.Is(err, shop.ErrInvalidChoiceOption),
		errors.Is(err, shop.ErrPillMaxStacks), errors.Is(err, match.ErrUnsupportedMode),
		errors.Is(err, match.ErrRoomNotHost), errors.Is(err, match.ErrRoomNeedsGuest),
		errors.Is(err, match.ErrRoomSelfJoin):
		return http.StatusBadRequest
	default:
		return http.StatusInternalServerError
	}
}

//decodeJSONBody按默认大小上限读取并解析请求体JSON
func decodeJSONBody(writer http.ResponseWriter, request *http.Request, target interface{}) bool {
	return decodeJSONBodyWithLimit(writer, request, target, maxRequestBytes)
}

//decodeJSONBodyWithLimit按指定大小上限读取并解析请求体JSON
func decodeJSONBodyWithLimit(writer http.ResponseWriter, request *http.Request, target interface{}, limit int64) bool {
	body, err := io.ReadAll(io.LimitReader(request.Body, limit+1))
	if err != nil {
		writeJSON(writer, http.StatusBadRequest, map[string]string{"error": "read body failed"})
		return false
	}
	if int64(len(body)) > limit {
		writeJSON(writer, http.StatusRequestEntityTooLarge, map[string]string{"error": "request body too large"})
		return false
	}
	if len(strings.TrimSpace(string(body))) == 0 {
		return true
	}
	if err := json.Unmarshal(body, target); err != nil {
		writeJSON(writer, http.StatusBadRequest, map[string]string{"error": "invalid json body"})
		return false
	}
	return true
}

//writeJSON按状态码写出JSON响应
func writeJSON(writer http.ResponseWriter, statusCode int, payload interface{}) {
	writer.Header().Set("Content-Type", "application/json; charset=utf-8")
	writer.WriteHeader(statusCode)
	if err := json.NewEncoder(writer).Encode(payload); err != nil {
		log.Printf("write response failed: %v", err)
	}
}
