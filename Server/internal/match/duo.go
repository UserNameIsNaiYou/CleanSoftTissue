package match

import (
	"encoding/json"
	"errors"
	"fmt"
	"log"
	"strings"
	"time"

	"cleansofttissue/server/internal/battle"
	"cleansofttissue/server/internal/shop"
	"cleansofttissue/server/internal/store"
)

const (
	ModeDuo               = "duo"
	StateWaiting          = "waiting"
	RoomStatusWaiting     = "waiting"
	RoomStatusInMatch     = "in_match"
	RoomStatusClosed      = "closed"
	DuoDefaultMaxLives    = 6
	DuoDefaultTurnSeconds = 60
	DuoGraceMillis        = 3000
	DuoWatchWindowMillis  = 45000
	roomCodeAlphabet      = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
)

//双人房间与实时对局业务错误
var (
	ErrRoomNotFound   = errors.New("room not found")
	ErrRoomNotWaiting = errors.New("room is no longer accepting players")
	ErrRoomFull       = errors.New("room is already full")
	ErrRoomNotHost    = errors.New("only room host can start the duo match")
	ErrRoomNeedsGuest = errors.New("waiting for opponent to join the room")
	ErrRoomSelfJoin   = errors.New("cannot join your own room as opponent")
)

//RoomSettings表示双人房创建时保存的规则参数
type RoomSettings struct {
	MaxLives        int `json:"max_lives"`
	TurnDurationSec int `json:"turn_duration_sec"`
}

//RoomView表示下发给客户端展示的双人房完整状态
type RoomView struct {
	RoomCode         string `json:"room_code"`
	Status           string `json:"status"`
	HostUserID       string `json:"host_user_id"`
	HostDisplayName  string `json:"host_display_name"`
	GuestUserID      string `json:"guest_user_id"`
	GuestDisplayName string `json:"guest_display_name"`
	MatchID          string `json:"match_id"`
	MaxLives         int    `json:"max_lives"`
	TurnDurationSec  int    `json:"turn_duration_sec"`
	IsHost           bool   `json:"is_host"`
	CanStart         bool   `json:"can_start"`
}

//MatchChangedEvent表示通过WebSocket推送的双人对局变更通知
type MatchChangedEvent struct {
	MatchID       string `json:"match_id"`
	Version       int    `json:"version"`
	State         string `json:"state"`
	Turn          int    `json:"turn"`
	TurnEndUnixMs int64  `json:"turn_end_unix_ms"`
	OpponentReady bool   `json:"opponent_ready"`
	BattleID      string `json:"battle_id,omitempty"`
}

//CreateRoom创建4位房间码好友双人房
func (s *Service) CreateRoom(userID string, maxLives int, turnDurationSec int) (*RoomView, string, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	if existingID, err := s.store.FindActiveMatchID(userID); err != nil {
		return nil, "", err
	} else if existingID != "" {
		return nil, existingID, ErrActiveMatchExists
	}

	//若玩家此前已在某等待房中，先自动退房避免脏房间堆积
	if prevRoom, err := s.store.FindWaitingRoomForUser(userID); err == nil && prevRoom != nil {
		s.leaveRoomLocked(userID, prevRoom)
	}

	if maxLives <= 0 {
		maxLives = DuoDefaultMaxLives
	}
	if maxLives < 1 {
		maxLives = 1
	}
	if maxLives > 20 {
		maxLives = 20
	}
	if turnDurationSec <= 0 {
		turnDurationSec = DuoDefaultTurnSeconds
	}
	if turnDurationSec < 15 {
		turnDurationSec = 15
	}
	if turnDurationSec > 300 {
		turnDurationSec = 300
	}

	settingsBytes, err := json.Marshal(RoomSettings{
		MaxLives:        maxLives,
		TurnDurationSec: turnDurationSec,
	})
	if err != nil {
		return nil, "", err
	}

	roomCode, err := s.generateUniqueRoomCodeLocked()
	if err != nil {
		return nil, "", err
	}

	now := time.Now().UnixMilli()
	room := &store.RoomRecord{
		RoomCode:     roomCode,
		HostUserID:   userID,
		GuestUserID:  "",
		MatchID:      "",
		SettingsJSON: string(settingsBytes),
		Status:       RoomStatusWaiting,
		CreatedAt:    now,
		UpdatedAt:    now,
	}
	if err := s.store.CreateRoom(room); err != nil {
		return nil, "", err
	}

	view := s.makeRoomViewLocked(room, userID)
	s.notifyRoomUpdatedLocked(room)
	return view, "", nil
}

