package api

import (
	"encoding/json"
	"errors"
	"io"
	"log"
	"net/http"
	"strings"

	"cleansofttissue/server/internal/auth"
	"cleansofttissue/server/internal/battle"
	"cleansofttissue/server/internal/config"
	"cleansofttissue/server/internal/match"
	"cleansofttissue/server/internal/shop"
	"cleansofttissue/server/internal/store"
)

const maxRequestBytes = 1 << 20

//Server封装全部HTTP业务路由，JWT鉴权与请求幂等处理
type Server struct {
	cfg          *config.Config
	store        *store.Store
	authService  *auth.Service
	matchService *match.Service
	mux          *http.ServeMux
}

//NewServer装配全部REST端点并返回HTTP处理器
func NewServer(cfg *config.Config, dataStore *store.Store, authService *auth.Service, matchService *match.Service) *Server {
	s := &Server{
		cfg:          cfg,
		store:        dataStore,
		authService:  authService,
		matchService: matchService,
		mux:          http.NewServeMux(),
	}
	s.registerRoutes()
	return s
}

//ServeHTTP实现http.Handler接口
func (s *Server) ServeHTTP(writer http.ResponseWriter, request *http.Request) {
	s.mux.ServeHTTP(writer, request)
}

//registerRoutes注册全部M0至M2 HTTP端点
func (s *Server) registerRoutes() {
	s.mux.HandleFunc("/health", s.handleHealth)
	s.mux.HandleFunc("/api/debug/simulate", s.handleSimulate)

	s.mux.HandleFunc("/api/auth/guest", s.handleGuestLogin)
	s.mux.HandleFunc("/api/auth/steam", s.handleSteamStub)
	s.mux.HandleFunc("/api/user/profile", s.withAuth(s.handleUpdateProfile))

	s.mux.HandleFunc("/api/match/start", s.withAuth(s.handleMatchStart))
	s.mux.HandleFunc("/api/match/watch_done", s.withAuth(s.handleWatchDone))
	s.mux.HandleFunc("/api/match/abandon", s.withAuth(s.handleAbandon))
	s.mux.HandleFunc("/api/match/", s.withAuth(s.handleGetMatch))

	s.mux.HandleFunc("/api/build/roll", s.withAuth(s.handleBuildRoll))
	s.mux.HandleFunc("/api/build/freeze", s.withAuth(s.handleBuildFreeze))
	s.mux.HandleFunc("/api/build/buy", s.withAuth(s.handleBuildBuy))
	s.mux.HandleFunc("/api/build/sell", s.withAuth(s.handleBuildSell))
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
		},
	})
}

//handleSimulate按演武测试请求执行一次权威战斗演算并返回战报剧本
func (s *Server) handleSimulate(writer http.ResponseWriter, request *http.Request) {
	if request.Method != http.MethodPost {
		writeJSON(writer, http.StatusMethodNotAllowed, map[string]string{"error": "method not allowed"})
		return
	}
	simulateRequest := &battle.Request{}
	if !decodeJSONBody(writer, request, simulateRequest) {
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
	replayJSON, err := s.matchService.GetBattleReplay(battleID)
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

//handleHistoryMatches查询近期对局与战报列表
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
	writeJSON(writer, http.StatusOK, map[string]interface{}{"matches": items})
}

//tryServeIdempotent检查幂等表并重放历史响应
func (s *Server) tryServeIdempotent(writer http.ResponseWriter, userID string, requestID string, endpoint string) bool {
	if strings.TrimSpace(requestID) == "" {
		return false
	}
	record, found, err := s.store.GetIdempotency(userID, requestID, endpoint)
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

//writeAndCacheJSON写出JSON响应并在存在request_id时缓存幂等快照
func (s *Server) writeAndCacheJSON(writer http.ResponseWriter, userID string, requestID string, endpoint string, statusCode int, payload interface{}) {
	rawBytes, err := json.Marshal(payload)
	if err != nil {
		writeJSON(writer, http.StatusInternalServerError, map[string]string{"error": "encode response failed"})
		return
	}
	if strings.TrimSpace(requestID) != "" {
		_ = s.store.SaveIdempotency(userID, requestID, endpoint, statusCode, string(rawBytes))
	}
	writer.Header().Set("Content-Type", "application/json; charset=utf-8")
	writer.WriteHeader(statusCode)
	_, _ = writer.Write(rawBytes)
}

//mapMatchErrorStatus把业务错误映射为标准HTTP状态码
func mapMatchErrorStatus(err error) int {
	switch {
	case errors.Is(err, store.ErrNotFound):
		return http.StatusNotFound
	case errors.Is(err, match.ErrVersionConflict), errors.Is(err, match.ErrInvalidPhase), errors.Is(err, match.ErrActiveMatchExists):
		return http.StatusConflict
	case errors.Is(err, shop.ErrInvalidSlot), errors.Is(err, shop.ErrSlotAlreadySold),
		errors.Is(err, shop.ErrNotEnoughGold), errors.Is(err, shop.ErrAlreadyMaxStar),
		errors.Is(err, shop.ErrOccultismFull), errors.Is(err, shop.ErrItemNotOwned),
		errors.Is(err, shop.ErrInvalidItemKind), errors.Is(err, match.ErrUnsupportedMode):
		return http.StatusBadRequest
	default:
		return http.StatusInternalServerError
	}
}

//decodeJSONBody按大小上限读取并解析请求体JSON
func decodeJSONBody(writer http.ResponseWriter, request *http.Request, target interface{}) bool {
	body, err := io.ReadAll(io.LimitReader(request.Body, maxRequestBytes))
	if err != nil {
		writeJSON(writer, http.StatusBadRequest, map[string]string{"error": "read body failed"})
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
