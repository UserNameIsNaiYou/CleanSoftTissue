package match

import (
	"encoding/json"
	"errors"
	"path/filepath"
	"runtime"
	"testing"
	"time"

	"cleansofttissue/server/internal/battle"
	"cleansofttissue/server/internal/config"
	"cleansofttissue/server/internal/shop"
	"cleansofttissue/server/internal/store"
)

// loadRealConfigForMatchTest加载仓库真实Game/Config/Csv目录。
func loadRealConfigForMatchTest(t *testing.T) *config.Config {
	t.Helper()
	_, file, _, ok := runtime.Caller(0)
	if !ok {
		t.Fatalf("resolve test file location failed")
	}
	csvDir := filepath.Clean(filepath.Join(filepath.Dir(file), "..", "..", "..", "Game", "Config", "Csv"))
	cfg, err := config.Load(csvDir)
	if err != nil {
		t.Fatalf("load config %s failed: %v", csvDir, err)
	}
	return cfg
}

// newTestMatchService构造带临时SQLite库的对局服务并创建测试用户。
func newTestMatchService(t *testing.T) (*Service, *store.Store, *config.Config, *shop.Engine) {
	t.Helper()
	cfg := loadRealConfigForMatchTest(t)
	dbPath := filepath.Join(t.TempDir(), "match_test.db")
	dataStore, err := store.Open(dbPath)
	if err != nil {
		t.Fatalf("open sqlite failed: %v", err)
	}
	t.Cleanup(func() {
		_ = dataStore.Close()
	})
	engine := shop.NewEngine(cfg)
	service := NewService(cfg, dataStore, engine, nil)
	return service, dataStore, cfg, engine
}

// createTestUser在临时库里注册测试玩家。
func createTestUser(t *testing.T, dataStore *store.Store, userID string, displayName string) {
	t.Helper()
	if _, err := dataStore.FindOrCreateIdentityUser("guest", "dev_"+userID, userID, displayName); err != nil {
		t.Fatalf("create user %s failed: %v", userID, err)
	}
}

// TestSoloDaoBodyChooseReconnectAndLegacyBuildJSON验证开局道体选卡、版本校验、断线恢复与旧build_json兼容。
func TestSoloDaoBodyChooseReconnectAndLegacyBuildJSON(t *testing.T) {
	service, dataStore, _, _ := newTestMatchService(t)
	createTestUser(t, dataStore, "usr_solo_1", "道体测试员")

	started, _, err := service.StartMatch("usr_solo_1", ModeSolo)
	if err != nil {
		t.Fatalf("StartMatch failed: %v", err)
	}
	if started.Build.PendingChoice == nil || len(started.Build.PendingChoice.Options) != shop.DaoBodyChoiceCount {
		t.Fatalf("expected 3-option pending choice on StartMatch, got %+v", started.Build.PendingChoice)
	}
	matchID := started.Match.MatchID
	choiceID := started.Build.PendingChoice.ChoiceID
	chosenTag := started.Build.PendingChoice.Options[1].Tag

	//断线恢复（未选道体前）：GetMatch必须下发完整的PendingChoice。
	reconnectedBefore, err := service.GetMatch("usr_solo_1", matchID)
	if err != nil {
		t.Fatalf("GetMatch before choose failed: %v", err)
	}
	if reconnectedBefore.Build.PendingChoice == nil || reconnectedBefore.Build.PendingChoice.ChoiceID != choiceID {
		t.Fatalf("reconnect before choose lost pending choice: %+v", reconnectedBefore.Build.PendingChoice)
	}

	//错误版本号应返回ErrVersionConflict。
	if _, err := service.Choose("usr_solo_1", matchID, started.Version+99, choiceID, chosenTag); !errors.Is(err, ErrVersionConflict) {
		t.Fatalf("expected ErrVersionConflict, got %v", err)
	}

	//正常选定道体。
	chosen, err := service.Choose("usr_solo_1", matchID, started.Version, choiceID, chosenTag)
	if err != nil {
		t.Fatalf("Choose failed: %v", err)
	}
	if chosen.Build.DaoBodyTag != chosenTag || chosen.Build.PendingChoice != nil {
		t.Fatalf("post-choose build mismatch: dao=%q pending=%+v", chosen.Build.DaoBodyTag, chosen.Build.PendingChoice)
	}
	if chosen.Version != started.Version+1 {
		t.Fatalf("version must increment on Choose: got %d, want %d", chosen.Version, started.Version+1)
	}

	//重复提交选择（使用最新版本号）应返回ErrChoiceAlreadyResolved并附带最新payload。
	repeatPayload, err := service.Choose("usr_solo_1", matchID, chosen.Version, choiceID, chosenTag)
	if !errors.Is(err, shop.ErrChoiceAlreadyResolved) {
		t.Fatalf("repeat choose expected ErrChoiceAlreadyResolved, got %v", err)
	}
	if repeatPayload == nil || repeatPayload.Build.DaoBodyTag != chosenTag {
		t.Fatalf("repeat choose conflict should include latest payload")
	}

	//断线恢复（已选道体后）：GetMatch必须下发已选DaoBodyTag且PendingChoice为空。
	reconnectedAfter, err := service.GetMatch("usr_solo_1", matchID)
	if err != nil {
		t.Fatalf("GetMatch after choose failed: %v", err)
	}
	if reconnectedAfter.Build.DaoBodyTag != chosenTag || reconnectedAfter.Build.PendingChoice != nil {
		t.Fatalf("reconnect after choose mismatch: dao=%q pending=%+v", reconnectedAfter.Build.DaoBodyTag, reconnectedAfter.Build.PendingChoice)
	}

	//向后兼容旧版build_json：直接往participations写入缺新字段的旧JSON并走GetMatch+EndTurn。
	matchRec, partRec, err := dataStore.GetMatchAndParticipation(matchID, "usr_solo_1")
	if err != nil {
		t.Fatalf("GetMatchAndParticipation failed: %v", err)
	}
	partRec.BuildJSON = `{"turn":1,"shop_tier":1,"gold":10,"free_rolls":1,"roll_cost":1,"hero_tag":"Unit.Character.Hero.Default","occultisms":[],"bonus_stats":{"Battle.Stat.Attack":60},"pills_consumed":1,"slots":[],"rng_state":12345}`
	if err := dataStore.SaveMatchAndParticipation(matchRec, partRec, nil); err != nil {
		t.Fatalf("save legacy build_json failed: %v", err)
	}
	legacyLoaded, err := service.GetMatch("usr_solo_1", matchID)
	if err != nil {
		t.Fatalf("GetMatch on legacy build_json failed: %v", err)
	}
	if legacyLoaded.Build.DaoBodyTag != "" || legacyLoaded.Build.PendingChoice != nil {
		t.Fatalf("legacy build_json must keep empty dao body & pending choice")
	}
	if _, err := service.EndTurn("usr_solo_1", matchID, legacyLoaded.Version); err != nil {
		t.Fatalf("EndTurn on legacy build_json failed: %v", err)
	}
}