//JoinRoom按4位房间码加入好友双人房
func (s *Service) JoinRoom(userID string, rawRoomCode string) (*RoomView, string, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	code := strings.ToUpper(strings.TrimSpace(rawRoomCode))
	if code == "" {
		return nil, "", ErrRoomNotFound
	}

	if existingID, err := s.store.FindActiveMatchID(userID); err != nil {
		return nil, "", err
	} else if existingID != "" {
		return nil, existingID, ErrActiveMatchExists
	}

	room, err := s.store.GetRoom(code)
	if errors.Is(err, store.ErrNotFound) {
		return nil, "", ErrRoomNotFound
	}
	if err != nil {
		return nil, "", err
	}
	if room.Status != RoomStatusWaiting {
		return nil, "", ErrRoomNotWaiting
	}
	if room.HostUserID == userID {
		return nil, "", ErrRoomSelfJoin
	}
	if room.GuestUserID != "" && room.GuestUserID != userID {
		return nil, "", ErrRoomFull
	}

	if prevRoom, err := s.store.FindWaitingRoomForUser(userID); err == nil && prevRoom != nil && prevRoom.RoomCode != room.RoomCode {
		s.leaveRoomLocked(userID, prevRoom)
	}

	room.GuestUserID = userID
	room.UpdatedAt = time.Now().UnixMilli()
	if err := s.store.UpdateRoom(room); err != nil {
		return nil, "", err
	}

	s.notifyRoomUpdatedLocked(room)
	return s.makeRoomViewLocked(room, userID), "", nil
}

//GetCurrentRoom查询玩家当前所在的未开局等待房
func (s *Service) GetCurrentRoom(userID string) (*RoomView, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	room, err := s.store.FindWaitingRoomForUser(userID)
	if err != nil {
		return nil, err
	}
	if room == nil {
		return nil, nil
	}
	return s.makeRoomViewLocked(room, userID), nil
}

//LeaveRoom退出当前等待中的双人房间
func (s *Service) LeaveRoom(userID string, rawRoomCode string) (*RoomView, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	var room *store.RoomRecord
	var err error
	code := strings.ToUpper(strings.TrimSpace(rawRoomCode))
	if code != "" {
		room, err = s.store.GetRoom(code)
		if errors.Is(err, store.ErrNotFound) {
			return nil, ErrRoomNotFound
		}
		if err != nil {
			return nil, err
		}
	} else {
		room, err = s.store.FindWaitingRoomForUser(userID)
		if err != nil {
			return nil, err
		}
		if room == nil {
			return nil, nil
		}
	}

	if room.HostUserID != userID && room.GuestUserID != userID {
		return nil, ErrRoomNotFound
	}

	s.leaveRoomLocked(userID, room)
	return s.makeRoomViewLocked(room, userID), nil
}

//StartRoomMatch由房主正式开启双人1v1实时对局并同步推送给双方
func (s *Service) StartRoomMatch(userID string, rawRoomCode string) (*MatchPayload, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	code := strings.ToUpper(strings.TrimSpace(rawRoomCode))
	room, err := s.store.GetRoom(code)
	if errors.Is(err, store.ErrNotFound) {
		return nil, ErrRoomNotFound
	}
	if err != nil {
		return nil, err
	}
	if room.Status != RoomStatusWaiting {
		return nil, ErrRoomNotWaiting
	}
	if room.HostUserID != userID {
		return nil, ErrRoomNotHost
	}
	if room.GuestUserID == "" {
		return nil, ErrRoomNeedsGuest
	}
	if hostActiveID, err := s.store.FindActiveMatchID(room.HostUserID); err != nil {
		return nil, err
	} else if hostActiveID != "" {
		return nil, ErrActiveMatchExists
	}
	if guestActiveID, err := s.store.FindActiveMatchID(room.GuestUserID); err != nil {
		return nil, err
	} else if guestActiveID != "" {
		return nil, ErrActiveMatchExists
	}

	settings := parseRoomSettings(room.SettingsJSON)
	now := time.Now().UnixMilli()
	matchID := generateID("mtc")
	turnEndMs := now + int64(settings.TurnDurationSec)*1000

	hostBuild := s.shopEngine.NewInitialBuild(randomUint64())
	guestBuild := s.shopEngine.NewInitialBuild(randomUint64())
	hostBuildBytes, err := json.Marshal(hostBuild)
	if err != nil {
		return nil, err
	}
	guestBuildBytes, err := json.Marshal(guestBuild)
	if err != nil {
		return nil, err
	}

	matchRecord := &store.MatchRecord{
		ID:              matchID,
		Mode:            ModeDuo,
		State:           StateBuild,
		CurrentTurn:     1,
		MaxLives:        settings.MaxLives,
		TargetVictories: 0,
		TurnDurationSec: settings.TurnDurationSec,
		TurnEndUnixMs:   turnEndMs,
		CreatedAt:       now,
		UpdatedAt:       now,
	}
	hostPart := &store.ParticipationRecord{
		ID:        generateID("prt"),
		MatchID:   matchID,
		UserID:    room.HostUserID,
		State:     StateBuild,
		Lives:     settings.MaxLives,
		Victories: 0,
		Losses:    0,
		BuildJSON: string(hostBuildBytes),
		Version:   1,
		UpdatedAt: now,
	}
	guestPart := &store.ParticipationRecord{
		ID:        generateID("prt"),
		MatchID:   matchID,
		UserID:    room.GuestUserID,
		State:     StateBuild,
		Lives:     settings.MaxLives,
		Victories: 0,
		Losses:    0,
		BuildJSON: string(guestBuildBytes),
		Version:   1,
		UpdatedAt: now,
	}
	room.MatchID = matchID
	room.Status = RoomStatusInMatch
	room.UpdatedAt = now

	if err := s.store.CreateDuoMatchWithParticipations(matchRecord, hostPart, guestPart, room); err != nil {
		return nil, err
	}

	s.notifyRoomUpdatedLocked(room)
	s.notifyDuoMatchChangedLocked(matchRecord, []*store.ParticipationRecord{hostPart, guestPart}, "")

	hostName := s.lookupUserName(room.HostUserID)
	return s.makePayload(matchRecord, hostPart, hostBuild, hostName), nil
}

