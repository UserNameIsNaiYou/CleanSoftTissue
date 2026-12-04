package match

import (
	"crypto/rand"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"sync"
	"time"

	"cleansofttissue/server/internal/battle"
	"cleansofttissue/server/internal/config"
	"cleansofttissue/server/internal/shop"
	"cleansofttissue/server/internal/store"
)

const (
	ModeSolo            = "solo"
	StateBuild          = "build"
	StateWatch          = "watch"
	StateFinished       = "finished"
	StateAbandoned      = "abandoned"
	SoloMaxLives        = 5
	SoloTargetVictories = 10
)

//对局业务错误
var (
	ErrUnsupportedMode   = errors.New("unsupported match mode")
	ErrActiveMatchExists = errors.New("user already has an unfinished match")
	ErrVersionConflict   = errors.New("match state version mismatch")
	ErrInvalidPhase      = errors.New("action not allowed in current match phase")
)

//MatchView表示下发给客户端的对局元数据模型
type MatchView struct {
	MatchID         string `json:"match_id"`
	Mode            string `json:"mode"`
	State           string `json:"state"`
	CurrentTurn     int    `json:"current_turn"`
	MaxLives        int    `json:"max_lives"`
	TargetVictories int    `json:"target_victories"`
	Lives           int    `json:"lives"`
	Victories       int    `json:"victories"`
	Losses          int    `json:"losses"`
	Version         int    `json:"version"`
	LastBattleID    string `json:"last_battle_id"`
	Outcome         string `json:"outcome"`
}

//MatchPayload表示对局状态与当前商店构筑的联合响应
type MatchPayload struct {
	Match   MatchView      `json:"match"`
	Build   shop.BuildView `json:"build"`
	Version int            `json:"version"`
}

//EndTurnResponse表示锁定出战后的响应
type EndTurnResponse struct {
	State    string         `json:"state"`
	BattleID string         `json:"battle_id"`
	Match    MatchView      `json:"match"`
	Build    shop.BuildView `json:"build"`
	Version  int            `json:"version"`
}

//Service管理单机爬塔对局状态机，商店写入，战斗触发与战报归档
type Service struct {
	cfg        *config.Config
	store      *store.Store
	shopEngine *shop.Engine
	mu         sync.Mutex
}

//NewService构造对局服务
func NewService(cfg *config.Config, dataStore *store.Store, shopEngine *shop.Engine) *Service {
	return &Service{
		cfg:        cfg,
		store:      dataStore,
		shopEngine: shopEngine,
	}
}

//StartMatch开启一场新的单机游玩对局
func (s *Service) StartMatch(userID string, mode string) (*MatchPayload, string, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	if mode == "" {
		mode = ModeSolo
	}
	if mode != ModeSolo {
		return nil, "", ErrUnsupportedMode
	}

	existingID, err := s.store.FindActiveMatchID(userID)
	if err != nil {
		return nil, "", err
	}
	if existingID != "" {
		return nil, existingID, ErrActiveMatchExists
	}

	user, err := s.store.GetUser(userID)
	if err != nil {
		return nil, "", err
	}

	now := time.Now().UnixMilli()
	matchID := generateID("mtc")
	participationID := generateID("prt")
	buildState := s.shopEngine.NewInitialBuild(randomUint64())
	buildBytes, err := json.Marshal(buildState)
	if err != nil {
		return nil, "", err
	}

	matchRecord := &store.MatchRecord{
		ID:              matchID,
		Mode:            mode,
		State:           StateBuild,
		CurrentTurn:     1,
		MaxLives:        SoloMaxLives,
		TargetVictories: SoloTargetVictories,
		CreatedAt:       now,
		UpdatedAt:       now,
	}
	participation := &store.ParticipationRecord{
		ID:        participationID,
		MatchID:   matchID,
		UserID:    userID,
		State:     StateBuild,
		Lives:     SoloMaxLives,
		Victories: 0,
		Losses:    0,
		BuildJSON: string(buildBytes),
		Version:   1,
		UpdatedAt: now,
	}
	if err := s.store.CreateMatchWithParticipation(matchRecord, participation); err != nil {
		return nil, "", err
	}

	return s.makePayload(matchRecord, participation, buildState, user.DisplayName), "", nil
}

//GetMatch读取指定对局的最新权威状态
func (s *Service) GetMatch(userID string, matchID string) (*MatchPayload, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	matchRecord, participation, buildState, userName, err := s.loadContext(userID, matchID)
	if err != nil {
		return nil, err
	}
	return s.makePayload(matchRecord, participation, buildState, userName), nil
}

