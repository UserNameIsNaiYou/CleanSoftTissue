package shop

import (
	"encoding/json"
	"errors"
	"math"
	"path/filepath"
	"runtime"
	"testing"

	"cleansofttissue/server/internal/battle"
	"cleansofttissue/server/internal/config"
)

// loadRealConfigForShopTest加载仓库真实Game/Config/Csv目录。
func loadRealConfigForShopTest(t *testing.T) *config.Config {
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

// assertFloatEq断言浮点数值在容差范围内相等。
func assertFloatEq(t *testing.T, label string, got float64, want float64) {
	t.Helper()
	if math.Abs(got-want) > 1e-6 {
		t.Fatalf("%s: got %.6f, want %.6f", label, got, want)
	}
}

// setSlot把测试商品放入指定槽位，便于确定性测试商店规则。
func setSlot(state *BuildState, index int, kind string, tag string, price int) {
	for len(state.Slots) <= index {
		state.Slots = append(state.Slots, SlotState{SlotIndex: len(state.Slots), Sold: true})
	}
	state.Slots[index] = SlotState{
		SlotIndex: index,
		ItemKind:  kind,
		ItemTag:   tag,
		ShopTier:  1,
		Price:     price,
		Frozen:    false,
		Sold:      false,
	}
}

// TestDaoBodyPendingChoiceAndLegacyCompat验证开局道体3选1、防重选、兜底与旧build_json兼容。
func TestDaoBodyPendingChoiceAndLegacyCompat(t *testing.T) {
	cfg := loadRealConfigForShopTest(t)
	engine := NewEngine(cfg)

	stateA := engine.NewInitialBuild(20261208)
	stateB := engine.NewInitialBuild(20261208)
	if stateA.PendingChoice == nil || stateB.PendingChoice == nil {
		t.Fatalf("initial build must create dao body pending choice")
	}
	if stateA.PendingChoice.ChoiceType != ChoiceTypeDaoBody {
		t.Fatalf("choice type: got %q, want %q", stateA.PendingChoice.ChoiceType, ChoiceTypeDaoBody)
	}
	if len(stateA.PendingChoice.Options) != DaoBodyChoiceCount {
		t.Fatalf("dao body option count: got %d, want %d", len(stateA.PendingChoice.Options), DaoBodyChoiceCount)
	}
	if stateA.PendingChoice.ChoiceID != stateB.PendingChoice.ChoiceID {
		t.Fatalf("same seed must generate deterministic choice id")
	}

	seen := map[string]bool{}
	for _, option := range stateA.PendingChoice.Options {
		if seen[option.Tag] {
			t.Fatalf("duplicate dao body option %s", option.Tag)
		}
		seen[option.Tag] = true
		if option.DisplayName == "" || option.Description == "" || option.DerivedSummary == "" || option.PenaltySummary == "" {
			t.Fatalf("dao body option %s missing metadata: %+v", option.Tag, option)
		}
	}

	//错误choice_id或非法选项应被拦截，不改变状态。
	if err := engine.Choose(stateA, "wrong_choice_id", stateA.PendingChoice.Options[0].Tag); !errors.Is(err, ErrChoiceMismatch) {
		t.Fatalf("expected ErrChoiceMismatch, got %v", err)
	}
	if err := engine.Choose(stateA, stateA.PendingChoice.ChoiceID, "DaoBody.NotInOptions"); !errors.Is(err, ErrInvalidChoiceOption) {
		t.Fatalf("expected ErrInvalidChoiceOption, got %v", err)
	}

	chosenTag := stateA.PendingChoice.Options[1].Tag
	choiceID := stateA.PendingChoice.ChoiceID
	if err := engine.Choose(stateA, choiceID, chosenTag); err != nil {
		t.Fatalf("choose valid dao body failed: %v", err)
	}
	if stateA.DaoBodyTag != chosenTag || stateA.PendingChoice != nil {
		t.Fatalf("post-choose state wrong: dao=%q pending=%v", stateA.DaoBodyTag, stateA.PendingChoice)
	}
	//重复提交返回明确已解决错误且不重复叠加。
	if err := engine.Choose(stateA, choiceID, chosenTag); !errors.Is(err, ErrChoiceAlreadyResolved) {
		t.Fatalf("expected ErrChoiceAlreadyResolved on repeat choose, got %v", err)
	}

	//兜底自动选择第1项。
	firstOption := stateB.PendingChoice.Options[0].Tag
	if !engine.AutoResolvePendingChoice(stateB) {
		t.Fatalf("AutoResolvePendingChoice should resolve pending choice")
	}
	if stateB.DaoBodyTag != firstOption || stateB.PendingChoice != nil {
		t.Fatalf("auto resolve wrong: got %q, want %q", stateB.DaoBodyTag, firstOption)
	}
	if engine.AutoResolvePendingChoice(stateB) {
		t.Fatalf("second AutoResolvePendingChoice should be no-op")
	}

	//向后兼容旧版build_json（不含dao_body_tag、pending_choice、temp_modifiers等新字段）。
	legacyJSON := `{"turn":3,"shop_tier":2,"gold":8,"free_rolls":1,"roll_cost":1,"hero_tag":"Unit.Character.Hero.Default","occultisms":[],"bonus_stats":{"Battle.Stat.Attack":120},"pills_consumed":2,"slots":[],"rng_state":99}`
	legacy := &BuildState{}
	if err := json.Unmarshal([]byte(legacyJSON), legacy); err != nil {
		t.Fatalf("unmarshal legacy build_json failed: %v", err)
	}
	engine.NormalizeBuildState(legacy)
	if legacy.DaoBodyTag != "" || legacy.PendingChoice != nil || len(legacy.TempModifiers) != 0 {
		t.Fatalf("legacy build should default new fields to empty: %+v", legacy)
	}
	view := engine.BuildView(legacy, "旧版剑修", nil)
	if view.DaoBodyTag != "" || view.PendingChoice != nil {
		t.Fatalf("legacy build view should have empty dao body and pending choice")
	}
	if units := engine.ToBattleTeamUnits(legacy, "旧版剑修"); len(units) != 1 || units[0].DaoBodyTag != "" {
		t.Fatalf("legacy build battle units unexpected: %+v", units)
	}
}

// TestDualPillsAndGoldPerTurnMaxStacks验证双面多词条丹药累加、负值保留与聚灵贪丹3层上限。
func TestDualPillsAndGoldPerTurnMaxStacks(t *testing.T) {
	cfg := loadRealConfigForShopTest(t)
	engine := NewEngine(cfg)
	state := engine.NewInitialBuild(101)
	state.Gold = 50
	state.PendingChoice = nil

	//破锋丹 + 狂雷丹 + 御灵丹：同时检验四维、六维、爆伤、灵宠增伤与负防御/负闪避。
	setSlot(state, 0, ItemKindPill, "Pill.Dual.ATK_DEF.T1", 2)
	setSlot(state, 1, ItemKindPill, "Pill.Dual.CRIT_DODGE.T2", 2)
	setSlot(state, 2, ItemKindPill, "Pill.Dual.PET_ATK.T3", 2)
	for slot := 0; slot < 3; slot++ {
		if err := engine.Buy(state, slot); err != nil {
			t.Fatalf("buy dual pill slot %d failed: %v", slot, err)
		}
	}

	assertFloatEq(t, "BonusAttack", state.BonusStats["Battle.Stat.Attack"], 160-180)
	assertFloatEq(t, "BonusDefense", state.BonusStats["Battle.Stat.Defense"], -60-90+180)
	assertFloatEq(t, "BonusCrit", state.BonusStats["Battle.Stat.Crit"], 400+900)
	assertFloatEq(t, "BonusCritDamage", state.BonusStats["Battle.Stat.CritDamageBonus"], 1500)
	assertFloatEq(t, "BonusDodge", state.BonusStats["Battle.Stat.Dodge"], -800)
	assertFloatEq(t, "BonusPetDamage", state.BonusStats["Battle.Stat.PetDamageBonus"], 2200)

	//受控负值保留至派生层：基础闪避600 + (-800) = -200。
	view := engine.BuildView(state, "试药修士", nil)
	assertFloatEq(t, "RawDodgeNegative", view.DerivedPreview.RawStats.Dodge, -200)
	assertFloatEq(t, "FinalDodgeNegative", view.Stats.Dodge, -200)

	//聚灵贪丹：每回合+1金、MaxHP-1200，最多叠加3层；第4颗必须拦截且不扣钱不扣血。
	for i := 1; i <= 3; i++ {
		setSlot(state, 0, ItemKindPill, "Pill.Dual.GOLD_HP.T2", 2)
		if err := engine.Buy(state, 0); err != nil {
			t.Fatalf("buy gold pill #%d failed: %v", i, err)
		}
		if got := engine.ExtraGoldPerTurn(state); got != i {
			t.Fatalf("ExtraGoldPerTurn after %d stacks: got %d, want %d", i, got, i)
		}
	}
	goldBeforeFourth := state.Gold
	hpBeforeFourth := state.BonusStats["Battle.Stat.MaxHP"]
	setSlot(state, 0, ItemKindPill, "Pill.Dual.GOLD_HP.T2", 2)
	if err := engine.Buy(state, 0); !errors.Is(err, ErrPillMaxStacks) {
		t.Fatalf("4th gold pill expected ErrPillMaxStacks, got %v", err)
	}
	if state.Gold != goldBeforeFourth || state.Slots[0].Sold {
		t.Fatalf("rejected 4th pill must not deduct gold or mark sold")
	}
	assertFloatEq(t, "MaxHPUnchangedAfterReject", state.BonusStats["Battle.Stat.MaxHP"], hpBeforeFourth)
	assertFloatEq(t, "MaxHP3Stacks", state.BonusStats["Battle.Stat.MaxHP"], -3600)

	//推进回合后应自动发放基础TurnGold + 3金。
	engine.AdvanceTurn(state, 2)
	rule := engine.RuleForTier(state.ShopTier)
	if state.Gold != rule.TurnGold+3 {
		t.Fatalf("turn 2 gold with 3 gold pills: got %d, want %d", state.Gold, rule.TurnGold+3)
	}
}

// TestCounterTalismanTempModifiers验证临场反制符写入TempModifiers且与永久词条隔离。
func TestCounterTalismanTempModifiers(t *testing.T) {
	cfg := loadRealConfigForShopTest(t)
	engine := NewEngine(cfg)
	state := engine.NewInitialBuild(202)
	state.Gold = 20
	state.PendingChoice = nil

	setSlot(state, 0, ItemKindPill, "Pill.Attack.T1", 2)
	setSlot(state, 1, ItemKindPill, "Pill.Counter.AntiDodge.T2", 2)
	setSlot(state, 2, ItemKindPill, "Pill.Counter.AntiCrit.T3", 2)
	setSlot(state, 3, ItemKindPill, "Pill.Counter.AntiStun.T3", 3)
	for slot := 0; slot < 4; slot++ {
		if err := engine.Buy(state, slot); err != nil {
			t.Fatalf("buy slot %d failed: %v", slot, err)
		}
	}

	//永久池只含攻元丹，不含反制符；临时池只含反制符。
	assertFloatEq(t, "PermanentAttack", state.BonusStats["Battle.Stat.Attack"], 60)
	assertFloatEq(t, "PermanentAntiDodgeZero", state.BonusStats["Battle.Stat.AntiDodge"], 0)
	assertFloatEq(t, "TempAntiDodge", state.TempModifiers["Battle.Stat.AntiDodge"], 3500)
	assertFloatEq(t, "TempAntiCrit", state.TempModifiers["Battle.Stat.AntiCrit"], 2500)
	assertFloatEq(t, "TempCritDmgRed", state.TempModifiers["Battle.Stat.CritDamageReduction"], 3000)
	assertFloatEq(t, "TempAntiStun", state.TempModifiers["Battle.Stat.AntiStun"], 3500)
	assertFloatEq(t, "TempFinalRed", state.TempModifiers["Battle.Stat.FinalDamageReduction"], 800)

	units := engine.ToBattleTeamUnits(state, "反制剑修")
	attrs := units[0].Attributes
	assertFloatEq(t, "BattleInputAntiDodge", attrs.AntiDodge, 3500)
	assertFloatEq(t, "BattleInputAntiCrit", attrs.AntiCrit, 2500)
	assertFloatEq(t, "BattleInputCritDmgRed", attrs.CritDamageReduction, 3000)
	assertFloatEq(t, "BattleInputAntiStun", attrs.AntiStun, 3500)
	assertFloatEq(t, "BattleInputFinalRed", attrs.FinalReduction, 800)

	//清空临时词条后保留永久词条。
	if !engine.ClearTempModifiers(state) {
		t.Fatalf("ClearTempModifiers should report cleared=true")
	}
	if len(state.TempModifiers) != 0 {
		t.Fatalf("TempModifiers should be empty after clear")
	}
	assertFloatEq(t, "PermanentAttackKept", state.BonusStats["Battle.Stat.Attack"], 60)
}

// TestSixShopOccultisms验证全部6张商店触发秘术的条件、星级缩放、每回合硬上限与跨回合重置。
func TestSixShopOccultisms(t *testing.T) {
	cfg := loadRealConfigForShopTest(t)
	engine := NewEngine(cfg)

	t.Run("131001_ZhaoCaiLingShu_OnTurnEnd", func(t *testing.T) {
		for _, tc := range []struct {
			star         int
			wantNextGold int
			wantHP       float64
		}{
			{star: 1, wantNextGold: 2, wantHP: 300},
			{star: 2, wantNextGold: 3, wantHP: 450},
			{star: 3, wantNextGold: 4, wantHP: 660},
		} {
			state := engine.NewInitialBuild(301)
			state.Occultisms = []OwnedItem{{ItemKind: ItemKindOccultism, Tag: "Battle.Occultism.Shop.131001", Star: tc.star}}
			//留存不足2金时不触发。
			state.Gold = 1
			engine.ApplyTurnEndEffects(state)
			if state.PendingNextTurnGold != 0 || state.BonusStats["Battle.Stat.MaxHP"] != 0 {
				t.Fatalf("star=%d should not trigger with gold=1", tc.star)
			}

			//新回合留存>=2金时触发，并验证幂等不重复触发。
			engine.AdvanceTurn(state, 2)
			state.Gold = 2
			engine.ApplyTurnEndEffects(state)
			engine.ApplyTurnEndEffects(state)
			if state.PendingNextTurnGold != tc.wantNextGold {
				t.Fatalf("star=%d next turn gold: got %d, want %d", tc.star, state.PendingNextTurnGold, tc.wantNextGold)
			}
			assertFloatEq(t, "ZhaoCaiHP", state.BonusStats["Battle.Stat.MaxHP"], tc.wantHP)

			engine.AdvanceTurn(state, 3)
			rule := engine.RuleForTier(state.ShopTier)
			if state.Gold != rule.TurnGold+tc.wantNextGold {
				t.Fatalf("star=%d turn 3 gold: got %d, want %d", tc.star, state.Gold, rule.TurnGold+tc.wantNextGold)
			}
			if state.PendingNextTurnGold != 0 {
				t.Fatalf("PendingNextTurnGold must reset after AdvanceTurn")
			}
		}
	})

	t.Run("131002_LianDanTongZi_OnBuyPillCap3", func(t *testing.T) {
		state := engine.NewInitialBuild(302)
		state.Gold = 40
		state.Occultisms = []OwnedItem{{ItemKind: ItemKindOccultism, Tag: "Battle.Occultism.Shop.131002", Star: 2}}

		//买灵宠不触发。
		setSlot(state, 0, ItemKindPet, "Unit.Pet.111001", 3)
		if err := engine.Buy(state, 0); err != nil {
			t.Fatalf("buy pet failed: %v", err)
		}
		if state.ShopTriggersThisTurn["Battle.Occultism.Shop.131002"] != 0 {
			t.Fatalf("buying pet must not trigger 131002")
		}

		//连买4颗速度丹：只触发3次（Lv2缩放150%：Atk+68或Def+53）。
		for i := 0; i < 4; i++ {
			setSlot(state, 0, ItemKindPill, "Pill.Speed.T1", 2)
			if err := engine.Buy(state, 0); err != nil {
				t.Fatalf("buy pill %d failed: %v", i, err)
			}
		}
		if got := state.ShopTriggersThisTurn["Battle.Occultism.Shop.131002"]; got != 3 {
			t.Fatalf("131002 triggers this turn: got %d, want 3", got)
		}
		atkGain := state.BonusStats["Battle.Stat.Attack"]
		defGain := state.BonusStats["Battle.Stat.Defense"]
		//每次触发要么Atk+68要么Def+53，总计恰好3次。
		matched := false
		for atkCount := 0; atkCount <= 3; atkCount++ {
			defCount := 3 - atkCount
			if atkGain == float64(atkCount)*68 && defGain == float64(defCount)*53 {
				matched = true
				break
			}
		}
		if !matched {
			t.Fatalf("unexpected Lv2 131002 gains: atk=%.0f def=%.0f", atkGain, defGain)
		}

		//下一回合重置次数，可再次触发。
		engine.AdvanceTurn(state, 2)
		setSlot(state, 0, ItemKindPill, "Pill.Speed.T1", 2)
		if err := engine.Buy(state, 0); err != nil {
			t.Fatalf("buy pill on turn 2 failed: %v", err)
		}
		if got := state.ShopTriggersThisTurn["Battle.Occultism.Shop.131002"]; got != 1 {
			t.Fatalf("turn 2 131002 triggers: got %d, want 1", got)
		}
	})

	t.Run("132001_JiFengHuoLang_OnRollEvery2Cap3", func(t *testing.T) {
		state := engine.NewInitialBuild(303)
		state.Gold = 30
		state.FreeRolls = 1
		state.Occultisms = []OwnedItem{{ItemKind: ItemKindOccultism, Tag: "Battle.Occultism.Shop.132001", Star: 3}}

		//刷新8次：第1次耗免费刷新，后7次耗金币；第2/4/6次触发（上限3次），第8次被硬上限拦住。
		for roll := 1; roll <= 8; roll++ {
			if err := engine.Roll(state); err != nil {
				t.Fatalf("roll %d failed: %v", roll, err)
			}
		}
		if state.Gold != 23 || state.GoldSpentThisTurn != 7 || state.FreeRolls != 0 {
			t.Fatalf("roll economy mismatch: gold=%d spent=%d free=%d", state.Gold, state.GoldSpentThisTurn, state.FreeRolls)
		}
		if got := state.ShopTriggersThisTurn["Battle.Occultism.Shop.132001"]; got != 3 {
			t.Fatalf("132001 trigger cap: got %d, want 3", got)
		}
		//Lv3缩放220%：每次Speed round(8*2.2)=18、Combo round(150*2.2)=330；3次共+54/+990。
		assertFloatEq(t, "JiFengSpeedLv3x3", state.BonusStats["Battle.Stat.Speed"], 54)
		assertFloatEq(t, "JiFengComboLv3x3", state.BonusStats["Battle.Stat.Combo"], 990)
	})

	t.Run("132002_HuaLingDing_OnSellCap2AndAntiRebuyBypass", func(t *testing.T) {
		state := engine.NewInitialBuild(304)
		state.Gold = 20
		state.Occultisms = []OwnedItem{
			{ItemKind: ItemKindOccultism, Tag: "Battle.Occultism.Shop.132002", Star: 1},
			{ItemKind: ItemKindOccultism, Tag: "Battle.Occultism.121001", Star: 1},
		}
		state.Pet = &OwnedItem{ItemKind: ItemKindPet, Tag: "Unit.Pet.111001", Star: 1}
		state.ActiveTrick = &OwnedItem{ItemKind: ItemKindTrick, Tag: "Battle.Trick.Active.YuFeng", Star: 2}

		//卖宠(+1基础+1化灵鼎=+2)、卖招(+2基础+1化灵鼎=+3)、卖秘术(+1基础，第3次被上限2拦截)。
		if err := engine.Sell(state, ItemKindPet, "Unit.Pet.111001"); err != nil {
			t.Fatalf("sell pet failed: %v", err)
		}
		if err := engine.Sell(state, ItemKindTrick, "Battle.Trick.Active.YuFeng"); err != nil {
			t.Fatalf("sell trick failed: %v", err)
		}
		if err := engine.Sell(state, ItemKindOccultism, "Battle.Occultism.121001"); err != nil {
			t.Fatalf("sell occ failed: %v", err)
		}
		if state.Gold != 20+2+3+1 {
			t.Fatalf("gold after 3 sells: got %d, want 26", state.Gold)
		}
		assertFloatEq(t, "HuaLingAtk", state.BonusStats["Battle.Stat.Attack"], 140)
		assertFloatEq(t, "HuaLingHP", state.BonusStats["Battle.Stat.MaxHP"], 800)

		//卖出化灵鼎自身再买回也不能绕过本回合上限2。
		if err := engine.Sell(state, ItemKindOccultism, "Battle.Occultism.Shop.132002"); err != nil {
			t.Fatalf("sell self failed: %v", err)
		}
		setSlot(state, 0, ItemKindOccultism, "Battle.Occultism.Shop.132002", 3)
		if err := engine.Buy(state, 0); err != nil {
			t.Fatalf("rebuy 132002 failed: %v", err)
		}
		state.Pet = &OwnedItem{ItemKind: ItemKindPet, Tag: "Unit.Pet.111001", Star: 1}
		if err := engine.Sell(state, ItemKindPet, "Unit.Pet.111001"); err != nil {
			t.Fatalf("sell pet after rebuy failed: %v", err)
		}
		assertFloatEq(t, "HuaLingAntiBypassAtk", state.BonusStats["Battle.Stat.Attack"], 140)
	})

	t.Run("133001_JuXingTai_OnBuyOnlyStarUpCap2", func(t *testing.T) {
		state := engine.NewInitialBuild(305)
		state.Gold = 40
		state.FreeRolls = 0
		state.Occultisms = []OwnedItem{
			{ItemKind: ItemKindOccultism, Tag: "Battle.Occultism.Shop.133001", Star: 1},
		}

		//首次买新宠（非升星）不触发。
		setSlot(state, 0, ItemKindPet, "Unit.Pet.111001", 3)
		if err := engine.Buy(state, 0); err != nil {
			t.Fatalf("buy new pet failed: %v", err)
		}
		if state.FreeRolls != 0 || state.BonusStats["Battle.Stat.Crit"] != 0 {
			t.Fatalf("non-star-up buy must not trigger 133001")
		}

		//升星1（Pet 1->2）、升星2（Pet 2->3）、升星3（Occultism 1->2被上限2拦截）。
		setSlot(state, 0, ItemKindPet, "Unit.Pet.111001", 3)
		setSlot(state, 1, ItemKindPet, "Unit.Pet.111001", 3)
		setSlot(state, 2, ItemKindOccultism, "Battle.Occultism.121001", 3)
		setSlot(state, 3, ItemKindOccultism, "Battle.Occultism.121001", 3)
		for slot := 0; slot < 4; slot++ {
			if err := engine.Buy(state, slot); err != nil {
				t.Fatalf("buy slot %d failed: %v", slot, err)
			}
		}
		if state.FreeRolls != 2 {
			t.Fatalf("133001 free rolls: got %d, want 2", state.FreeRolls)
		}
		assertFloatEq(t, "JuXingCrit", state.BonusStats["Battle.Stat.Crit"], 800)
		assertFloatEq(t, "JuXingCritDmg", state.BonusStats["Battle.Stat.CritDamageBonus"], 1600)

		//消费1次免费刷新，不应扣金币且不计入GoldSpentThisTurn。
		goldBefore := state.Gold
		spentBefore := state.GoldSpentThisTurn
		if err := engine.Roll(state); err != nil {
			t.Fatalf("free roll failed: %v", err)
		}
		if state.FreeRolls != 1 || state.Gold != goldBefore || state.GoldSpentThisTurn != spentBefore {
			t.Fatalf("free roll must not deduct gold or add gold spent")
		}
	})

	t.Run("134001_XuanTieRongLu_OnTurnEndPer3GoldCap4", func(t *testing.T) {
		state := engine.NewInitialBuild(306)
		state.Gold = 30
		state.FreeRolls = 1
		state.Occultisms = []OwnedItem{
			{ItemKind: ItemKindOccultism, Tag: "Battle.Occultism.Shop.134001", Star: 2},
		}

		//免费刷新1次（0金）+ 买5颗3金丹（15金）-> 15/3=5次，被上限4拦截为4次；Lv2缩放150%：每次Def+45/Counter+180。
		if err := engine.Roll(state); err != nil {
			t.Fatalf("free roll failed: %v", err)
		}
		for i := 0; i < 5; i++ {
			setSlot(state, 0, ItemKindPill, "Pill.Attack.T1", 3)
			if err := engine.Buy(state, 0); err != nil {
				t.Fatalf("buy %d failed: %v", i, err)
			}
		}
		if state.GoldSpentThisTurn != 15 {
			t.Fatalf("GoldSpentThisTurn: got %d, want 15", state.GoldSpentThisTurn)
		}
		engine.ApplyTurnEndEffects(state)
		assertFloatEq(t, "XuanTieDefLv2x4", state.BonusStats["Battle.Stat.Defense"], 180)
		assertFloatEq(t, "XuanTieCounterLv2x4", state.BonusStats["Battle.Stat.Counter"], 720)
		if got := state.ShopTriggersThisTurn["Battle.Occultism.Shop.134001"]; got != 4 {
			t.Fatalf("134001 triggers: got %d, want 4", got)
		}

		//跨回合后消费计数与触发计数清零。
		engine.AdvanceTurn(state, 2)
		if state.GoldSpentThisTurn != 0 || len(state.ShopTriggersThisTurn) != 0 {
			t.Fatalf("turn 2 counters not reset: spent=%d triggers=%v", state.GoldSpentThisTurn, state.ShopTriggersThisTurn)
		}
	})
}

// TestBuildViewMatchesBattleSimulateOpening验证BuildView派生预览与battle.Simulate开场主角面板100%一致。
func TestBuildViewMatchesBattleSimulateOpening(t *testing.T) {
	cfg := loadRealConfigForShopTest(t)
	engine := NewEngine(cfg)

	cases := []struct {
		name       string
		daoBody    string
		withPet    bool
		enemySpeed float64
		pills      []string
		tempPills  []string
	}{
		{
			name:       "WanShouWithPetAndDualPills",
			daoBody:    "DaoBody.WanShou",
			withPet:    true,
			enemySpeed: 300,
			pills:      []string{"Pill.Dual.DEF_CRIT.T2", "Pill.Dual.PET_ATK.T3"},
			tempPills:  []string{"Pill.Counter.AntiCrit.T3"},
		},
		{
			name:       "JueYingSpeedOverflowWithCounter",
			daoBody:    "DaoBody.JueYing",
			withPet:    true,
			enemySpeed: 280,
			pills:      []string{"Pill.Dual.SPD_HP.T1", "Pill.Dual.CRIT_DODGE.T2", "Pill.Dual.BERSERK.T4"},
			tempPills:  []string{"Pill.Counter.AntiDodge.T2"},
		},
		{
			name:       "LianKuiOverridesWithNegativeDodge",
			daoBody:    "DaoBody.LianKui",
			withPet:    false,
			enemySpeed: 320,
			pills:      []string{"Pill.Dual.HP_DEF.T1", "Pill.Dual.TITAN.T4"},
			tempPills:  []string{"Pill.Counter.AntiStun.T3"},
		},
		{
			name:       "WuGouSolo4EmptySlots",
			daoBody:    "DaoBody.WuGou",
			withPet:    false,
			enemySpeed: 310,
			pills:      []string{"Pill.Dual.DEF_SPD.T1", "Pill.Dual.TITAN.T4"},
			tempPills:  []string{"Pill.Counter.AntiStun.T3"},
		},
		{
			name:       "WuGouWithPet3EmptySlots",
			daoBody:    "DaoBody.WuGou",
			withPet:    true,
			enemySpeed: 310,
			pills:      []string{"Pill.Dual.DEF_SPD.T1"},
		},
	}

	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			state := engine.NewInitialBuild(777)
			state.Gold = 100
			state.PendingChoice = nil
			state.DaoBodyTag = tc.daoBody
			if tc.withPet {
				state.Pet = &OwnedItem{ItemKind: ItemKindPet, Tag: "Unit.Pet.115001", Star: 2}
			}
			state.ActiveTrick = &OwnedItem{ItemKind: ItemKindTrick, Tag: "Battle.Trick.Active.ZhanXian", Star: 2}
			//挂一张商店秘术与一张战斗秘术，确保纯商店秘术不干扰战斗入场。
			state.Occultisms = []OwnedItem{
				{ItemKind: ItemKindOccultism, Tag: "Battle.Occultism.Shop.131001", Star: 1},
				{ItemKind: ItemKindOccultism, Tag: "Battle.Occultism.121001", Star: 1},
			}
			for _, tag := range tc.pills {
				setSlot(state, 0, ItemKindPill, tag, 2)
				if err := engine.Buy(state, 0); err != nil {
					t.Fatalf("buy pill %s failed: %v", tag, err)
				}
			}
			for _, tag := range tc.tempPills {
				setSlot(state, 0, ItemKindPill, tag, 2)
				if err := engine.Buy(state, 0); err != nil {
					t.Fatalf("buy temp pill %s failed: %v", tag, err)
				}
			}

			opponent := &OpponentPreviewView{Speed: tc.enemySpeed}
			view := engine.BuildView(state, "校验剑修", opponent)

			wantEmptySlots := 4
			if tc.withPet {
				wantEmptySlots = 3
			}
			if view.DerivedPreview == nil || view.DerivedPreview.EmptySlotCount != wantEmptySlots {
				t.Fatalf("EmptySlotCount: got %+v, want %d", view.DerivedPreview, wantEmptySlots)
			}
			if tc.daoBody == "DaoBody.WuGou" {
				expectedFinalBonus := float64(wantEmptySlots) * 1200
				assertFloatEq(t, "WuGouFinalBonus", view.Stats.FinalBonus, expectedFinalBonus)
			}

			myselfUnits := engine.ToBattleTeamUnitsForSide(state, "校验剑修", battle.TeamMyself)
			enemyAttrs := &battle.AttributeInput{
				Attack: 1800, Defense: 800, MaxHP: 15000, Speed: tc.enemySpeed, MaxEnergy: 10000,
			}
			enemyUnit := battle.UnitInput{
				UnitTag:     battle.TagUnitEnemyChar,
				DisplayName: "标定木桩",
				SpineTag:    "Unit.Spine.Monster.M1000090",
				VisualScale: 1,
				Attributes:  enemyAttrs,
				SkillTags:   []string{"Battle.Trick.Normal.Default", battle.TagCounterDefault, battle.TagDeathDefault},
			}

			packet, err := battle.Simulate(cfg, &battle.Request{
				ProtocolVersion: battle.ProtocolVersion,
				Seed:            42,
				RoundCap:        battle.MaxRoundLimit,
				Teams: map[string][]battle.UnitInput{
					string(battle.TeamMyself): myselfUnits,
					string(battle.TeamEnemy):  {enemyUnit},
				},
			})
			if err != nil {
				t.Fatalf("battle.Simulate failed: %v", err)
			}
			opening := packet.InitialSides.Myself.Character
			if opening == nil {
				t.Fatalf("missing opening hero snapshot")
			}

			assertFloatEq(t, "OpeningAttack", view.HeroAttack, opening.Attack)
			assertFloatEq(t, "OpeningDefense", view.HeroDefense, opening.Defense)
			assertFloatEq(t, "OpeningMaxHP", view.HeroMaxHP, opening.MaxHP)
			assertFloatEq(t, "OpeningSpeed", view.HeroSpeed, opening.Speed)
			assertFloatEq(t, "StatsAttack", view.Stats.Attack, opening.Attack)
			assertFloatEq(t, "StatsDefense", view.Stats.Defense, opening.Defense)
			assertFloatEq(t, "StatsMaxHP", view.Stats.MaxHP, opening.MaxHP)
			assertFloatEq(t, "StatsSpeed", view.Stats.Speed, opening.Speed)
		})
	}
}