//RunDuoTimeoutLoop定期扫描超时+3秒宽限的双人对局并定期清理过期缓存数据
func (s *Service) RunDuoTimeoutLoop(stopCh <-chan struct{}) {
	ticker := time.NewTicker(1 * time.Second)
	pruneTicker := time.NewTicker(30 * time.Minute)
	defer ticker.Stop()
	defer pruneTicker.Stop()

	for {
		select {
		case <-stopCh:
			return
		case <-ticker.C:
			s.processExpiredDuoMatches()
		case <-pruneTicker.C:
			s.store.PruneStaleData()
		}
	}
}

//processExpiredDuoMatches推进所有到达倒计时截止点的双人对局
func (s *Service) processExpiredDuoMatches() {
	now := time.Now().UnixMilli()
	//宽限3秒后触发强制锁阵；watch阶段直接使用turn_end_unix_ms截止点
	candidates, err := s.store.ListExpiredDuoMatches(now)
	if err != nil || len(candidates) == 0 {
		return
	}

	s.mu.Lock()
	defer s.mu.Unlock()

	for _, candidate := range candidates {
		parts, err := s.store.GetMatchParticipations(candidate.ID)
		if err != nil || len(parts) < 2 {
			continue
		}
		//重新读取最新记录防止并发已推进
		matchRec, _, err := s.store.GetMatchAndParticipation(candidate.ID, parts[0].UserID)
		if err != nil || matchRec == nil {
			continue
		}
		if matchRec.State == StateBuild {
			if matchRec.TurnEndUnixMs <= 0 || now < matchRec.TurnEndUnixMs+DuoGraceMillis {
				continue
			}
			for _, part := range parts {
				if part.State == StateBuild {
					part.State = StateWaiting
				}
			}
			if _, err := s.resolveDuoBattleLocked(matchRec, parts); err != nil {
				log.Printf("duo timeout auto-lock failed match=%s err=%v", matchRec.ID, err)
			} else {
				log.Printf("duo timeout auto-locked match=%s turn=%d", matchRec.ID, matchRec.CurrentTurn)
			}
		} else if matchRec.State == StateWatch {
			if matchRec.TurnEndUnixMs <= 0 || now < matchRec.TurnEndUnixMs {
				continue
			}
			if err := s.advanceDuoAfterWatchLocked(matchRec, parts); err != nil {
				log.Printf("duo watch timeout advance failed match=%s err=%v", matchRec.ID, err)
			} else {
				log.Printf("duo watch timeout advanced match=%s state=%s turn=%d", matchRec.ID, matchRec.State, matchRec.CurrentTurn)
			}
		}
	}
}

