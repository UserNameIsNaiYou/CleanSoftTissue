package battle

import (
	"testing"

	"cleansofttissue/server/internal/config"
)

// derivedAttributes构造一张便于断言的面板。
func derivedAttributes(overrides map[config.StatKind]float64) [config.StatArraySize]float64 {
	attributes := [config.StatArraySize]float64{}
	attributes[config.StatAttack] = 2400
	attributes[config.StatDefense] = 860
	attributes[config.StatMaxHP] = 12000
	attributes[config.StatSpeed] = 320
	for kind, value := range overrides {
		attributes[kind] = value
	}
	return attributes
}

// TestDerivedFourDaoBodies验证4大道体的派生公式、上限与代价。
func TestDerivedFourDaoBodies(t *testing.T) {
	t.Run("WanShou", func(t *testing.T) {
		input := DerivedInput{
			DaoBodyTag: "DaoBody.WanShou",
			Attributes: derivedAttributes(map[config.StatKind]float64{config.StatDefense: 1000}),
		}
		bonus, err := EvaluateDerived(input)
		if err != nil {
			t.Fatalf("evaluate: %v", err)
		}
		if got := bonus.Flat[config.StatPetDamageBonus]; got != 3500 {
			t.Fatalf("pet damage bonus: got %.4f, want 3500", got)
		}
		if got := bonus.Pct[config.StatAttack]; got != -2500 {
			t.Fatalf("attack penalty: got %.4f, want -2500", got)
		}
		if got := bonus.Meta.RoundShieldDefensePct; got != 1.2 {
			t.Fatalf("round shield percent: got %.4f, want 1.2", got)
		}
	})

	t.Run("WanShouCap", func(t *testing.T) {
		// 每100防御+350bps，防御5000本应+17500，上限14000。
		input := DerivedInput{
			DaoBodyTag: "DaoBody.WanShou",
			Attributes: derivedAttributes(map[config.StatKind]float64{config.StatDefense: 5000}),
		}
		bonus, err := EvaluateDerived(input)
		if err != nil {
			t.Fatalf("evaluate: %v", err)
		}
		if got := bonus.Flat[config.StatPetDamageBonus]; got != 14000 {
			t.Fatalf("pet damage cap: got %.4f, want 14000", got)
		}
	})

	t.Run("JueYing", func(t *testing.T) {
		attributes := derivedAttributes(map[config.StatKind]float64{
			config.StatSpeed: 400,
			config.StatCrit:  8000,
		})
		input := DerivedInput{
			DaoBodyTag: "DaoBody.JueYing",
			Attributes: attributes,
			Context:    DerivedContext{EnemyHeroSpeed: 300},
		}
		bonus, err := EvaluateDerived(input)
		if err != nil {
			t.Fatalf("evaluate: %v", err)
		}
		// 高出100速度 → +2500暴击，8000+2500=10500 → 溢出500按1:1.5转750爆伤。
		if got := bonus.Flat[config.StatCrit]; got != 2500 {
			t.Fatalf("crit from speed: got %.4f, want 2500", got)
		}
		if got := bonus.Flat[config.StatCritDamageBonus]; got != 750 {
			t.Fatalf("crit overflow to crit damage: got %.4f, want 750", got)
		}
		if got := bonus.Pct[config.StatMaxHP]; got != -1500 {
			t.Fatalf("max hp penalty: got %.4f, want -1500", got)
		}
	})

	t.Run("JueYingCaps", func(t *testing.T) {
		attributes := derivedAttributes(map[config.StatKind]float64{
			config.StatSpeed: 3000,
			config.StatCrit:  20000,
		})
		input := DerivedInput{
			DaoBodyTag: "DaoBody.JueYing",
			Attributes: attributes,
			Context:    DerivedContext{EnemyHeroSpeed: 0},
		}
		bonus, err := EvaluateDerived(input)
		if err != nil {
			t.Fatalf("evaluate: %v", err)
		}
		// 速度差3000本应+75000暴击，上限6000；溢出(20000+6000-10000)×1.5=24000，上限12000。
		if got := bonus.Flat[config.StatCrit]; got != 6000 {
			t.Fatalf("crit cap: got %.4f, want 6000", got)
		}
		if got := bonus.Flat[config.StatCritDamageBonus]; got != 12000 {
			t.Fatalf("crit damage cap: got %.4f, want 12000", got)
		}
	})

	t.Run("LianKui", func(t *testing.T) {
		input := DerivedInput{
			DaoBodyTag: "DaoBody.LianKui",
			Attributes: derivedAttributes(map[config.StatKind]float64{config.StatMaxHP: 20000}),
		}
		bonus, err := EvaluateDerived(input)
		if err != nil {
			t.Fatalf("evaluate: %v", err)
		}
		// 20000最大生命 → 20000×1.2=24000，上限18000。
		if got := bonus.Meta.DotDamageBps; got != 18000 {
			t.Fatalf("dot damage cap: got %.4f, want 18000", got)
		}
		if got := bonus.Meta.BigHitEnergyGain; got != 600 {
			t.Fatalf("big hit energy: got %.4f, want 600", got)
		}
		if got, ok := bonus.StatOverrides[config.StatDodge]; !ok || got != 0 {
			t.Fatalf("dodge override: got %.4f ok=%v, want 0", got, ok)
		}
		if got, ok := bonus.StatOverrides[config.StatHealBonus]; !ok || got != -4000 {
			t.Fatalf("heal bonus override: got %.4f ok=%v, want -4000", got, ok)
		}
	})

	t.Run("WuGou", func(t *testing.T) {
		input := DerivedInput{
			DaoBodyTag: "DaoBody.WuGou",
			Attributes: derivedAttributes(map[config.StatKind]float64{config.StatDefense: 2000}),
			Context:    DerivedContext{EmptySlotCount: 4},
		}
		bonus, err := EvaluateDerived(input)
		if err != nil {
			t.Fatalf("evaluate: %v", err)
		}
		if got := bonus.Flat[config.StatFinalDamageBonus]; got != 4800 {
			t.Fatalf("final damage: got %.4f, want 4800", got)
		}
		if got := bonus.Flat[config.StatFinalDamageReduction]; got != 3600 {
			t.Fatalf("final reduction: got %.4f, want 3600", got)
		}
		// 2000防御×1.8=3600反击率，上限5000。
		if got := bonus.Flat[config.StatCounter]; got != 3600 {
			t.Fatalf("counter: got %.4f, want 3600", got)
		}
		if got := bonus.Meta.CounterDefenseDamageBps; got != 7500 {
			t.Fatalf("counter true damage: got %.4f, want 7500", got)
		}
		if !bonus.Meta.ForbidSummon {
			t.Fatalf("wu gou must forbid in battle summon")
		}
	})

	t.Run("WuGouEmptySlotClamp", func(t *testing.T) {
		input := DerivedInput{
			DaoBodyTag: "DaoBody.WuGou",
			Attributes: derivedAttributes(nil),
			Context:    DerivedContext{EmptySlotCount: 10},
		}
		bonus, err := EvaluateDerived(input)
		if err != nil {
			t.Fatalf("evaluate: %v", err)
		}
		// 上限4格：1200×4与900×4。
		if got := bonus.Flat[config.StatFinalDamageBonus]; got != 4800 {
			t.Fatalf("empty slot clamp damage: got %.4f, want 4800", got)
		}
		if got := bonus.Flat[config.StatFinalDamageReduction]; got != 3600 {
			t.Fatalf("empty slot clamp reduction: got %.4f, want 3600", got)
		}
	})
}

