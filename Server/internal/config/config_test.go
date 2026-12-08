package config

import (
	"math"
	"os"
	"path/filepath"
	"reflect"
	"runtime"
	"strings"
	"testing"
)

// realRepoRoot定位仓库根目录，便于直接读取真实CSV与磁盘图标资源。
func realRepoRoot(t *testing.T) string {
	t.Helper()
	_, file, _, ok := runtime.Caller(0)
	if !ok {
		t.Fatalf("cannot resolve test file location")
	}
	root := filepath.Clean(filepath.Join(filepath.Dir(file), "..", "..", ".."))
	if _, err := os.Stat(filepath.Join(root, "Game", "Config", "Csv", fileCharacter)); err != nil {
		t.Fatalf("repo root %s missing shared csv: %v", root, err)
	}
	return root
}

// loadRealConfig直接加载仓库真实Game/Config/Csv目录。
func loadRealConfig(t *testing.T) (*Config, string) {
	t.Helper()
	root := realRepoRoot(t)
	csvDir := filepath.Join(root, "Game", "Config", "Csv")
	cfg, err := Load(csvDir)
	if err != nil {
		t.Fatalf("Load(%s) failed: %v", csvDir, err)
	}
	return cfg, root
}

// assertFloatClose断言浮点值在容差内相等。
func assertFloatClose(t *testing.T, label string, got float64, want float64) {
	t.Helper()
	if math.Abs(got-want) > 1e-6 {
		t.Fatalf("%s: got %.6f, want %.6f", label, got, want)
	}
}

// TestLoadRealPhase1DaoBodies验证4个道体元数据与派生数值准确加载。
func TestLoadRealPhase1DaoBodies(t *testing.T) {
	cfg, _ := loadRealConfig(t)
	if len(cfg.DaoBodies) != 4 {
		t.Fatalf("dao body count: got %d, want 4", len(cfg.DaoBodies))
	}

	wanShou, ok := cfg.DaoBodies["DaoBody.WanShou"]
	if !ok {
		t.Fatalf("missing DaoBody.WanShou")
	}
	if wanShou.DisplayName != "万兽真君" || wanShou.ForbidSummon || wanShou.MaxUnitsOverride != 0 {
		t.Fatalf("unexpected WanShou meta: %+v", wanShou)
	}
	assertFloatClose(t, "WanShou.PetDamagePerDefenseBps", wanShou.DerivedRules.PetDamagePerDefenseBps, 3.5)
	assertFloatClose(t, "WanShou.PetDamageCapBps", wanShou.DerivedRules.PetDamageCapBps, 14000)
	assertFloatClose(t, "WanShou.RoundShieldDefensePct", wanShou.DerivedRules.RoundShieldDefensePct, 1.2)
	assertFloatClose(t, "WanShou.AttackPenaltyBps", wanShou.Penalties.AttackPenaltyBps, -2500)

	jueYing, ok := cfg.DaoBodies["DaoBody.JueYing"]
	if !ok {
		t.Fatalf("missing DaoBody.JueYing")
	}
	if jueYing.DisplayName != "绝影剑尊" || jueYing.ForbidSummon || jueYing.MaxUnitsOverride != 0 {
		t.Fatalf("unexpected JueYing meta: %+v", jueYing)
	}
	assertFloatClose(t, "JueYing.CritPerSpeedBps", jueYing.DerivedRules.CritPerSpeedBps, 25)
	assertFloatClose(t, "JueYing.CritCapBps", jueYing.DerivedRules.CritCapBps, 6000)
	assertFloatClose(t, "JueYing.CritOverflowRatio", jueYing.DerivedRules.CritOverflowRatio, 1.5)
	assertFloatClose(t, "JueYing.CritDamageCapBps", jueYing.DerivedRules.CritDamageCapBps, 12000)
	assertFloatClose(t, "JueYing.MaxHpPenaltyBps", jueYing.Penalties.MaxHpPenaltyBps, -1500)

	lianKui, ok := cfg.DaoBodies["DaoBody.LianKui"]
	if !ok {
		t.Fatalf("missing DaoBody.LianKui")
	}
	if lianKui.DisplayName != "炼傀魔尊" || lianKui.ForbidSummon || lianKui.MaxUnitsOverride != 0 {
		t.Fatalf("unexpected LianKui meta: %+v", lianKui)
	}
	assertFloatClose(t, "LianKui.DotPerMaxHpBps", lianKui.DerivedRules.DotPerMaxHpBps, 1.2)
	assertFloatClose(t, "LianKui.DotCapBps", lianKui.DerivedRules.DotCapBps, 18000)
	assertFloatClose(t, "LianKui.BigHitEnergyGain", lianKui.DerivedRules.BigHitEnergyGain, 600)
	if lianKui.Penalties.HealBonusOverride == nil || *lianKui.Penalties.HealBonusOverride != -4000 {
		t.Fatalf("LianKui.HealBonusOverride: got %v, want -4000", lianKui.Penalties.HealBonusOverride)
	}
	if lianKui.Penalties.DodgeOverride == nil || *lianKui.Penalties.DodgeOverride != 0 {
		t.Fatalf("LianKui.DodgeOverride: got %v, want 0", lianKui.Penalties.DodgeOverride)
	}

	wuGou, ok := cfg.DaoBodies["DaoBody.WuGou"]
	if !ok {
		t.Fatalf("missing DaoBody.WuGou")
	}
	if wuGou.DisplayName != "无垢剑体" || !wuGou.ForbidSummon || wuGou.MaxUnitsOverride != 0 {
		t.Fatalf("unexpected WuGou meta: %+v", wuGou)
	}
	assertFloatClose(t, "WuGou.FinalDamagePerEmptySlotBps", wuGou.DerivedRules.FinalDamagePerEmptySlotBps, 1200)
	assertFloatClose(t, "WuGou.FinalReductionPerEmptySlotBps", wuGou.DerivedRules.FinalReductionPerEmptySlotBps, 900)
	assertFloatClose(t, "WuGou.CounterPerDefenseBps", wuGou.DerivedRules.CounterPerDefenseBps, 1.8)
	assertFloatClose(t, "WuGou.CounterCapBps", wuGou.DerivedRules.CounterCapBps, 5000)
	assertFloatClose(t, "WuGou.CounterDefenseDamageBps", wuGou.DerivedRules.CounterDefenseDamageBps, 7500)
}