//endTurnDuoLocked处理双人模式下的锁阵就绪与双人同桌开战
func (s *Service) endTurnDuoLocked(userID string, matchRecord *store.MatchRecord, participation *store.ParticipationRecord, buildState *shop.BuildState, userName string) (*EndTurnResponse, error) {
	parts, err := s.store.GetMatchParticipations(matchRecord.ID)
	if err != nil || len(parts) < 2 {
		return nil, fmt.Errorf("duo participations incomplete")
	}

	var selfPart, oppPart *store.ParticipationRecord
	for _, p := range parts {
		if p.UserID == userID {
			selfPart = p
		} else {
			oppPart = p
		}
	}
	if selfPart == nil || oppPart == nil {
		return nil, store.ErrNotFound
	}

	now := time.Now().UnixMilli()
	resolvedChoice := s.shopEngine.AutoResolvePendingChoice(buildState)
	resolvedTurnEnd := s.shopEngine.ApplyTurnEndEffects(buildState)
	if resolvedChoice || resolvedTurnEnd {
		raw, err := json.Marshal(buildState)
		if err != nil {
			return nil, err
		}
		selfPart.BuildJSON = string(raw)
	}
	selfPart.State = StateWaiting
	selfPart.Version++
	selfPart.UpdatedAt = now
	matchRecord.UpdatedAt = now

	if oppPart.State == StateWaiting {
		battleID, err := s.resolveDuoBattleLocked(matchRecord, parts)
		if err != nil {
			return nil, err
		}
		updatedBuild := &shop.BuildState{}
		if err := json.Unmarshal([]byte(selfPart.BuildJSON), updatedBuild); err == nil {
			s.shopEngine.NormalizeBuildState(updatedBuild)
			buildState = updatedBuild
		}
		payload := s.makePayload(matchRecord, selfPart, buildState, userName)
		return &EndTurnResponse{
			State:    selfPart.State,
			BattleID: battleID,
			Match:    payload.Match,
			Build:    payload.Build,
			Version:  payload.Version,
		}, nil
	}

	if err := s.store.SaveDuoMatchState(matchRecord, parts, nil); err != nil {
		return nil, err
	}
	s.notifyDuoMatchChangedLocked(matchRecord, parts, "")

	payload := s.makePayload(matchRecord, selfPart, buildState, userName)
	return &EndTurnResponse{
		State:    selfPart.State,
		BattleID: selfPart.LastBattleID,
		Match:    payload.Match,
		Build:    payload.Build,
		Version:  payload.Version,
	}, nil
}