// TestDerivedUnknownAndEmptyDaoBody验证空道体零加成、未知道体报错。
func TestDerivedUnknownAndEmptyDaoBody(t *testing.T) {
	empty, err := EvaluateDerived(DerivedInput{Attributes: derivedAttributes(nil)})
	if err != nil {
		t.Fatalf("empty dao body must not fail: %v", err)
	}
	for kind := config.StatKind(0); kind < config.StatCount; kind++ {
		if empty.Flat[kind] != 0 || empty.Pct[kind] != 0 {
			t.Fatalf("empty dao body must yield zero bonus at %d", kind)
		}
	}
	if _, err := EvaluateDerived(DerivedInput{DaoBodyTag: "DaoBody.NotExist"}); err == nil {
		t.Fatalf("unknown dao body must return an error")
	}
	if !IsKnownDaoBody("") || !IsKnownDaoBody("DaoBody.WuGou") {
		t.Fatalf("known dao body check failed")
	}
	if IsKnownDaoBody("DaoBody.NotExist") {
		t.Fatalf("unknown dao body must be rejected")
	}
	if len(DaoBodyTags()) != 4 {
		t.Fatalf("expected 4 dao bodies, got %d", len(DaoBodyTags()))
	}
}

// TestDerivedBattleIntegration验证道体在真实演算中的生效与代价。
func TestDerivedBattleIntegration(t *testing.T) {
	cfg := goldenConfig(t)
	rules := DefaultRules()

	t.Run("WuGouEmptySlots", func(t *testing.T) {
		// 只带主角 → 空置4格 → +4800最终增伤与+3600最终减伤。
		packet := goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {goldenHeroWithDao("DaoBody.WuGou")},
				string(TeamEnemy):  {goldenHeroUnit(TagUnitEnemyChar, "铁壁", goldenAttributes())},
			},
		})
		if len(packet.Steps) == 0 {
			t.Fatalf("no steps")
		}
		simulator, err := newSim(cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {goldenHeroWithDao("DaoBody.WuGou")},
				string(TeamEnemy):  {goldenHeroUnit(TagUnitEnemyChar, "铁壁", goldenAttributes())},
			},
		})
		if err != nil {
			t.Fatalf("newSim: %v", err)
		}
		hero := simulator.unitByTag[TagUnitMyselfChar]
		if got := hero.stat(config.StatFinalDamageBonus); got != 4800 {
			t.Fatalf("wu gou final damage: got %.4f, want 4800", got)
		}
		if got := hero.stat(config.StatFinalDamageReduction); got != 3600 {
			t.Fatalf("wu gou final reduction: got %.4f, want 3600", got)
		}
	})

	t.Run("WanShouPenaltyAndShield", func(t *testing.T) {
		simulator, err := newSim(cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {goldenHeroWithDao("DaoBody.WanShou")},
				string(TeamEnemy):  {goldenHeroUnit(TagUnitEnemyChar, "铁壁", goldenAttributes())},
			},
		})
		if err != nil {
			t.Fatalf("newSim: %v", err)
		}
		hero := simulator.unitByTag[TagUnitMyselfChar]
		if got := hero.stat(config.StatAttack); got != 1800 {
			t.Fatalf("wan shou attack penalty: got %.4f, want 1800", got)
		}
		if got := hero.stat(config.StatPetDamageBonus); got != 3010 {
			t.Fatalf("wan shou pet damage from defense: got %.4f, want 3010", got)
		}
		simulator.applyRoundShields()
		if hero.shield != 1032 {
			t.Fatalf("wan shou round shield: got %.4f, want 1032", hero.shield)
		}
	})

	t.Run("JueYingSpeedDiff", func(t *testing.T) {
		myself := goldenHeroWithDao("DaoBody.JueYing")
		myself.Attributes.Speed = 400
		enemy := goldenHeroUnit(TagUnitEnemyChar, "铁壁", goldenAttributes())
		enemy.Attributes.Speed = 380
		simulator, err := newSim(cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {myself},
				string(TeamEnemy):  {enemy},
			},
		})
		if err != nil {
			t.Fatalf("newSim: %v", err)
		}
		hero := simulator.unitByTag[TagUnitMyselfChar]
		// 速度差20 → +500暴击；基础1600+500=2100，无溢出。
		if got := hero.stat(config.StatCrit); got != 2100 {
			t.Fatalf("jue ying crit: got %.4f, want 2100", got)
		}
		if got := hero.stat(config.StatMaxHP); got != 10200 {
			t.Fatalf("jue ying max hp penalty: got %.4f, want 10200", got)
		}
	})

	t.Run("LianKuiOverrides", func(t *testing.T) {
		simulator, err := newSim(cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {goldenHeroWithDao("DaoBody.LianKui")},
				string(TeamEnemy):  {goldenHeroUnit(TagUnitEnemyChar, "铁壁", goldenAttributes())},
			},
		})
		if err != nil {
			t.Fatalf("newSim: %v", err)
		}
		hero := simulator.unitByTag[TagUnitMyselfChar]
		if got := hero.stat(config.StatDodge); got != 0 {
			t.Fatalf("lian kui dodge must be locked to 0, got %.4f", got)
		}
		if got := hero.stat(config.StatHealBonus); got != -4000 {
			t.Fatalf("lian kui heal bonus must be fixed, got %.4f", got)
		}
		if got := hero.derived.Meta.DotDamageBps; got != 14400 {
			t.Fatalf("lian kui dot multiplier: got %.4f, want 14400", got)
		}
	})

	t.Run("WanShouPetInheritsHeroPetDamageBonus", func(t *testing.T) {
		noDaoHero := goldenHeroUnit(TagUnitMyselfChar, "普通修士", goldenAttributes())
		wanShouHero := goldenHeroWithDao("DaoBody.WanShou")
		//补齐25%攻击使双方主角面板攻击一致，单独验证万兽真君的PetDamageBonus是否透传给灵宠直伤。
		wanShouHero.Attributes.Attack = goldenAttributes().Attack / 0.75
		enemy := goldenHeroUnit(TagUnitEnemyChar, "铁壁", goldenAttributes())
		enemy.Attributes.MaxHP = 100000
		enemy.Attributes.Dodge = 0
		noDaoHero.Attributes.Crit = 0
		wanShouHero.Attributes.Crit = 0

		petTag := "Battle.Trick.Pet.115001"
		makePet := func() UnitInput {
			return UnitInput{
				UnitTag:     TagUnitMyselfPet,
				DisplayName: "青龙",
				SpineTag:    "Unit.Spine.Pet.P1150010",
				VisualScale: 0.72,
				Attributes:  &AttributeInput{MaxHP: 1, MaxEnergy: 10000},
				SkillTags:   []string{petTag},
			}
		}

		basePacket := goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			RoundCap:        2,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {noDaoHero, makePet()},
				string(TeamEnemy):  {enemy},
			},
		})
		wanShouPacket := goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			RoundCap:        2,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {wanShouHero, makePet()},
				string(TeamEnemy):  {enemy},
			},
		})

		firstPetDamage := func(packet *Packet) float64 {
			for _, step := range packet.Steps {
				if step.Type == StepAction && step.ActorUnitTag == TagUnitMyselfPet {
					for _, out := range step.Outcomes {
						if out.Hit && out.Damage > 0 {
							return out.Damage
						}
					}
				}
			}
			return 0
		}
		baseDmg := firstPetDamage(basePacket)
		wanShouDmg := firstPetDamage(wanShouPacket)
		if baseDmg <= 0 || wanShouDmg <= baseDmg*1.25 {
			t.Fatalf("wan shou pet damage must inherit hero PetDamageBonus: base=%.0f wanShou=%.0f", baseDmg, wanShouDmg)
		}
	})

	t.Run("UnknownDaoBodyRejected", func(t *testing.T) {
		hero := goldenHeroUnit(TagUnitMyselfChar, "无名剑修", goldenAttributes())
		hero.DaoBodyTag = "DaoBody.NotExist"
		_, err := newSim(cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {hero},
				string(TeamEnemy):  {goldenHeroUnit(TagUnitEnemyChar, "铁壁", goldenAttributes())},
			},
		})
		if err == nil {
			t.Fatalf("unknown dao body must be rejected by newSim")
		}
	})
}

// goldenHeroWithDao构造带道体的主角单位。
func goldenHeroWithDao(daoBody string) UnitInput {
	hero := goldenHeroUnit(TagUnitMyselfChar, "道体修士", goldenAttributes())
	hero.DaoBodyTag = daoBody
	return hero
}