// TestLoadRealPhase1PillsAndIcons验证16颗新双面丹药/反制符参数与全部36张图标磁盘存在性。
func TestLoadRealPhase1PillsAndIcons(t *testing.T) {
	cfg, root := loadRealConfig(t)
	if len(cfg.Pills) != 36 {
		t.Fatalf("pill count: got %d, want 36 (20 base + 16 new)", len(cfg.Pills))
	}

	type pillExpectation struct {
		tag              string
		displayName      string
		shopTier         int
		price            int
		isNextBattleOnly bool
		goldPerTurn      int
		maxStacks        int
		tagCategory      string
		iconPath         string
		modifiers        []StatModifier
	}

	expected := []pillExpectation{
		{
			tag: "Pill.Dual.ATK_DEF.T1", displayName: "破锋丹·1品", shopTier: 1, price: 2, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_atk_def_t1.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.Attack", Value: 160},
				{StatTag: "Battle.Stat.Crit", Value: 400},
				{StatTag: "Battle.Stat.Defense", Value: -60},
			},
		},
		{
			tag: "Pill.Dual.DEF_SPD.T1", displayName: "重山丹·1品", shopTier: 1, price: 2, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_def_spd_t1.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.Defense", Value: 140},
				{StatTag: "Battle.Stat.Counter", Value: 500},
				{StatTag: "Battle.Stat.Speed", Value: -15},
				{StatTag: "Battle.Stat.Dodge", Value: -500},
			},
		},
		{
			tag: "Pill.Dual.HP_DEF.T1", displayName: "燃血丹·1品", shopTier: 1, price: 2, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_hp_def_t1.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.MaxHP", Value: 1600},
				{StatTag: "Battle.Stat.LifeSteal", Value: 350},
				{StatTag: "Battle.Stat.Defense", Value: -70},
			},
		},
		{
			tag: "Pill.Dual.SPD_HP.T1", displayName: "疾风丹·1品", shopTier: 1, price: 2, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_spd_hp_t1.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.Speed", Value: 24},
				{StatTag: "Battle.Stat.Combo", Value: 450},
				{StatTag: "Battle.Stat.MaxHP", Value: -800},
			},
		},
		{
			tag: "Pill.Dual.DODGE_ATK.T2", displayName: "幻影丹·2品", shopTier: 2, price: 2, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_dodge_atk_t2.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.Dodge", Value: 750},
				{StatTag: "Battle.Stat.Speed", Value: 18},
				{StatTag: "Battle.Stat.Attack", Value: -110},
			},
		},
		{
			tag: "Pill.Dual.CRIT_DODGE.T2", displayName: "狂雷丹·2品", shopTier: 2, price: 2, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_crit_dodge_t2.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.Crit", Value: 900},
				{StatTag: "Battle.Stat.CritDamageBonus", Value: 1500},
				{StatTag: "Battle.Stat.Dodge", Value: -800},
				{StatTag: "Battle.Stat.Defense", Value: -90},
			},
		},
		{
			tag: "Pill.Dual.DEF_CRIT.T2", displayName: "玄龟丹·2品", shopTier: 2, price: 2, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_def_crit_t2.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.Defense", Value: 240},
				{StatTag: "Battle.Stat.MaxHP", Value: 1400},
				{StatTag: "Battle.Stat.Crit", Value: -700},
			},
		},
		{
			tag: "Pill.Dual.GOLD_HP.T2", displayName: "聚灵贪丹·2品", shopTier: 2, price: 2,
			goldPerTurn: 1, maxStacks: 3, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_gold_hp_t2.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.MaxHP", Value: -1200},
			},
		},
		{
			tag: "Pill.Dual.COMBO_DEF.T3", displayName: "连星丹·3品", shopTier: 3, price: 2, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_combo_def_t3.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.Combo", Value: 1100},
				{StatTag: "Battle.Stat.Speed", Value: 30},
				{StatTag: "Battle.Stat.Defense", Value: -140},
				{StatTag: "Battle.Stat.Counter", Value: -600},
			},
		},
		{
			tag: "Pill.Dual.PET_ATK.T3", displayName: "御灵丹·3品", shopTier: 3, price: 2, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_pet_atk_t3.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.PetDamageBonus", Value: 2200},
				{StatTag: "Battle.Stat.Defense", Value: 180},
				{StatTag: "Battle.Stat.Attack", Value: -180},
			},
		},
		{
			tag: "Pill.Dual.STUN_SPD.T3", displayName: "镇魂丹·3品", shopTier: 3, price: 2, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_stun_spd_t3.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.Stun", Value: 800},
				{StatTag: "Battle.Stat.Attack", Value: 240},
				{StatTag: "Battle.Stat.Speed", Value: -25},
			},
		},
		{
			tag: "Pill.Dual.BERSERK.T4", displayName: "魔血破限丹·4品", shopTier: 4, price: 3, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_berserk_t4.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.Attack", Value: 420},
				{StatTag: "Battle.Stat.Crit", Value: 1200},
				{StatTag: "Battle.Stat.FinalDamageBonus", Value: 800},
				{StatTag: "Battle.Stat.MaxHP", Value: -2200},
				{StatTag: "Battle.Stat.Defense", Value: -180},
			},
		},
		{
			tag: "Pill.Dual.TITAN.T4", displayName: "盘古镇岳丹·4品", shopTier: 4, price: 3, tagCategory: "Dual",
			iconPath: "Art/icons/pills/dual_titan_t4.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.Defense", Value: 420},
				{StatTag: "Battle.Stat.MaxHP", Value: 3600},
				{StatTag: "Battle.Stat.Counter", Value: 1000},
				{StatTag: "Battle.Stat.Speed", Value: -45},
				{StatTag: "Battle.Stat.Dodge", Value: -1200},
			},
		},
		{
			tag: "Pill.Counter.AntiDodge.T2", displayName: "破妄符（临）", shopTier: 2, price: 2,
			isNextBattleOnly: true, tagCategory: "Counter",
			iconPath: "Art/icons/pills/counter_antidodge_t2.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.AntiDodge", Value: 3500},
			},
		},
		{
			tag: "Pill.Counter.AntiCrit.T3", displayName: "护心符（临）", shopTier: 3, price: 2,
			isNextBattleOnly: true, tagCategory: "Counter",
			iconPath: "Art/icons/pills/counter_anticrit_t3.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.AntiCrit", Value: 2500},
				{StatTag: "Battle.Stat.CritDamageReduction", Value: 3000},
			},
		},
		{
			tag: "Pill.Counter.AntiStun.T3", displayName: "清心符（临）", shopTier: 3, price: 3,
			isNextBattleOnly: true, tagCategory: "Counter",
			iconPath: "Art/icons/pills/counter_antistun_t3.png",
			modifiers: []StatModifier{
				{StatTag: "Battle.Stat.AntiStun", Value: 3500},
				{StatTag: "Battle.Stat.FinalDamageReduction", Value: 800},
			},
		},
	}

	for _, want := range expected {
		got, ok := cfg.Pills[want.tag]
		if !ok {
			t.Fatalf("missing pill %s", want.tag)
		}
		if got.DisplayName != want.displayName {
			t.Fatalf("%s DisplayName: got %q, want %q", want.tag, got.DisplayName, want.displayName)
		}
		if got.ShopTier != want.shopTier || got.Price != want.price {
			t.Fatalf("%s tier/price: got %d/%d, want %d/%d", want.tag, got.ShopTier, got.Price, want.shopTier, want.price)
		}
		if got.IsNextBattleOnly != want.isNextBattleOnly || got.GoldPerTurn != want.goldPerTurn || got.MaxStacks != want.maxStacks {
			t.Fatalf("%s flags: got nextBattle=%v gold=%d stacks=%d, want %v/%d/%d",
				want.tag, got.IsNextBattleOnly, got.GoldPerTurn, got.MaxStacks,
				want.isNextBattleOnly, want.goldPerTurn, want.maxStacks)
		}
		if got.TagCategory != want.tagCategory || got.IconPath != want.iconPath {
			t.Fatalf("%s meta: got category=%q icon=%q, want %q/%q",
				want.tag, got.TagCategory, got.IconPath, want.tagCategory, want.iconPath)
		}
		if !reflect.DeepEqual(got.Modifiers, want.modifiers) {
			t.Fatalf("%s modifiers: got %+v, want %+v", want.tag, got.Modifiers, want.modifiers)
		}
		if !reflect.DeepEqual(got.EffectiveModifiers(), want.modifiers) {
			t.Fatalf("%s EffectiveModifiers mismatch", want.tag)
		}

		diskPath := filepath.Join(root, "Game", "Content", filepath.FromSlash(got.IconPath))
		info, err := os.Stat(diskPath)
		if err != nil || info.IsDir() || info.Size() == 0 {
			t.Fatalf("%s icon missing or empty on disk: %s (%v)", want.tag, diskPath, err)
		}
	}

	//确认20颗旧白值丹药向后兼容且图标同样存在。
	basePill, ok := cfg.Pills["Pill.Attack.T1"]
	if !ok {
		t.Fatalf("missing base pill Pill.Attack.T1")
	}
	if len(basePill.Modifiers) != 0 || basePill.IsNextBattleOnly || basePill.GoldPerTurn != 0 || basePill.MaxStacks != 0 {
		t.Fatalf("base pill should preserve empty extension fields: %+v", basePill)
	}
	wantBaseEffective := []StatModifier{{StatTag: "Battle.Stat.Attack", Value: 60}}
	if !reflect.DeepEqual(basePill.EffectiveModifiers(), wantBaseEffective) {
		t.Fatalf("base pill EffectiveModifiers: got %+v, want %+v", basePill.EffectiveModifiers(), wantBaseEffective)
	}
	for tag, pill := range cfg.Pills {
		diskPath := filepath.Join(root, "Game", "Content", filepath.FromSlash(pill.IconPath))
		if info, err := os.Stat(diskPath); err != nil || info.IsDir() || info.Size() == 0 {
			t.Fatalf("pill %s icon missing on disk: %s (%v)", tag, diskPath, err)
		}
	}
}