//resolveDuoBattleLocked当双方均锁阵或倒计时结束时演算双人1v1权威战报并推送给双方
func (s *Service) resolveDuoBattleLocked(matchRecord *store.MatchRecord, parts []*store.ParticipationRecord) (string, error) {
	if len(parts) < 2 {
		return "", fmt.Errorf("duo battle requires 2 participants")
	}

	//优先以房主作为Attacker（Myself），客方作为Defender（Enemy）
	attackerPart := parts[0]
	defenderPart := parts[1]
	if room, err := s.store.FindRoomByMatchID(matchRecord.ID); err == nil && room != nil {
		if parts[1].UserID == room.HostUserID {
			attackerPart = parts[1]
			defenderPart = parts[0]
		}
	}

	attackerBuild := &shop.BuildState{}
	defenderBuild := &shop.BuildState{}
	if err := json.Unmarshal([]byte(attackerPart.BuildJSON), attackerBuild); err != nil {
		return "", fmt.Errorf("decode attacker build failed: %w", err)
	}
	if err := json.Unmarshal([]byte(defenderPart.BuildJSON), defenderBuild); err != nil {
		return "", fmt.Errorf("decode defender build failed: %w", err)
	}
	s.shopEngine.NormalizeBuildState(attackerBuild)
	s.shopEngine.NormalizeBuildState(defenderBuild)
	//双人备战超时自动锁阵兜底：若玩家仍未选道体则自动择定第1项，并补齐OnTurnEnd商店秘术。
	s.shopEngine.AutoResolvePendingChoice(attackerBuild)
	s.shopEngine.AutoResolvePendingChoice(defenderBuild)
	s.shopEngine.ApplyTurnEndEffects(attackerBuild)
	s.shopEngine.ApplyTurnEndEffects(defenderBuild)

	attackerName := s.lookupUserName(attackerPart.UserID)
	defenderName := s.lookupUserName(defenderPart.UserID)
	myselfUnits := s.shopEngine.ToBattleTeamUnitsForSide(attackerBuild, attackerName, battle.TeamMyself)
	enemyUnits := s.shopEngine.ToBattleTeamUnitsForSide(defenderBuild, defenderName, battle.TeamEnemy)

	battleSeed := int64(randomUint64() & 0x001fffffffffffff)
	if battleSeed == 0 {
		battleSeed = time.Now().UnixMilli()
	}
	battleReq := &battle.Request{
		ProtocolVersion: battle.ProtocolVersion,
		Seed:            battleSeed,
		RoundCap:        battle.MaxRoundLimit,
		Teams: map[string][]battle.UnitInput{
			string(battle.TeamMyself): myselfUnits,
			string(battle.TeamEnemy):  enemyUnits,
		},
	}

	packet, err := battle.Simulate(s.cfg, battleReq)
	if err != nil {
		return "", fmt.Errorf("simulate duo battle failed: %w", err)
	}

	//双人战后结算出口强制清空临场反制符TempModifiers，并写回道体兜底与回合末收益。
	s.shopEngine.ClearTempModifiers(attackerBuild)
	s.shopEngine.ClearTempModifiers(defenderBuild)
	attackerRaw, err := json.Marshal(attackerBuild)
	if err != nil {
		return "", err
	}
	defenderRaw, err := json.Marshal(defenderBuild)
	if err != nil {
		return "", err
	}
	attackerPart.BuildJSON = string(attackerRaw)
	defenderPart.BuildJSON = string(defenderRaw)

	if packet.Result.Draw {
		//平局：双方均不扣心不涨胜场，避免把平局误判成对手获胜。
		packet.Result.MyselfVictoriesDelta = 0
		packet.Result.MyselfLivesDelta = 0
	} else if packet.Result.Winner == battle.TeamMyself {
		attackerPart.Victories++
		defenderPart.Losses++
		if defenderPart.Lives > 0 {
			defenderPart.Lives--
		}
		packet.Result.MyselfVictoriesDelta = 1
		packet.Result.MyselfLivesDelta = 0
	} else {
		defenderPart.Victories++
		attackerPart.Losses++
		if attackerPart.Lives > 0 {
			attackerPart.Lives--
		}
		packet.Result.MyselfVictoriesDelta = 0
		packet.Result.MyselfLivesDelta = -1
	}

	replayBytes, err := json.Marshal(packet)
	if err != nil {
		return "", err
	}

	now := time.Now().UnixMilli()
	battleRecord := &store.BattleRecord{
		ID:             packet.BattleID,
		MatchID:        matchRecord.ID,
		Turn:           matchRecord.CurrentTurn,
		AttackerUserID: attackerPart.UserID,
		DefenderUserID: defenderPart.UserID,
		Seed:           packet.Seed,
		WinnerSide:     string(packet.Result.Winner),
		ReplayJSON:     string(replayBytes),
		CreatedAt:      now,
	}

	matchRecord.State = StateWatch
	matchRecord.TurnEndUnixMs = now + DuoWatchWindowMillis
	matchRecord.UpdatedAt = now
	if attackerPart.Lives <= 0 && defenderPart.Lives > 0 {
		matchRecord.WinnerUserID = defenderPart.UserID
	} else if defenderPart.Lives <= 0 && attackerPart.Lives > 0 {
		matchRecord.WinnerUserID = attackerPart.UserID
	}

	for _, part := range parts {
		part.State = StateWatch
		part.LastBattleID = packet.BattleID
		part.Version++
		part.UpdatedAt = now
	}

	if err := s.store.SaveDuoMatchState(matchRecord, parts, battleRecord); err != nil {
		return "", err
	}

	s.notifyDuoMatchChangedLocked(matchRecord, parts, packet.BattleID)
	return packet.BattleID, nil
}