// TestTempModifiersClearedOnSoloWatchDone验证单人/幽灵池出口（match.go WatchDone）强制清空临场反制符。
func TestTempModifiersClearedOnSoloWatchDone(t *testing.T) {
	service, dataStore, _, _ := newTestMatchService(t)
	createTestUser(t, dataStore, "usr_temp_solo", "反制单人")

	started, _, err := service.StartMatch("usr_temp_solo", ModeSolo)
	if err != nil {
		t.Fatalf("StartMatch failed: %v", err)
	}
	matchID := started.Match.MatchID
	chosen, err := service.Choose("usr_temp_solo", matchID, started.Version, started.Build.PendingChoice.ChoiceID, started.Build.PendingChoice.Options[0].Tag)
	if err != nil {
		t.Fatalf("Choose failed: %v", err)
	}

	//注入临场反制符（破妄符）与永久丹药（攻元丹），通过真实Buy购买。
	injected, err := service.MutateBuild("usr_temp_solo", matchID, chosen.Version, func(state *shop.BuildState) error {
		state.Gold = 20
		state.Slots[0] = shop.SlotState{SlotIndex: 0, ItemKind: shop.ItemKindPill, ItemTag: "Pill.Counter.AntiDodge.T2", ShopTier: 2, Price: 2}
		state.Slots[1] = shop.SlotState{SlotIndex: 1, ItemKind: shop.ItemKindPill, ItemTag: "Pill.Attack.T1", ShopTier: 1, Price: 2}
		return nil
	})
	if err != nil {
		t.Fatalf("inject slots failed: %v", err)
	}
	afterCounter, err := service.Buy("usr_temp_solo", matchID, injected.Version, 0)
	if err != nil {
		t.Fatalf("buy counter talisman failed: %v", err)
	}
	afterPerm, err := service.Buy("usr_temp_solo", matchID, afterCounter.Version, 1)
	if err != nil {
		t.Fatalf("buy permanent pill failed: %v", err)
	}
	if afterPerm.Build.TempModifiers["Battle.Stat.AntiDodge"] != 3500 {
		t.Fatalf("expected temp AntiDodge=3500, got %+v", afterPerm.Build.TempModifiers)
	}
	if afterPerm.Build.Stats.AntiDodge != 3500 {
		t.Fatalf("BuildView stats must include temp AntiDodge=3500, got %.0f", afterPerm.Build.Stats.AntiDodge)
	}

	//锁阵开战，随后走WatchDone进入第2回合。
	endResp, err := service.EndTurn("usr_temp_solo", matchID, afterPerm.Version)
	if err != nil {
		t.Fatalf("EndTurn failed: %v", err)
	}
	if endResp.BattleID == "" {
		t.Fatalf("expected battle id from EndTurn")
	}
	nextTurn, err := service.WatchDone("usr_temp_solo", matchID, 1)
	if err != nil {
		t.Fatalf("WatchDone failed: %v", err)
	}
	if nextTurn.Match.CurrentTurn != 2 || nextTurn.Match.State != StateBuild {
		t.Fatalf("expected turn 2 build phase, got turn=%d state=%s", nextTurn.Match.CurrentTurn, nextTurn.Match.State)
	}
	if len(nextTurn.Build.TempModifiers) != 0 {
		t.Fatalf("TempModifiers must be cleared after WatchDone, got %+v", nextTurn.Build.TempModifiers)
	}
	if nextTurn.Build.Stats.AntiDodge != 0 {
		t.Fatalf("AntiDodge must revert to 0 on turn 2, got %.0f", nextTurn.Build.Stats.AntiDodge)
	}
	if nextTurn.Build.BonusStats["Battle.Stat.Attack"] != 60 {
		t.Fatalf("permanent Attack bonus must persist on turn 2, got %+v", nextTurn.Build.BonusStats)
	}
}