// TestLoadRealPhase1ShopOccultisms验证6张商店触发秘术配置与每回合硬上限。
func TestLoadRealPhase1ShopOccultisms(t *testing.T) {
	cfg, _ := loadRealConfig(t)
	if len(cfg.Occultisms) != 57 {
		t.Fatalf("occultism count: got %d, want 57 (51 combat + 6 shop)", len(cfg.Occultisms))
	}

	type shopOccExpectation struct {
		tag        string
		skillID    int
		quality    int
		name       string
		timing     string
		maxPerTurn int
		effect     ShopEffectConfig
	}

	expected := []shopOccExpectation{
		{
			tag: "Battle.Occultism.Shop.131001", skillID: 131001, quality: 1, name: "招财灵鼠",
			timing: "OnTurnEnd", maxPerTurn: 1,
			effect: ShopEffectConfig{
				MinRemainingGold:   2,
				NextTurnGoldByStar: []int{2, 3, 4},
				PermanentStats:     []StatModifier{{StatTag: "Battle.Stat.MaxHP", Value: 300}},
			},
		},
		{
			tag: "Battle.Occultism.Shop.131002", skillID: 131002, quality: 1, name: "炼丹童子",
			timing: "OnBuy", maxPerTurn: 3,
			effect: ShopEffectConfig{
				ItemKinds: []string{"pill"},
				RandomPermanentStats: []StatModifier{
					{StatTag: "Battle.Stat.Attack", Value: 45},
					{StatTag: "Battle.Stat.Defense", Value: 35},
				},
			},
		},
		{
			tag: "Battle.Occultism.Shop.132001", skillID: 132001, quality: 2, name: "疾风货郎",
			timing: "OnRoll", maxPerTurn: 3,
			effect: ShopEffectConfig{
				EveryNRolls: 2,
				PermanentStats: []StatModifier{
					{StatTag: "Battle.Stat.Speed", Value: 8},
					{StatTag: "Battle.Stat.Combo", Value: 150},
				},
			},
		},
		{
			tag: "Battle.Occultism.Shop.132002", skillID: 132002, quality: 2, name: "化灵鼎",
			timing: "OnSell", maxPerTurn: 2,
			effect: ShopEffectConfig{
				ItemKinds: []string{"pet", "trick", "occultism"},
				GoldBonus: 1,
				PermanentStats: []StatModifier{
					{StatTag: "Battle.Stat.Attack", Value: 70},
					{StatTag: "Battle.Stat.MaxHP", Value: 400},
				},
			},
		},
		{
			tag: "Battle.Occultism.Shop.133001", skillID: 133001, quality: 3, name: "聚星台",
			timing: "OnBuy", maxPerTurn: 2,
			effect: ShopEffectConfig{
				OnlyStarUp:     true,
				FreeRollsBonus: 1,
				PermanentStats: []StatModifier{
					{StatTag: "Battle.Stat.Crit", Value: 400},
					{StatTag: "Battle.Stat.CritDamageBonus", Value: 800},
				},
			},
		},
		{
			tag: "Battle.Occultism.Shop.134001", skillID: 134001, quality: 4, name: "玄铁熔炉",
			timing: "OnTurnEnd", maxPerTurn: 4,
			effect: ShopEffectConfig{
				PerGoldSpent: 3,
				PermanentStats: []StatModifier{
					{StatTag: "Battle.Stat.Defense", Value: 30},
					{StatTag: "Battle.Stat.Counter", Value: 120},
				},
			},
		},
	}

	shopCount := 0
	for _, skill := range cfg.Occultisms {
		if skill.ShopTriggerTiming != "" {
			shopCount++
		}
	}
	if shopCount != 6 {
		t.Fatalf("shop trigger occultism count: got %d, want 6", shopCount)
	}

	for _, want := range expected {
		got, ok := cfg.Occultisms[want.tag]
		if !ok {
			t.Fatalf("missing shop occultism %s", want.tag)
		}
		if got.SkillID != want.skillID || got.Quality != want.quality || got.DisplayName != want.name {
			t.Fatalf("%s meta mismatch: got id=%d quality=%d name=%q", want.tag, got.SkillID, got.Quality, got.DisplayName)
		}
		if got.ShopTriggerTiming != want.timing || got.ShopMaxTriggersPerTurn != want.maxPerTurn {
			t.Fatalf("%s trigger mismatch: got %s/%d, want %s/%d",
				want.tag, got.ShopTriggerTiming, got.ShopMaxTriggersPerTurn, want.timing, want.maxPerTurn)
		}
		if got.ShopEffect == nil || !reflect.DeepEqual(*got.ShopEffect, want.effect) {
			t.Fatalf("%s shop effect mismatch:\ngot : %+v\nwant: %+v", want.tag, got.ShopEffect, want.effect)
		}
	}
}