//watchDoneDuoLocked处理双人模式下的观看完毕同步与下回合推进
func (s *Service) watchDoneDuoLocked(userID string, matchRecord *store.MatchRecord, participation *store.ParticipationRecord, buildState *shop.BuildState, userName string) (*MatchPayload, error) {
	parts, err := s.store.GetMatchParticipations(matchRecord.ID)
	if err != nil || len(parts) < 2 {
		return nil, fmt.Errorf("duo participations incomplete")
	}

	var selfPart, oppPart *store.ParticipationRecord
	for _, p := range parts {
		if p.UserID == userID {
			selfPart = p
		} else {
			oppPart = p
		}
	}
	if selfPart == nil || oppPart == nil {
		return nil, store.ErrNotFound
	}
	if selfPart.State != StateWatch {
		return s.makePayload(matchRecord, selfPart, buildState, userName), nil
	}

	now := time.Now().UnixMilli()
	//若已有一方道心归零，先让本方立刻进入终局结算，待双方均确认或超时再将主记录置为finished
	if selfPart.Lives <= 0 || oppPart.Lives <= 0 {
		if s.shopEngine.ClearTempModifiers(buildState) {
			if raw, marshalErr := json.Marshal(buildState); marshalErr == nil {
				selfPart.BuildJSON = string(raw)
			}
		}
		if selfPart.Lives > 0 && oppPart.Lives <= 0 {
			matchRecord.WinnerUserID = selfPart.UserID
		} else if oppPart.Lives > 0 && selfPart.Lives <= 0 {
			matchRecord.WinnerUserID = oppPart.UserID
		}
		selfPart.State = StateFinished
		selfPart.Version++
		selfPart.UpdatedAt = now
		if oppPart.State == StateFinished || oppPart.State == StateAbandoned {
			matchRecord.State = StateFinished
			matchRecord.TurnEndUnixMs = 0
		}
		matchRecord.UpdatedAt = now
		if err := s.store.SaveDuoMatchState(matchRecord, parts, nil); err != nil {
			return nil, err
		}
		s.notifyDuoMatchChangedLocked(matchRecord, parts, "")
		return s.makePayload(matchRecord, selfPart, buildState, userName), nil
	}

	//双方均存活：若对手也已看完则一起进下回合，否则等待对手
	selfPart.State = StateWaiting
	selfPart.Version++
	selfPart.UpdatedAt = now
	if oppPart.State == StateWaiting {
		if err := s.advanceDuoAfterWatchLocked(matchRecord, parts); err != nil {
			return nil, err
		}
		//重新加载selfPart更新后的buildState
		updatedBuild := &shop.BuildState{}
		_ = json.Unmarshal([]byte(selfPart.BuildJSON), updatedBuild)
		s.shopEngine.NormalizeBuildState(updatedBuild)
		return s.makePayload(matchRecord, selfPart, updatedBuild, userName), nil
	}

	matchRecord.UpdatedAt = now
	if err := s.store.SaveDuoMatchState(matchRecord, parts, nil); err != nil {
		return nil, err
	}
	s.notifyDuoMatchChangedLocked(matchRecord, parts, "")
	return s.makePayload(matchRecord, selfPart, buildState, userName), nil
}

//advanceDuoAfterWatchLocked把双人对局从观看阶段推进至下一回合商店或终局
func (s *Service) advanceDuoAfterWatchLocked(matchRecord *store.MatchRecord, parts []*store.ParticipationRecord) error {
	now := time.Now().UnixMilli()
	someoneDead := false
	for _, p := range parts {
		if p.Lives <= 0 {
			someoneDead = true
		}
	}

	if someoneDead {
		matchRecord.State = StateFinished
		matchRecord.TurnEndUnixMs = 0
		matchRecord.UpdatedAt = now
		for _, p := range parts {
			bState := &shop.BuildState{}
			if err := json.Unmarshal([]byte(p.BuildJSON), bState); err == nil && s.shopEngine.ClearTempModifiers(bState) {
				if raw, marshalErr := json.Marshal(bState); marshalErr == nil {
					p.BuildJSON = string(raw)
				}
			}
			if p.Lives > 0 {
				matchRecord.WinnerUserID = p.UserID
			}
			if p.State != StateAbandoned {
				p.State = StateFinished
			}
			p.Version++
			p.UpdatedAt = now
		}
		if err := s.store.SaveDuoMatchState(matchRecord, parts, nil); err != nil {
			return err
		}
		s.notifyDuoMatchChangedLocked(matchRecord, parts, "")
		return nil
	}

	matchRecord.CurrentTurn++
	turnSec := matchRecord.TurnDurationSec
	if turnSec <= 0 {
		turnSec = DuoDefaultTurnSeconds
	}
	matchRecord.State = StateBuild
	matchRecord.TurnEndUnixMs = now + int64(turnSec)*1000
	matchRecord.UpdatedAt = now

	for _, p := range parts {
		bState := &shop.BuildState{}
		if err := json.Unmarshal([]byte(p.BuildJSON), bState); err != nil {
			return err
		}
		s.shopEngine.NormalizeBuildState(bState)
		s.shopEngine.ClearTempModifiers(bState)
		s.shopEngine.AdvanceTurn(bState, matchRecord.CurrentTurn)
		raw, err := json.Marshal(bState)
		if err != nil {
			return err
		}
		p.BuildJSON = string(raw)
		p.State = StateBuild
		p.Version++
		p.UpdatedAt = now
	}

	if err := s.store.SaveDuoMatchState(matchRecord, parts, nil); err != nil {
		return err
	}
	s.notifyDuoMatchChangedLocked(matchRecord, parts, "")
	return nil
}