//MutateBuild在乐观锁校验通过后执行单次商店变更操作
func (s *Service) MutateBuild(userID string, matchID string, expectedVersion int, mutator func(*shop.BuildState) error) (*MatchPayload, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	matchRecord, participation, buildState, userName, err := s.loadContext(userID, matchID)
	if err != nil {
		return nil, err
	}
	if matchRecord.State != StateBuild || participation.State != StateBuild {
		return s.makePayload(matchRecord, participation, buildState, userName), ErrInvalidPhase
	}
	if expectedVersion > 0 && participation.Version != expectedVersion {
		return s.makePayload(matchRecord, participation, buildState, userName), ErrVersionConflict
	}

	if err := mutator(buildState); err != nil {
		return nil, err
	}

	buildBytes, err := json.Marshal(buildState)
	if err != nil {
		return nil, err
	}
	now := time.Now().UnixMilli()
	participation.BuildJSON = string(buildBytes)
	participation.Version++
	participation.UpdatedAt = now
	matchRecord.UpdatedAt = now

	if err := s.store.SaveMatchAndParticipation(matchRecord, participation, nil); err != nil {
		return nil, err
	}
	return s.makePayload(matchRecord, participation, buildState, userName), nil
}

//Roll刷新当前对局商店
func (s *Service) Roll(userID string, matchID string, expectedVersion int) (*MatchPayload, error) {
	return s.MutateBuild(userID, matchID, expectedVersion, func(state *shop.BuildState) error {
		return s.shopEngine.Roll(state)
	})
}

//Freeze切换指定商店槽位的冻结状态
func (s *Service) Freeze(userID string, matchID string, expectedVersion int, slotIndex int) (*MatchPayload, error) {
	return s.MutateBuild(userID, matchID, expectedVersion, func(state *shop.BuildState) error {
		return s.shopEngine.ToggleFreeze(state, slotIndex)
	})
}

//Buy购买指定商店槽位
func (s *Service) Buy(userID string, matchID string, expectedVersion int, slotIndex int) (*MatchPayload, error) {
	return s.MutateBuild(userID, matchID, expectedVersion, func(state *shop.BuildState) error {
		return s.shopEngine.Buy(state, slotIndex)
	})
}

//Sell卖出玩家已持有的灵宠，招式或秘术
func (s *Service) Sell(userID string, matchID string, expectedVersion int, itemKind string, itemTag string) (*MatchPayload, error) {
	return s.MutateBuild(userID, matchID, expectedVersion, func(state *shop.BuildState) error {
		return s.shopEngine.Sell(state, itemKind, itemTag)
	})
}

//EndTurn锁定当前阵容，抽取本回合单机关卡AI演算权威战报并推进至观看阶段
func (s *Service) EndTurn(userID string, matchID string, expectedVersion int) (*EndTurnResponse, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	matchRecord, participation, buildState, userName, err := s.loadContext(userID, matchID)
	if err != nil {
		return nil, err
	}
	if matchRecord.State != StateBuild || participation.State != StateBuild {
		payload := s.makePayload(matchRecord, participation, buildState, userName)
		return &EndTurnResponse{
			State:    matchRecord.State,
			BattleID: participation.LastBattleID,
			Match:    payload.Match,
			Build:    payload.Build,
			Version:  payload.Version,
		}, ErrInvalidPhase
	}
	if expectedVersion > 0 && participation.Version != expectedVersion {
		payload := s.makePayload(matchRecord, participation, buildState, userName)
		return &EndTurnResponse{
			State:    matchRecord.State,
			BattleID: participation.LastBattleID,
			Match:    payload.Match,
			Build:    payload.Build,
			Version:  payload.Version,
		}, ErrVersionConflict
	}

	myselfUnits := s.shopEngine.ToBattleTeamUnits(buildState, userName)
	enemyUnits, err := s.buildSoloStageEnemyUnits(matchRecord.CurrentTurn)
	if err != nil {
		return nil, err
	}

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
		return nil, fmt.Errorf("simulate match battle failed: %w", err)
	}

	if packet.Result.Winner == battle.TeamMyself {
		participation.Victories++
		packet.Result.MyselfVictoriesDelta = 1
		packet.Result.MyselfLivesDelta = 0
	} else {
		participation.Losses++
		if participation.Lives > 0 {
			participation.Lives--
		}
		packet.Result.MyselfVictoriesDelta = 0
		packet.Result.MyselfLivesDelta = -1
	}

	replayBytes, err := json.Marshal(packet)
	if err != nil {
		return nil, err
	}

	now := time.Now().UnixMilli()
	battleRecord := &store.BattleRecord{
		ID:             packet.BattleID,
		MatchID:        matchRecord.ID,
		Turn:           matchRecord.CurrentTurn,
		AttackerUserID: userID,
		DefenderUserID: "ai_solo",
		Seed:           packet.Seed,
		WinnerSide:     string(packet.Result.Winner),
		ReplayJSON:     string(replayBytes),
		CreatedAt:      now,
	}

	matchRecord.State = StateWatch
	matchRecord.UpdatedAt = now
	participation.State = StateWatch
	participation.LastBattleID = packet.BattleID
	participation.Version++
	participation.UpdatedAt = now

	if err := s.store.SaveMatchAndParticipation(matchRecord, participation, battleRecord); err != nil {
		return nil, err
	}

	payload := s.makePayload(matchRecord, participation, buildState, userName)
	return &EndTurnResponse{
		State:    matchRecord.State,
		BattleID: packet.BattleID,
		Match:    payload.Match,
		Build:    payload.Build,
		Version:  payload.Version,
	}, nil
}