// TestLoadRealPhase1BossResistances验证5个Boss阶梯六抗准确加载。
func TestLoadRealPhase1BossResistances(t *testing.T) {
	cfg, _ := loadRealConfig(t)

	type bossResist struct {
		tag           string
		antiCrit      float64
		antiCombo     float64
		antiDodge     float64
		antiCounter   float64
		antiStun      float64
		antiLifeSteal float64
	}

	expected := []bossResist{
		{tag: "Unit.Character.Boss.101001", antiCrit: 600},
		{tag: "Unit.Character.Boss.101002", antiCrit: 600, antiDodge: 800},
		{tag: "Unit.Character.Boss.101003", antiCrit: 800, antiCombo: 800},
		{tag: "Unit.Character.Boss.101004", antiCrit: 1000, antiLifeSteal: 1000},
		{tag: "Unit.Character.Boss.101005", antiCrit: 1200, antiStun: 1500},
	}

	for _, want := range expected {
		boss, ok := cfg.Characters[want.tag]
		if !ok {
			t.Fatalf("missing boss %s", want.tag)
		}
		assertFloatClose(t, want.tag+".AntiCrit", boss.Attributes[StatAntiCrit], want.antiCrit)
		assertFloatClose(t, want.tag+".AntiCombo", boss.Attributes[StatAntiCombo], want.antiCombo)
		assertFloatClose(t, want.tag+".AntiDodge", boss.Attributes[StatAntiDodge], want.antiDodge)
		assertFloatClose(t, want.tag+".AntiCounter", boss.Attributes[StatAntiCounter], want.antiCounter)
		assertFloatClose(t, want.tag+".AntiStun", boss.Attributes[StatAntiStun], want.antiStun)
		assertFloatClose(t, want.tag+".AntiLifeSteal", boss.Attributes[StatAntiLifeSteal], want.antiLifeSteal)
	}
}