//abandonDuoLocked处理双人模式下的中途认输并立刻判对手获胜
func (s *Service) abandonDuoLocked(userID string, matchRecord *store.MatchRecord, participation *store.ParticipationRecord, buildState *shop.BuildState, userName string) (*MatchPayload, error) {
	parts, err := s.store.GetMatchParticipations(matchRecord.ID)
	if err != nil || len(parts) < 2 {
		return nil, fmt.Errorf("duo participations incomplete")
	}

	now := time.Now().UnixMilli()
	var selfPart, oppPart *store.ParticipationRecord
	for _, p := range parts {
		if p.UserID == userID {
			selfPart = p
		} else {
			oppPart = p
		}
	}
	if selfPart == nil {
		return nil, store.ErrNotFound
	}

	selfPart.State = StateAbandoned
	selfPart.Version++
	selfPart.UpdatedAt = now

	matchRecord.State = StateFinished
	matchRecord.TurnEndUnixMs = 0
	matchRecord.UpdatedAt = now
	if oppPart != nil {
		matchRecord.WinnerUserID = oppPart.UserID
		if oppPart.State != StateAbandoned {
			oppPart.State = StateFinished
		}
		oppPart.Version++
		oppPart.UpdatedAt = now
	}

	if err := s.store.SaveDuoMatchState(matchRecord, parts, nil); err != nil {
		return nil, err
	}
	s.notifyDuoMatchChangedLocked(matchRecord, parts, "")
	return s.makePayload(matchRecord, selfPart, buildState, userName), nil
}

//enrichDuoViewLocked为双人对局视图填充倒计时，房间码与对手实时状态
func (s *Service) enrichDuoViewLocked(matchRecord *store.MatchRecord, participation *store.ParticipationRecord, view *MatchView) *shop.OpponentPreviewView {
	view.State = participation.State
	view.TurnDurationSec = matchRecord.TurnDurationSec
	view.TurnEndUnixMs = matchRecord.TurnEndUnixMs
	view.ServerUnixMs = time.Now().UnixMilli()

	if participation.State == StateFinished {
		if matchRecord.WinnerUserID == participation.UserID {
			view.Outcome = "victory"
		} else {
			view.Outcome = "defeat"
		}
	} else if participation.State == StateAbandoned {
		view.Outcome = "abandoned"
	} else {
		view.Outcome = ""
	}

	if room, err := s.store.FindRoomByMatchID(matchRecord.ID); err == nil && room != nil {
		view.RoomCode = room.RoomCode
	}

	oppName := "好友对手"
	oppLives := matchRecord.MaxLives
	oppVictories := 0
	oppState := StateBuild
	oppReady := false

	if parts, err := s.store.GetMatchParticipations(matchRecord.ID); err == nil {
		for _, p := range parts {
			if p.UserID != participation.UserID {
				oppName = s.lookupUserName(p.UserID)
				oppLives = p.Lives
				oppVictories = p.Victories
				oppState = p.State
				oppReady = (p.State == StateWaiting)
				break
			}
		}
	}

	view.OpponentName = oppName
	view.OpponentLives = oppLives
	view.OpponentMaxLives = matchRecord.MaxLives
	view.OpponentVictories = oppVictories
	view.OpponentReady = oppReady
	view.OpponentState = oppState

	statusText := "对手正在选购阵容..."
	if oppReady {
		statusText = "对手已锁定阵容，等待你确认！"
	} else if oppState == StateWatch {
		statusText = "对手正在观看战报..."
	} else if oppState == StateAbandoned {
		statusText = "对手已中途认输"
	}

	return &shop.OpponentPreviewView{
		DisplayName:     oppName,
		IsGhost:         true,
		SourceLabel:     "双人1v1",
		PetName:         fmt.Sprintf("对手道心 %d / %d  |  胜场 %d", oppLives, matchRecord.MaxLives, oppVictories),
		ActiveTrickName: statusText,
	}
}

//leaveRoomLocked执行退房或关房逻辑并推送通知
func (s *Service) leaveRoomLocked(userID string, room *store.RoomRecord) {
	if room == nil || room.Status != RoomStatusWaiting {
		return
	}
	now := time.Now().UnixMilli()
	prevGuest := room.GuestUserID
	if room.HostUserID == userID {
		room.Status = RoomStatusClosed
		room.UpdatedAt = now
		_ = s.store.UpdateRoom(room)
		s.notifyRoomUpdatedWithUsersLocked(room, []string{room.HostUserID, prevGuest})
	} else if room.GuestUserID == userID {
		room.GuestUserID = ""
		room.UpdatedAt = now
		_ = s.store.UpdateRoom(room)
		s.notifyRoomUpdatedWithUsersLocked(room, []string{room.HostUserID, prevGuest})
	}
}