//WatchDone在客户端播完或跳过战报后推进到下一回合商店或终局结算
func (s *Service) WatchDone(userID string, matchID string, watchedTurn int) (*MatchPayload, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	matchRecord, participation, buildState, userName, err := s.loadContext(userID, matchID)
	if err != nil {
		return nil, err
	}

	//幂等防重：客户端重复调用watch_done时直接返回最新状态
	if matchRecord.State != StateWatch {
		return s.makePayload(matchRecord, participation, buildState, userName), nil
	}
	if watchedTurn > 0 && watchedTurn < matchRecord.CurrentTurn {
		return s.makePayload(matchRecord, participation, buildState, userName), nil
	}

	now := time.Now().UnixMilli()
	if participation.Victories >= matchRecord.TargetVictories {
		matchRecord.State = StateFinished
		matchRecord.WinnerUserID = userID
		participation.State = StateFinished
	} else if participation.Lives <= 0 {
		matchRecord.State = StateFinished
		matchRecord.WinnerUserID = ""
		participation.State = StateFinished
	} else {
		matchRecord.CurrentTurn++
		s.shopEngine.AdvanceTurn(buildState, matchRecord.CurrentTurn)
		buildBytes, err := json.Marshal(buildState)
		if err != nil {
			return nil, err
		}
		participation.BuildJSON = string(buildBytes)
		matchRecord.State = StateBuild
		participation.State = StateBuild
	}

	matchRecord.UpdatedAt = now
	participation.Version++
	participation.UpdatedAt = now

	if err := s.store.SaveMatchAndParticipation(matchRecord, participation, nil); err != nil {
		return nil, err
	}
	return s.makePayload(matchRecord, participation, buildState, userName), nil
}

//Abandon中途放弃当前对局
func (s *Service) Abandon(userID string, matchID string) (*MatchPayload, error) {
	s.mu.Lock()
	defer s.mu.Unlock()

	matchRecord, participation, buildState, userName, err := s.loadContext(userID, matchID)
	if err != nil {
		return nil, err
	}
	if matchRecord.State == StateFinished || matchRecord.State == StateAbandoned {
		return s.makePayload(matchRecord, participation, buildState, userName), nil
	}

	now := time.Now().UnixMilli()
	matchRecord.State = StateAbandoned
	matchRecord.UpdatedAt = now
	participation.State = StateAbandoned
	participation.Version++
	participation.UpdatedAt = now

	if err := s.store.SaveMatchAndParticipation(matchRecord, participation, nil); err != nil {
		return nil, err
	}
	return s.makePayload(matchRecord, participation, buildState, userName), nil
}

//GetBattleReplay读取指定战报编号的原始JSON剧本
func (s *Service) GetBattleReplay(battleID string) (string, error) {
	record, err := s.store.GetBattle(battleID)
	if err != nil {
		return "", err
	}
	return record.ReplayJSON, nil
}

//ListHistory查询当前玩家近期对局历史与战报编号列表
func (s *Service) ListHistory(userID string) ([]store.MatchHistoryItem, error) {
	return s.store.ListMatchHistory(userID, 20)
}