// TestDuoTempModifiersClearedAndTimeoutAutoChoose验证双人模式战后清空临场反制符与60秒超时自动选道体兜底。
func TestDuoTempModifiersClearedAndTimeoutAutoChoose(t *testing.T) {
	service, dataStore, _, _ := newTestMatchService(t)
	createTestUser(t, dataStore, "usr_duo_host", "房主剑修")
	createTestUser(t, dataStore, "usr_duo_guest", "客方剑修")

	room, _, err := service.CreateRoom("usr_duo_host", 6, 60)
	if err != nil {
		t.Fatalf("CreateRoom failed: %v", err)
	}
	if _, _, err := service.JoinRoom("usr_duo_guest", room.RoomCode); err != nil {
		t.Fatalf("JoinRoom failed: %v", err)
	}
	hostStart, err := service.StartRoomMatch("usr_duo_host", room.RoomCode)
	if err != nil {
		t.Fatalf("StartRoomMatch failed: %v", err)
	}
	matchID := hostStart.Match.MatchID
	guestStart, err := service.GetMatch("usr_duo_guest", matchID)
	if err != nil {
		t.Fatalf("guest GetMatch failed: %v", err)
	}

	if hostStart.Build.PendingChoice == nil || guestStart.Build.PendingChoice == nil {
		t.Fatalf("both duo players must start with pending dao body choice")
	}
	hostExpectedFallback := hostStart.Build.PendingChoice.Options[0].Tag
	guestExpectedFallback := guestStart.Build.PendingChoice.Options[0].Tag

	//双方均不手动选道体，只买一张临场反制符，验证60秒备战倒计时到期后自动择定第1项且战后清空TempModifiers。
	hostWithSlot, err := service.MutateBuild("usr_duo_host", matchID, hostStart.Version, func(state *shop.BuildState) error {
		state.Gold = 15
		state.Slots[0] = shop.SlotState{SlotIndex: 0, ItemKind: shop.ItemKindPill, ItemTag: "Pill.Counter.AntiCrit.T3", ShopTier: 3, Price: 2}
		return nil
	})
	if err != nil {
		t.Fatalf("host inject slot failed: %v", err)
	}
	if _, err := service.Buy("usr_duo_host", matchID, hostWithSlot.Version, 0); err != nil {
		t.Fatalf("host buy counter failed: %v", err)
	}
	guestWithSlot, err := service.MutateBuild("usr_duo_guest", matchID, guestStart.Version, func(state *shop.BuildState) error {
		state.Gold = 15
		state.Slots[0] = shop.SlotState{SlotIndex: 0, ItemKind: shop.ItemKindPill, ItemTag: "Pill.Counter.AntiStun.T3", ShopTier: 3, Price: 3}
		return nil
	})
	if err != nil {
		t.Fatalf("guest inject slot failed: %v", err)
	}
	if _, err := service.Buy("usr_duo_guest", matchID, guestWithSlot.Version, 0); err != nil {
		t.Fatalf("guest buy counter failed: %v", err)
	}

	//把TurnEndUnixMs回拨至超时+宽限之前，触发双人超时扫描器自动锁阵与兜底选道体。
	matchRec, _, err := dataStore.GetMatchAndParticipation(matchID, "usr_duo_host")
	if err != nil {
		t.Fatalf("load duo match failed: %v", err)
	}
	parts, err := dataStore.GetMatchParticipations(matchID)
	if err != nil {
		t.Fatalf("load duo participations failed: %v", err)
	}
	matchRec.TurnEndUnixMs = time.Now().UnixMilli() - DuoGraceMillis - 1000
	if err := dataStore.SaveDuoMatchState(matchRec, parts, nil); err != nil {
		t.Fatalf("expire duo timer failed: %v", err)
	}

	service.processExpiredDuoMatches()

	hostAfterBattle, err := service.GetMatch("usr_duo_host", matchID)
	if err != nil {
		t.Fatalf("host GetMatch after timeout failed: %v", err)
	}
	guestAfterBattle, err := service.GetMatch("usr_duo_guest", matchID)
	if err != nil {
		t.Fatalf("guest GetMatch after timeout failed: %v", err)
	}

	if hostAfterBattle.Match.State != StateWatch || guestAfterBattle.Match.State != StateWatch {
		t.Fatalf("expected duo StateWatch after timeout auto-lock, got host=%s guest=%s", hostAfterBattle.Match.State, guestAfterBattle.Match.State)
	}
	if hostAfterBattle.Match.LastBattleID == "" || hostAfterBattle.Match.LastBattleID != guestAfterBattle.Match.LastBattleID {
		t.Fatalf("duo timeout battle id missing or mismatch: host=%s guest=%s", hostAfterBattle.Match.LastBattleID, guestAfterBattle.Match.LastBattleID)
	}
	//验证自动择定第1项道体且PendingChoice已清空。
	if hostAfterBattle.Build.DaoBodyTag != hostExpectedFallback || hostAfterBattle.Build.PendingChoice != nil {
		t.Fatalf("host fallback dao body mismatch: got %q pending=%v, want %q", hostAfterBattle.Build.DaoBodyTag, hostAfterBattle.Build.PendingChoice, hostExpectedFallback)
	}
	if guestAfterBattle.Build.DaoBodyTag != guestExpectedFallback || guestAfterBattle.Build.PendingChoice != nil {
		t.Fatalf("guest fallback dao body mismatch: got %q pending=%v, want %q", guestAfterBattle.Build.DaoBodyTag, guestAfterBattle.Build.PendingChoice, guestExpectedFallback)
	}
	//验证双人战后结算出口已立即强制清空TempModifiers。
	if len(hostAfterBattle.Build.TempModifiers) != 0 || len(guestAfterBattle.Build.TempModifiers) != 0 {
		t.Fatalf("duo TempModifiers must be cleared after battle: host=%+v guest=%+v", hostAfterBattle.Build.TempModifiers, guestAfterBattle.Build.TempModifiers)
	}

	//验证战报可正常读取且已正确走完战斗。
	replayJSON, err := service.GetBattleReplayForUser("usr_duo_host", hostAfterBattle.Match.LastBattleID)
	if err != nil {
		t.Fatalf("GetBattleReplayForUser failed: %v", err)
	}
	var packet battle.Packet
	if err := json.Unmarshal([]byte(replayJSON), &packet); err != nil {
		t.Fatalf("decode duo replay failed: %v", err)
	}
	if len(packet.Steps) == 0 {
		t.Fatalf("duo replay must contain battle steps")
	}

	//双方WatchDone进入第2回合，确认无任何TempModifiers残留。
	if _, err := service.WatchDone("usr_duo_host", matchID, 1); err != nil {
		t.Fatalf("host WatchDone failed: %v", err)
	}
	guestTurn2, err := service.WatchDone("usr_duo_guest", matchID, 1)
	if err != nil {
		t.Fatalf("guest WatchDone failed: %v", err)
	}
	if guestTurn2.Match.CurrentTurn != 2 || guestTurn2.Match.State != StateBuild {
		t.Fatalf("expected duo turn 2 build, got turn=%d state=%s", guestTurn2.Match.CurrentTurn, guestTurn2.Match.State)
	}
	if len(guestTurn2.Build.TempModifiers) != 0 {
		t.Fatalf("duo turn 2 must have empty TempModifiers, got %+v", guestTurn2.Build.TempModifiers)
	}
}