//notifyRoomUpdatedLocked向房间当前成员推送room_updated事件
func (s *Service) notifyRoomUpdatedLocked(room *store.RoomRecord) {
	if room == nil {
		return
	}
	s.notifyRoomUpdatedWithUsersLocked(room, []string{room.HostUserID, room.GuestUserID})
}

//notifyRoomUpdatedWithUsersLocked按各自视角向指定成员推送room_updated事件
func (s *Service) notifyRoomUpdatedWithUsersLocked(room *store.RoomRecord, userIDs []string) {
	if s.notifier == nil || room == nil {
		return
	}
	seen := map[string]bool{}
	for _, uid := range userIDs {
		if uid == "" || seen[uid] {
			continue
		}
		seen[uid] = true
		view := s.makeRoomViewLocked(room, uid)
		s.notifier.SendToUser(uid, "room_updated", view)
	}
}

//notifyDuoMatchChangedLocked按各自视角向双人对局成员推送match_changed事件
func (s *Service) notifyDuoMatchChangedLocked(matchRecord *store.MatchRecord, parts []*store.ParticipationRecord, battleID string) {
	if s.notifier == nil || matchRecord == nil || len(parts) < 2 {
		return
	}
	for i, p := range parts {
		opp := parts[1-i]
		evt := MatchChangedEvent{
			MatchID:       matchRecord.ID,
			Version:       p.Version,
			State:         p.State,
			Turn:          matchRecord.CurrentTurn,
			TurnEndUnixMs: matchRecord.TurnEndUnixMs,
			OpponentReady: opp.State == StateWaiting,
			BattleID:      battleID,
		}
		if evt.BattleID == "" {
			evt.BattleID = p.LastBattleID
		}
		s.notifier.SendToUser(p.UserID, "match_changed", evt)
	}
}

//makeRoomViewLocked构造针对指定观看者的双人房展示视图
func (s *Service) makeRoomViewLocked(room *store.RoomRecord, viewerUserID string) *RoomView {
	settings := parseRoomSettings(room.SettingsJSON)
	hostName := s.lookupUserName(room.HostUserID)
	guestName := ""
	if room.GuestUserID != "" {
		guestName = s.lookupUserName(room.GuestUserID)
	}
	return &RoomView{
		RoomCode:         room.RoomCode,
		Status:           room.Status,
		HostUserID:       room.HostUserID,
		HostDisplayName:  hostName,
		GuestUserID:      room.GuestUserID,
		GuestDisplayName: guestName,
		MatchID:          room.MatchID,
		MaxLives:         settings.MaxLives,
		TurnDurationSec:  settings.TurnDurationSec,
		IsHost:           room.HostUserID == viewerUserID,
		CanStart:         room.Status == RoomStatusWaiting && room.HostUserID == viewerUserID && room.GuestUserID != "",
	}
}

//generateUniqueRoomCodeLocked生成不与已有房间冲突的4位大写房间码
func (s *Service) generateUniqueRoomCodeLocked() (string, error) {
	for attempt := 0; attempt < 32; attempt++ {
		rnd := randomUint64()
		var buf [4]byte
		for i := 0; i < 4; i++ {
			buf[i] = roomCodeAlphabet[int(rnd%uint64(len(roomCodeAlphabet)))]
			rnd /= uint64(len(roomCodeAlphabet))
		}
		code := string(buf[:])
		if _, err := s.store.GetRoom(code); errors.Is(err, store.ErrNotFound) {
			return code, nil
		}
	}
	return "", fmt.Errorf("failed to allocate unique room code")
}

//parseRoomSettings解析房间配置JSON并补齐默认值
func parseRoomSettings(raw string) RoomSettings {
	settings := RoomSettings{
		MaxLives:        DuoDefaultMaxLives,
		TurnDurationSec: DuoDefaultTurnSeconds,
	}
	if strings.TrimSpace(raw) != "" {
		_ = json.Unmarshal([]byte(raw), &settings)
	}
	if settings.MaxLives <= 0 {
		settings.MaxLives = DuoDefaultMaxLives
	}
	if settings.TurnDurationSec <= 0 {
		settings.TurnDurationSec = DuoDefaultTurnSeconds
	}
	return settings
}

//lookupUserName按用户编号读取昵称，查无此人时回退默认称呼
func (s *Service) lookupUserName(userID string) string {
	if userID == "" {
		return ""
	}
	if user, err := s.store.GetUser(userID); err == nil && user != nil && user.DisplayName != "" {
		return user.DisplayName
	}
	return "无名剑修"
}