//loadContext加载对局，参与记录，构筑账本与玩家昵称
func (s *Service) loadContext(userID string, matchID string) (*store.MatchRecord, *store.ParticipationRecord, *shop.BuildState, string, error) {
	matchRecord, participation, err := s.store.GetMatchAndParticipation(matchID, userID)
	if err != nil {
		return nil, nil, nil, "", err
	}
	buildState := &shop.BuildState{}
	if err := json.Unmarshal([]byte(participation.BuildJSON), buildState); err != nil {
		return nil, nil, nil, "", fmt.Errorf("decode build state failed: %w", err)
	}
	if buildState.BonusStats == nil {
		buildState.BonusStats = map[string]float64{}
	}
	userName := ""
	if user, err := s.store.GetUser(userID); err == nil && user != nil {
		userName = user.DisplayName
	}
	return matchRecord, participation, buildState, userName, nil
}

//makePayload组装对局与构筑联合响应
func (s *Service) makePayload(matchRecord *store.MatchRecord, participation *store.ParticipationRecord, buildState *shop.BuildState, userName string) *MatchPayload {
	outcome := ""
	if matchRecord.State == StateFinished {
		if participation.Victories >= matchRecord.TargetVictories {
			outcome = "victory"
		} else {
			outcome = "defeat"
		}
	} else if matchRecord.State == StateAbandoned {
		outcome = "abandoned"
	}

	matchView := MatchView{
		MatchID:         matchRecord.ID,
		Mode:            matchRecord.Mode,
		State:           matchRecord.State,
		CurrentTurn:     matchRecord.CurrentTurn,
		MaxLives:        matchRecord.MaxLives,
		TargetVictories: matchRecord.TargetVictories,
		Lives:           participation.Lives,
		Victories:       participation.Victories,
		Losses:          participation.Losses,
		Version:         participation.Version,
		LastBattleID:    participation.LastBattleID,
		Outcome:         outcome,
	}

	opponentPreview := s.buildSoloOpponentPreview(matchRecord.CurrentTurn)
	buildView := s.shopEngine.BuildView(buildState, userName, opponentPreview)
	return &MatchPayload{
		Match:   matchView,
		Build:   *buildView,
		Version: participation.Version,
	}
}

//findSoloStage按当前回合查找对应单机关卡，超出最大关卡时取最后一关
func (s *Service) findSoloStage(turn int) *config.SoloStageRow {
	if len(s.cfg.SoloStages) == 0 {
		return nil
	}
	for _, stage := range s.cfg.SoloStages {
		if stage.StageTurn == turn {
			return stage
		}
	}
	return s.cfg.SoloStages[len(s.cfg.SoloStages)-1]
}

//buildSoloOpponentPreview构造单机下回合对手预览信息
func (s *Service) buildSoloOpponentPreview(turn int) *shop.OpponentPreviewView {
	stage := s.findSoloStage(turn)
	if stage == nil {
		return nil
	}
	character := s.cfg.Characters[stage.CharacterTag]
	if character == nil {
		return nil
	}
	displayName := stage.DisplayName
	if displayName == "" {
		displayName = character.DisplayName
	}
	petName := ""
	if stage.PetTag != "" {
		if pet := s.cfg.Pets[stage.PetTag]; pet != nil {
			petName = pet.DisplayName
		}
	}
	trickName := ""
	if stage.ActiveTrickTag != "" {
		if trick := s.cfg.FindSkill(stage.ActiveTrickTag); trick != nil {
			trickName = trick.DisplayName
		}
	}
	return &shop.OpponentPreviewView{
		DisplayName:     displayName,
		CharacterTag:    stage.CharacterTag,
		IconPath:        character.PortraitPath,
		IsBoss:          stage.IsBoss || character.IsBoss,
		Attack:          character.Attributes[config.StatAttack],
		Defense:         character.Attributes[config.StatDefense],
		MaxHP:           character.Attributes[config.StatMaxHP],
		Speed:           character.Attributes[config.StatSpeed],
		PetName:         petName,
		ActiveTrickName: trickName,
		OccultismCount:  len(stage.OccultismTags),
	}
}