// TestLoadRealPhase1PetVisualScales验证12套灵宠归一化VisualScale准确加载。
func TestLoadRealPhase1PetVisualScales(t *testing.T) {
	cfg, _ := loadRealConfig(t)

	expected := map[string]float64{
		"Unit.Pet.111001": 1.20,
		"Unit.Pet.111003": 1.35,
		"Unit.Pet.112002": 1.15,
		"Unit.Pet.112005": 1.30,
		"Unit.Pet.113001": 1.10,
		"Unit.Pet.113006": 0.95,
		"Unit.Pet.114001": 0.75,
		"Unit.Pet.114004": 0.75,
		"Unit.Pet.115001": 0.72,
		"Unit.Pet.115003": 0.68,
		"Unit.Pet.115009": 0.70,
		"Unit.Pet.115010": 0.62,
	}

	if len(cfg.Pets) != len(expected) {
		t.Fatalf("pet count: got %d, want %d", len(cfg.Pets), len(expected))
	}
	for tag, wantScale := range expected {
		pet, ok := cfg.Pets[tag]
		if !ok {
			t.Fatalf("missing pet %s", tag)
		}
		assertFloatClose(t, tag+".VisualScale", pet.VisualScale, wantScale)
	}
}

// TestLoadRealPhase1NineteenAddFlatModifiers验证19处AddFlat口径与文案修正无遗漏。
func TestLoadRealPhase1NineteenAddFlatModifiers(t *testing.T) {
	cfg, _ := loadRealConfig(t)

	occCritWant := map[string]float64{
		"Battle.Occultism.121002": 150,
		"Battle.Occultism.122004": 250,
		"Battle.Occultism.123004": 350,
		"Battle.Occultism.124003": 450,
		"Battle.Occultism.124011": 450,
		"Battle.Occultism.125008": 600,
		"Battle.Occultism.125025": 600,
	}
	for tag, wantMag := range occCritWant {
		skill, ok := cfg.Occultisms[tag]
		if !ok {
			t.Fatalf("missing occultism %s", tag)
		}
		found := false
		for _, effect := range skill.AtomicEffects {
			if effect.EffectType == "ApplyStatBuff" && effect.StatTag == "Battle.Stat.Crit" {
				if effect.ModifierOp != "AddFlat" {
					t.Fatalf("%s Crit ModifierOp: got %s, want AddFlat", tag, effect.ModifierOp)
				}
				assertFloatClose(t, tag+".Crit.Magnitude", effect.Magnitude, wantMag)
				found = true
			}
		}
		if !found {
			t.Fatalf("%s missing Crit ApplyStatBuff", tag)
		}
	}

	occComboWant := map[string]float64{
		"Battle.Occultism.121003": 600,
		"Battle.Occultism.122005": 800,
		"Battle.Occultism.123005": 1000,
		"Battle.Occultism.124004": 1200,
		"Battle.Occultism.125001": 1400,
		"Battle.Occultism.125009": 1400,
		"Battle.Occultism.125026": 1400,
	}
	for tag, wantMag := range occComboWant {
		skill, ok := cfg.Occultisms[tag]
		if !ok {
			t.Fatalf("missing occultism %s", tag)
		}
		if strings.Contains(skill.Description, "与暴击") {
			t.Fatalf("%s description still contains misleading '与暴击': %q", tag, skill.Description)
		}
		found := false
		for _, effect := range skill.AtomicEffects {
			if effect.EffectType == "ApplyStatBuff" && effect.StatTag == "Battle.Stat.Combo" {
				if effect.ModifierOp != "AddFlat" {
					t.Fatalf("%s Combo ModifierOp: got %s, want AddFlat", tag, effect.ModifierOp)
				}
				assertFloatClose(t, tag+".Combo.Magnitude", effect.Magnitude, wantMag)
				found = true
			}
		}
		if !found {
			t.Fatalf("%s missing Combo ApplyStatBuff", tag)
		}
	}

	type trickBuffExpectation struct {
		skillTag  string
		statTag   string
		magnitude float64
	}
	trickWant := []trickBuffExpectation{
		{skillTag: "Battle.Trick.Active.WanJian", statTag: "Battle.Stat.Crit", magnitude: 2000},
		{skillTag: "Battle.Trick.Active.WanJian", statTag: "Battle.Stat.CritDamageBonus", magnitude: 3000},
		{skillTag: "Battle.Trick.Pet.113001", statTag: "Battle.Stat.Crit", magnitude: 2000},
		{skillTag: "Battle.Trick.Pet.115001", statTag: "Battle.Stat.Crit", magnitude: 800},
		{skillTag: "Battle.Trick.Pet.115009", statTag: "Battle.Stat.Stun", magnitude: 700},
	}
	for _, want := range trickWant {
		skill, ok := cfg.Tricks[want.skillTag]
		if !ok {
			t.Fatalf("missing trick %s", want.skillTag)
		}
		found := false
		for _, effect := range skill.AtomicEffects {
			if effect.EffectType == "ApplyStatBuff" && effect.StatTag == want.statTag {
				if effect.ModifierOp != "AddFlat" {
					t.Fatalf("%s %s ModifierOp: got %s, want AddFlat", want.skillTag, want.statTag, effect.ModifierOp)
				}
				assertFloatClose(t, want.skillTag+"."+want.statTag, effect.Magnitude, want.magnitude)
				found = true
			}
		}
		if !found {
			t.Fatalf("%s missing %s ApplyStatBuff", want.skillTag, want.statTag)
		}
	}

	//全局复核：非四维基础属性的ApplyStatBuff全部走AddFlat，且全库AddFlat总计恰好19处。
	isBaseStat := func(statTag string) bool {
		kind, ok := ResolveStatKind(statTag)
		if !ok {
			return false
		}
		return kind == StatAttack || kind == StatDefense || kind == StatMaxHP || kind == StatSpeed
	}
	totalAddFlat := 0
	checkMap := func(skills map[string]*SkillRow) {
		for tag, skill := range skills {
			for _, effect := range skill.AtomicEffects {
				if effect.EffectType != "ApplyStatBuff" {
					continue
				}
				if effect.ModifierOp == "AddFlat" {
					totalAddFlat++
				} else if !isBaseStat(effect.StatTag) {
					t.Fatalf("skill %s non-base stat %s still uses %s instead of AddFlat", tag, effect.StatTag, effect.ModifierOp)
				}
			}
		}
	}
	checkMap(cfg.Occultisms)
	checkMap(cfg.Tricks)
	if totalAddFlat != 19 {
		t.Fatalf("total AddFlat ApplyStatBuff count: got %d, want 19", totalAddFlat)
	}
}