//buildSoloStageEnemyUnits把单机关卡行组装为敌方参战单位列表
func (s *Service) buildSoloStageEnemyUnits(turn int) ([]battle.UnitInput, error) {
	stage := s.findSoloStage(turn)
	if stage == nil {
		return nil, fmt.Errorf("solo stage for turn %d not found", turn)
	}
	character := s.cfg.Characters[stage.CharacterTag]
	if character == nil {
		return nil, fmt.Errorf("solo stage character %s not found", stage.CharacterTag)
	}

	displayName := stage.DisplayName
	if displayName == "" {
		displayName = character.DisplayName
	}
	normalTrick := character.NormalAttackTrickTag
	if normalTrick == "" {
		normalTrick = "Battle.Trick.Normal.Default"
	}
	skillTags := []string{normalTrick}
	activeTrick := stage.ActiveTrickTag
	if activeTrick == "" {
		activeTrick = character.ActiveTrickTag
	}
	if activeTrick != "" {
		skillTags = append(skillTags, activeTrick)
	}
	occultisms := stage.OccultismTags
	if len(occultisms) == 0 {
		occultisms = character.OccultismTags
	}
	skillTags = append(skillTags, occultisms...)
	skillTags = append(skillTags, battle.TagCounterDefault, battle.TagDeathDefault)

	visualScale := character.VisualScale
	if visualScale <= 0 {
		visualScale = 1
	}
	maxEnergy := character.MaxEnergy
	if maxEnergy <= 0 {
		maxEnergy = float64(battle.DefaultMaxEnergy)
	}

	enemyChar := battle.UnitInput{
		UnitTag:     battle.TagUnitEnemyChar,
		DisplayName: displayName,
		SpineTag:    character.SpineTag,
		VisualScale: visualScale,
		Attributes: &battle.AttributeInput{
			Attack:              character.Attributes[config.StatAttack],
			Defense:             character.Attributes[config.StatDefense],
			MaxHP:               character.Attributes[config.StatMaxHP],
			Speed:               character.Attributes[config.StatSpeed],
			MaxEnergy:           maxEnergy,
			Crit:                character.Attributes[config.StatCrit],
			Combo:               character.Attributes[config.StatCombo],
			Dodge:               character.Attributes[config.StatDodge],
			Counter:             character.Attributes[config.StatCounter],
			Stun:                character.Attributes[config.StatStun],
			LifeSteal:           character.Attributes[config.StatLifeSteal],
			AntiCrit:            character.Attributes[config.StatAntiCrit],
			AntiCombo:           character.Attributes[config.StatAntiCombo],
			AntiDodge:           character.Attributes[config.StatAntiDodge],
			AntiCounter:         character.Attributes[config.StatAntiCounter],
			AntiStun:            character.Attributes[config.StatAntiStun],
			AntiLifeSteal:       character.Attributes[config.StatAntiLifeSteal],
			CritDamageBonus:     character.Attributes[config.StatCritDamageBonus],
			CritDamageReduction: character.Attributes[config.StatCritDamageReduction],
			FinalBonus:          character.Attributes[config.StatFinalDamageBonus],
			FinalReduction:      character.Attributes[config.StatFinalDamageReduction],
			PetDamageBonus:      character.Attributes[config.StatPetDamageBonus],
			PetDamageReduction:  character.Attributes[config.StatPetDamageReduction],
			HealBonus:           character.Attributes[config.StatHealBonus],
		},
		SkillTags: skillTags,
	}

	units := []battle.UnitInput{enemyChar}
	petTag := stage.PetTag
	if petTag == "" {
		petTag = character.DefaultPetTag
	}
	if petTag != "" {
		if petRow, ok := s.cfg.Pets[petTag]; ok {
			petTrick := petRow.ActiveTrickTag
			if petTrick == "" {
				petTrick = "Battle.Trick.Pet.Default"
			}
			petScale := petRow.VisualScale
			if petScale <= 0 {
				petScale = 1
			}
			units = append(units, battle.UnitInput{
				UnitTag:     battle.TagUnitEnemyPet,
				DisplayName: petRow.DisplayName,
				SpineTag:    petRow.SpineTag,
				VisualScale: petScale,
				Attributes: &battle.AttributeInput{
					MaxHP:     1,
					MaxEnergy: float64(battle.DefaultMaxEnergy),
				},
				SkillTags: []string{petTrick},
			})
		}
	}
	return units, nil
}

//generateID生成带前缀的随机唯一编号
func generateID(prefix string) string {
	randomBytes := make([]byte, 8)
	_, _ = rand.Read(randomBytes)
	return fmt.Sprintf("%s_%d_%s", prefix, time.Now().UnixMilli(), hex.EncodeToString(randomBytes))
}

//randomUint64生成非零加密随机64位种子
func randomUint64() uint64 {
	var buf [8]byte
	if _, err := rand.Read(buf[:]); err == nil {
		value := binary.LittleEndian.Uint64(buf[:])
		if value != 0 {
			return value
		}
	}
	return uint64(time.Now().UnixNano())
}