// copyCsvDir把真实CSV复制到临时目录，供负向校验单测独立篡改。
func copyCsvDir(t *testing.T) string {
	t.Helper()
	srcDir := filepath.Join(realRepoRoot(t), "Game", "Config", "Csv")
	dstDir := t.TempDir()
	entries, err := os.ReadDir(srcDir)
	if err != nil {
		t.Fatalf("read %s: %v", srcDir, err)
	}
	for _, entry := range entries {
		if entry.IsDir() || !strings.HasSuffix(entry.Name(), ".csv") {
			continue
		}
		raw, err := os.ReadFile(filepath.Join(srcDir, entry.Name()))
		if err != nil {
			t.Fatalf("read %s: %v", entry.Name(), err)
		}
		if err := os.WriteFile(filepath.Join(dstDir, entry.Name()), raw, 0644); err != nil {
			t.Fatalf("write %s: %v", entry.Name(), err)
		}
	}
	return dstDir
}

// TestLoadValidationRejectsMalformedPhase1Configs验证非法JSON、未知字段、重复键与非法枚举能被定位报错。
func TestLoadValidationRejectsMalformedPhase1Configs(t *testing.T) {
	t.Run("InvalidPillModifiersJson", func(t *testing.T) {
		dir := copyCsvDir(t)
		path := filepath.Join(dir, filePill)
		raw, _ := os.ReadFile(path)
		patched := strings.Replace(string(raw),
			`"[{""stat_tag"":""Battle.Stat.AntiDodge"",""value"":3500}]"`,
			`"{not-valid-json"`, 1)
		_ = os.WriteFile(path, []byte(patched), 0644)
		if _, err := Load(dir); err == nil || !strings.Contains(err.Error(), "ModifiersJson") {
			t.Fatalf("expected ModifiersJson error, got %v", err)
		}
	})

	t.Run("UnknownStatInPillModifiers", func(t *testing.T) {
		dir := copyCsvDir(t)
		path := filepath.Join(dir, filePill)
		raw, _ := os.ReadFile(path)
		patched := strings.Replace(string(raw), "Battle.Stat.AntiDodge", "Battle.Stat.UnknownStat", 1)
		_ = os.WriteFile(path, []byte(patched), 0644)
		if _, err := Load(dir); err == nil || !strings.Contains(err.Error(), "Battle.Stat.UnknownStat") {
			t.Fatalf("expected unknown stat error, got %v", err)
		}
	})

	t.Run("UnknownFieldInDaoBodyDerivedJson", func(t *testing.T) {
		dir := copyCsvDir(t)
		path := filepath.Join(dir, fileDaoBody)
		raw, _ := os.ReadFile(path)
		patched := strings.Replace(string(raw), "pet_damage_cap_bps", "unknown_field_bps", 1)
		_ = os.WriteFile(path, []byte(patched), 0644)
		if _, err := Load(dir); err == nil || !strings.Contains(err.Error(), "DerivedRulesJson") {
			t.Fatalf("expected DerivedRulesJson strict error, got %v", err)
		}
	})

	t.Run("DuplicateDaoBodyTag", func(t *testing.T) {
		dir := copyCsvDir(t)
		path := filepath.Join(dir, fileDaoBody)
		raw, _ := os.ReadFile(path)
		lines := strings.Split(strings.TrimRight(string(raw), "\r\n"), "\n")
		lines = append(lines, lines[1])
		_ = os.WriteFile(path, []byte(strings.Join(lines, "\n")+"\n"), 0644)
		if _, err := Load(dir); err == nil || !strings.Contains(err.Error(), "duplicate DaoBodyTag") {
			t.Fatalf("expected duplicate DaoBodyTag error, got %v", err)
		}
	})

	t.Run("InvalidShopTriggerTiming", func(t *testing.T) {
		dir := copyCsvDir(t)
		path := filepath.Join(dir, fileOccultism)
		raw, _ := os.ReadFile(path)
		patched := strings.Replace(string(raw), ",OnTurnEnd,1,", ",OnInvalidTiming,1,", 1)
		_ = os.WriteFile(path, []byte(patched), 0644)
		if _, err := Load(dir); err == nil || !strings.Contains(err.Error(), "unknown shop trigger timing") {
			t.Fatalf("expected shop trigger timing error, got %v", err)
		}
	})
}
