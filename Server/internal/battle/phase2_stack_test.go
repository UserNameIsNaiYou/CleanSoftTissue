package battle

import (
	"encoding/json"
	"math"
	"strconv"
	"strings"
	"testing"

	"cleansofttissue/server/internal/config"
)

//phase2BaseAttrs构造稳定的Phase 2测试面板（零随机暴击/连击/闪避/反击/击晕，便于精确断言）。
func phase2BaseAttrs(attack float64, defense float64, maxHP float64, speed float64) *AttributeInput {
	return &AttributeInput{
		Attack:    attack,
		Defense:   defense,
		MaxHP:     maxHP,
		Speed:     speed,
		MaxEnergy: DefaultMaxEnergy,
	}
}

//phase2Hero构造Phase 2测试用主角单位。
func phase2Hero(team Team, name string, attrs *AttributeInput, slotIndex int, extraSkills ...string) UnitInput {
	skills := []string{goldenNormal, goldenDeath}
	skills = append(skills, extraSkills...)
	return UnitInput{
		UnitTag:       characterUnitTag(team),
		DisplayName:   name,
		SpineTag:      "Unit.Spine.Character.Friendly",
		VisualScale:   1,
		Attributes:    attrs,
		SkillTags:     skills,
		SlotIndex:     slotIndex,
		IsHero:        boolPointer(true),
		CanBeTargeted: boolPointer(true),
		VisualKind:    VisualKindSpine,
	}
}

//phase2Companion构造Phase 2测试用可受击从属单位。
func phase2Companion(team Team, suffix string, name string, attrs *AttributeInput, slotIndex int, extraSkills ...string) UnitInput {
	skills := []string{goldenNormal}
	skills = append(skills, extraSkills...)
	return UnitInput{
		UnitTag:             "Battle.Unit." + string(team) + "." + suffix,
		DisplayName:         name,
		SpineTag:            "Unit.Spine.Monster.M1000090",
		VisualScale:         0.75,
		Attributes:          attrs,
		SkillTags:           skills,
		SlotIndex:           slotIndex,
		IsHero:              boolPointer(false),
		CanBeTargeted:       boolPointer(true),
		VisualKind:          VisualKindSpriteToken,
		VisualTemplateIndex: 2,
	}
}

//phase2StackTags返回指定阵营当前存活堆栈的全部单位标签顺序。
func phase2StackTags(s *sim, team Team) []string {
	stack := s.livingStack(team)
	tags := make([]string, 0, len(stack))
	for index, member := range stack {
		if member.slotID != index {
			return append(tags, "SLOT_MISMATCH:"+member.tag)
		}
		tags = append(tags, member.tag)
	}
	return tags
}

//TestPhase2SpawnPlacements验证4种SpawnPlacement的精确入位顺序与StepUnitSpawned/StepUnitMoved步骤。
func TestPhase2SpawnPlacements(t *testing.T) {
	cfg := goldenConfig(t)
	rules := Phase2DefaultRules()
	simulator, err := newSim(cfg, &Request{
		ProtocolVersion: ProtocolVersion,
		Seed:            goldenSeed,
		Rules:           &rules,
		Teams: map[string][]UnitInput{
			string(TeamMyself): {
				phase2Hero(TeamMyself, "主角", phase2BaseAttrs(1000, 100, 10000, 300), 0),
			},
			string(TeamEnemy): {
				phase2Hero(TeamEnemy, "木桩", phase2BaseAttrs(10, 0, 100000, 100), 0),
			},
		},
	})
	if err != nil {
		t.Fatalf("newSim: %v", err)
	}
	simulator.currentRound = 1
	hero := simulator.heroOf(TeamMyself)

	makeSummon := func(tag string, placement SpawnPlacement) SummonSpec {
		return SummonSpec{
			SummonTag:           tag,
			DisplayName:         tag,
			BaseAttack:          100,
			BaseDefense:         50,
			BaseMaxHP:           500,
			BaseSpeed:           200,
			SpawnPlacement:      placement,
			OverflowPolicy:      OverflowMergeStrongest,
			VisualTemplateIndex: 3,
		}
	}

	//1. PushFront: [S1(0), Hero(1)]
	simulator.executeSummonUnit(hero, makeSummon("S1_Front", SpawnPushFront))
	//2. PushBack: [S1(0), Hero(1), S2(2)]
	simulator.executeSummonUnit(hero, makeSummon("S2_Back", SpawnPushBack))
	//3. InsertBeforeHero: [S1(0), S3(1), Hero(2), S2(3)]
	simulator.executeSummonUnit(hero, makeSummon("S3_BeforeHero", SpawnInsertBeforeHero))
	//4. InsertBehindHero: [S1(0), S3(1), Hero(2), S4(3), S2(4)]
	simulator.executeSummonUnit(hero, makeSummon("S4_BehindHero", SpawnInsertBehindHero))

	stack := simulator.livingStack(TeamMyself)
	if len(stack) != 5 {
		t.Fatalf("expected 5 units in stack, got %d", len(stack))
	}
	wantNames := []string{"S1_Front", "S3_BeforeHero", "主角", "S4_BehindHero", "S2_Back"}
	for idx, want := range wantNames {
		if stack[idx].displayName != want || stack[idx].slotID != idx {
			t.Fatalf("slot %d mismatch: got name=%s slot=%d, want name=%s slot=%d",
				idx, stack[idx].displayName, stack[idx].slotID, want, idx)
		}
	}

	spawnSteps := 0
	moveSteps := 0
	for _, step := range simulator.steps {
		switch step.Type {
		case StepUnitSpawned:
			spawnSteps++
			if step.TargetSnapshot == nil || step.TargetSnapshot.VisualKind != VisualKindSpriteToken || step.TargetSnapshot.VisualTemplateIndex != 3 {
				t.Fatalf("spawned snapshot missing visual metadata: %+v", step.TargetSnapshot)
			}
			if step.TargetSnapshot.MaxEnergy != 0 || step.TargetSnapshot.Energy != 0 {
				t.Fatalf("summon must not have energy bar: max=%.0f cur=%.0f", step.TargetSnapshot.MaxEnergy, step.TargetSnapshot.Energy)
			}
		case StepUnitMoved:
			moveSteps++
			if len(step.SlotMoves) == 0 {
				t.Fatalf("UnitMoved must include SlotMoves")
			}
		}
	}
	if spawnSteps != 4 {
		t.Fatalf("expected 4 UnitSpawned steps, got %d", spawnSteps)
	}
	//PushFront、InsertBeforeHero、InsertBehindHero会产生位移，PushBack无位移。
	if moveSteps != 3 {
		t.Fatalf("expected 3 UnitMoved steps, got %d", moveSteps)
	}
}

//TestPhase2CompanionDeathCompaction验证从属阵亡自动出队紧缩补位并下发UnitDied(NonFatal)与UnitMoved步骤。
func TestPhase2CompanionDeathCompaction(t *testing.T) {
	cfg := goldenConfig(t)
	rules := Phase2DefaultRules()
	rules.MaxRoundLimit = 2

	guard := phase2Companion(TeamMyself, "Guard.Front", "前排护卫", phase2BaseAttrs(10, 0, 200, 10), 0)
	hero := phase2Hero(TeamMyself, "主角", phase2BaseAttrs(10, 0, 100000, 10), 1)
	back := phase2Companion(TeamMyself, "Archer.Back", "后排剑影", phase2BaseAttrs(10, 0, 5000, 10), 2)
	enemy := phase2Hero(TeamEnemy, "破阵者", phase2BaseAttrs(5000, 0, 100000, 400), 0)

	packet := goldenSimulate(t, cfg, &Request{
		ProtocolVersion: ProtocolVersion,
		Seed:            goldenSeed,
		Rules:           &rules,
		Teams: map[string][]UnitInput{
			string(TeamMyself): {guard, hero, back},
			string(TeamEnemy):  {enemy},
		},
	})

	var diedStep *Step
	var movedStep *Step
	for i := range packet.Steps {
		step := &packet.Steps[i]
		if step.Type == StepUnitDied && step.ActorUnitTag == guard.UnitTag {
			diedStep = step
		}
		if step.Type == StepUnitMoved && step.ActorTeam == TeamMyself {
			movedStep = step
		}
	}
	if diedStep == nil || !diedStep.NonFatal {
		t.Fatalf("expected NonFatal UnitDied for front guard, got %+v", diedStep)
	}
	if movedStep == nil {
		t.Fatalf("expected UnitMoved after front guard died")
	}
	if len(movedStep.SlotMoves) != 2 {
		t.Fatalf("expected 2 shifted units (hero & back), got %+v", movedStep.SlotMoves)
	}
	if movedStep.SlotMoves[0].UnitTag != TagUnitMyselfChar || movedStep.SlotMoves[0].FromSlot != 1 || movedStep.SlotMoves[0].ToSlot != 0 {
		t.Fatalf("hero must shift 1->0, got %+v", movedStep.SlotMoves[0])
	}
	if movedStep.SlotMoves[1].UnitTag != back.UnitTag || movedStep.SlotMoves[1].FromSlot != 2 || movedStep.SlotMoves[1].ToSlot != 1 {
		t.Fatalf("back companion must shift 2->1, got %+v", movedStep.SlotMoves[1])
	}
	if packet.FinalSides.Myself.Hero == nil || packet.FinalSides.Myself.Hero.SlotIndex != 0 {
		t.Fatalf("final hero slot must compact to 0, got %+v", packet.FinalSides.Myself.Hero)
	}
}

//TestPhase2TargetPolicies验证FrontFirst及5种破例TargetPolicy（SweepAll/Pierce/LockHero/SnipeBack/LowestHp）的精确寻靶与结算。
func TestPhase2TargetPolicies(t *testing.T) {
	cfg := goldenConfig(t)
	rules := Phase2DefaultRules()

	makeEnemyLineup := func() []UnitInput {
		return []UnitInput{
			phase2Companion(TeamEnemy, "Guard.0", "前盾", phase2BaseAttrs(10, 0, 5000, 10), 0),
			phase2Companion(TeamEnemy, "Mid.1", "中卫", phase2BaseAttrs(10, 0, 4000, 10), 1),
			phase2Hero(TeamEnemy, "敌主", phase2BaseAttrs(10, 0, 8000, 10), 2),
			phase2Companion(TeamEnemy, "Back.3", "尾宠", phase2BaseAttrs(10, 0, 3000, 10), 3),
		}
	}

	runSingleAttack := func(policy TargetPolicy, pierceRatio int, enemyUnits []UnitInput) *Packet {
		hero := phase2Hero(TeamMyself, "测试者", phase2BaseAttrs(1000, 0, 50000, 500), 0)
		hero.TargetPolicy = policy
		hero.PierceRatioBps = pierceRatio
		r := rules
		r.MaxRoundLimit = 1
		return goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &r,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {hero},
				string(TeamEnemy):  enemyUnits,
			},
		})
	}

	firstHeroAction := func(packet *Packet) Step {
		for _, step := range packet.Steps {
			if step.Type == StepAction && step.ActorUnitTag == TagUnitMyselfChar {
				return step
			}
		}
		t.Fatalf("missing hero action step")
		return Step{}
	}

	t.Run("FrontFirst", func(t *testing.T) {
		step := firstHeroAction(runSingleAttack(TargetFrontFirst, 0, makeEnemyLineup()))
		if len(step.Outcomes) != 1 || step.Outcomes[0].TargetUnitTag != "Battle.Unit.Enemy.Guard.0" {
			t.Fatalf("FrontFirst must hit Pos 0 guard only, got %+v", step.Outcomes)
		}
	})

	t.Run("LockHero", func(t *testing.T) {
		step := firstHeroAction(runSingleAttack(TargetLockHero, 0, makeEnemyLineup()))
		if len(step.Outcomes) != 1 || step.Outcomes[0].TargetUnitTag != TagUnitEnemyChar {
			t.Fatalf("LockHero must bypass front guard and hit enemy hero, got %+v", step.Outcomes)
		}
	})

	t.Run("SnipeBack", func(t *testing.T) {
		step := firstHeroAction(runSingleAttack(TargetSnipeBack, 0, makeEnemyLineup()))
		if len(step.Outcomes) != 1 || step.Outcomes[0].TargetUnitTag != "Battle.Unit.Enemy.Back.3" {
			t.Fatalf("SnipeBack must hit last unit in stack, got %+v", step.Outcomes)
		}
	})

	t.Run("LowestHpAndDeterministicTieBreak", func(t *testing.T) {
		//Back.3血量3000最低。
		step := firstHeroAction(runSingleAttack(TargetLowestHp, 0, makeEnemyLineup()))
		if len(step.Outcomes) != 1 || step.Outcomes[0].TargetUnitTag != "Battle.Unit.Enemy.Back.3" {
			t.Fatalf("LowestHp must hit 3000-hp unit, got %+v", step.Outcomes)
		}
		//同血量平票：按SlotIndex最小优先。
		tied := []UnitInput{
			phase2Companion(TeamEnemy, "Tie.0", "平票前", phase2BaseAttrs(10, 0, 3000, 10), 0),
			phase2Hero(TeamEnemy, "敌主", phase2BaseAttrs(10, 0, 3000, 10), 1),
		}
		tieStep := firstHeroAction(runSingleAttack(TargetLowestHp, 0, tied))
		if len(tieStep.Outcomes) != 1 || tieStep.Outcomes[0].TargetUnitTag != "Battle.Unit.Enemy.Tie.0" {
			t.Fatalf("LowestHp tie-break must pick smallest SlotIndex, got %+v", tieStep.Outcomes)
		}
	})

	t.Run("SweepAllIndependentResolution", func(t *testing.T) {
		lineup := makeEnemyLineup()
		lineup[0].Attributes.Defense = 0
		lineup[1].Attributes.Defense = 61500 //减伤50%
		lineup[2].Attributes.Dodge = 10000   //必闪避
		lineup[3].Attributes.Defense = 0
		step := firstHeroAction(runSingleAttack(TargetSweepAll, 0, lineup))
		if len(step.Outcomes) != 4 {
			t.Fatalf("SweepAll must produce 4 outcomes in one step, got %d", len(step.Outcomes))
		}
		if !step.Outcomes[0].Hit || step.Outcomes[0].Damage != 1000 {
			t.Fatalf("Guard.0 expected 1000 damage, got %+v", step.Outcomes[0])
		}
		if !step.Outcomes[1].Hit || step.Outcomes[1].Damage != 500 {
			t.Fatalf("Mid.1 (61500 def) expected 500 damage, got %+v", step.Outcomes[1])
		}
		if !step.Outcomes[2].Dodged || step.Outcomes[2].Hit {
			t.Fatalf("Enemy hero (10000 dodge) must dodge independently, got %+v", step.Outcomes[2])
		}
		if !step.Outcomes[3].Hit || step.Outcomes[3].Damage != 1000 {
			t.Fatalf("Back.3 expected 1000 damage, got %+v", step.Outcomes[3])
		}
	})

	t.Run("PiercePos0ToPos1AndFallbackAndSingleUnit", func(t *testing.T) {
		//1) 优先Pos 0 -> Pos 1，默认5000 bps = 50%
		step := firstHeroAction(runSingleAttack(TargetPierce, 5000, makeEnemyLineup()))
		if len(step.Outcomes) != 2 {
			t.Fatalf("Pierce must hit 2 targets, got %d", len(step.Outcomes))
		}
		if step.Outcomes[0].TargetUnitTag != "Battle.Unit.Enemy.Guard.0" || step.Outcomes[0].Damage != 1000 {
			t.Fatalf("Pierce primary wrong: %+v", step.Outcomes[0])
		}
		if step.Outcomes[1].TargetUnitTag != "Battle.Unit.Enemy.Mid.1" || step.Outcomes[1].Damage != 500 {
			t.Fatalf("Pierce secondary expected Mid.1 for 500 dmg, got %+v", step.Outcomes[1])
		}

		//2) 无其他从属时波及敌方主角（[Guard.0, EnemyHero]），且支持自定义穿透比例6000 bps
		twoUnits := []UnitInput{
			phase2Companion(TeamEnemy, "Guard.0", "前盾", phase2BaseAttrs(10, 0, 5000, 10), 0),
			phase2Hero(TeamEnemy, "敌主", phase2BaseAttrs(10, 0, 8000, 10), 1),
		}
		stepHero := firstHeroAction(runSingleAttack(TargetPierce, 6000, twoUnits))
		if len(stepHero.Outcomes) != 2 || stepHero.Outcomes[1].TargetUnitTag != TagUnitEnemyChar || stepHero.Outcomes[1].Damage != 600 {
			t.Fatalf("Pierce fallback to hero expected 600 dmg, got %+v", stepHero.Outcomes)
		}

		//3) 敌方仅剩1个存活单位时绝不重复波及同一目标
		solo := []UnitInput{
			phase2Hero(TeamEnemy, "孤主", phase2BaseAttrs(10, 0, 8000, 10), 0),
		}
		stepSolo := firstHeroAction(runSingleAttack(TargetPierce, 5000, solo))
		if len(stepSolo.Outcomes) != 1 || stepSolo.Outcomes[0].TargetUnitTag != TagUnitEnemyChar {
			t.Fatalf("Pierce must not double-hit sole surviving target, got %+v", stepSolo.Outcomes)
		}
	})
}

//TestPhase2PetIndependentLifecycleAndEvents验证常驻灵宠独立受击、加盾、治疗、战死不终局，广播OnSelfDied/OnAllyDied，以及反击/能量约束。
func TestPhase2PetIndependentLifecycleAndEvents(t *testing.T) {
	cfg := goldenConfig(t)
	rules := Phase2DefaultRules()
	rules.MaxRoundLimit = 4

	customSkills := map[string]*SkillSpec{
		"Battle.Occultism.Test.PetSelfShieldHeal": {
			SkillTag:      "Battle.Occultism.Test.PetSelfShieldHeal",
			Category:      "PassiveTrigger",
			TriggerTiming: "OnBattleStart",
			AtomicEffects: []AtomicEffectSpec{
				{EffectType: "AddShield", AffectEnemySide: false, ScaleStat: "SelfMaxHp", MultiplierBps: 2000, ChanceBps: 10000},
				{EffectType: "Heal", AffectEnemySide: false, ScaleStat: "SelfMaxHp", MultiplierBps: 1000, ChanceBps: 10000},
			},
		},
		"Battle.Occultism.Test.PetOnSelfDied": {
			SkillTag:      "Battle.Occultism.Test.PetOnSelfDied",
			Category:      "PassiveTrigger",
			TriggerTiming: "OnSelfDied",
			AtomicEffects: []AtomicEffectSpec{
				{EffectType: "DirectDamage", AffectEnemySide: true, TargetPolicy: TargetLockHero, ScaleStat: "Attack", MultiplierBps: 15000, CanCrit: false, IgnoreDodge: true, ChanceBps: 10000},
			},
		},
		"Battle.Occultism.Test.HeroOnAllyDied": {
			SkillTag:      "Battle.Occultism.Test.HeroOnAllyDied",
			Category:      "PassiveTrigger",
			TriggerTiming: "OnAllyDied",
			AtomicEffects: []AtomicEffectSpec{
				{EffectType: "AddShield", AffectEnemySide: false, ScaleStat: "SelfMaxHp", MultiplierBps: 1000, ChanceBps: 10000},
			},
		},
	}

	pet := UnitInput{
		UnitTag:       TagUnitMyselfPet,
		DisplayName:   "护主青龙",
		SpineTag:      "Unit.Spine.Pet.P1150010",
		VisualScale:   0.72,
		Attributes:    phase2BaseAttrs(500, 0, 1000, 50),
		SkillTags:     []string{goldenNormal, "Battle.Occultism.Test.PetSelfShieldHeal", "Battle.Occultism.Test.PetOnSelfDied"},
		SlotIndex:     0,
		IsHero:        boolPointer(false),
		CanBeTargeted: boolPointer(true),
		VisualKind:    VisualKindSpine,
	}
	hero := phase2Hero(TeamMyself, "主角", phase2BaseAttrs(100, 0, 10000, 10), 1, "Battle.Occultism.Test.HeroOnAllyDied")
	enemy := phase2Hero(TeamEnemy, "强敌", phase2BaseAttrs(3000, 0, 50000, 400), 0)

	packet := goldenSimulate(t, cfg, &Request{
		ProtocolVersion: ProtocolVersion,
		Seed:            goldenSeed,
		Rules:           &rules,
		CustomSkills:    customSkills,
		Teams: map[string][]UnitInput{
			string(TeamMyself): {pet, hero},
			string(TeamEnemy):  {enemy},
		},
	})

	petShielded := false
	petDiedNonFatal := false
	selfDiedTriggered := false
	allyDiedTriggered := false
	for _, step := range packet.Steps {
		if step.Type == StepAction && step.SkillTag == "Battle.Occultism.Test.PetSelfShieldHeal" {
			for _, out := range step.Outcomes {
				if out.TargetUnitTag == TagUnitMyselfPet && out.ShieldGain == 200 {
					petShielded = true
				}
			}
		}
		if step.Type == StepUnitDied && step.ActorUnitTag == TagUnitMyselfPet && step.NonFatal {
			petDiedNonFatal = true
		}
		if step.Type == StepAction && step.SkillTag == "Battle.Occultism.Test.PetOnSelfDied" {
			for _, out := range step.Outcomes {
				if out.TargetUnitTag == TagUnitEnemyChar && out.Damage == 750 {
					selfDiedTriggered = true
				}
			}
		}
		if step.Type == StepAction && step.SkillTag == "Battle.Occultism.Test.HeroOnAllyDied" {
			for _, out := range step.Outcomes {
				if out.TargetUnitTag == TagUnitMyselfChar && out.ShieldGain == 1000 {
					allyDiedTriggered = true
				}
			}
		}
	}
	if !petShielded {
		t.Fatalf("Phase 2 pet must be able to receive its own shield (200)")
	}
	if !petDiedNonFatal {
		t.Fatalf("Phase 2 pet must die as NonFatal")
	}
	if !selfDiedTriggered {
		t.Fatalf("pet death must broadcast OnSelfDied and deal 750 deathrattle damage")
	}
	if !allyDiedTriggered {
		t.Fatalf("pet death must broadcast OnAllyDied to hero and grant 1000 shield")
	}
	if packet.Result.EndReason != EndTimeout {
		t.Fatalf("pet death must not end battle early, got %s", packet.Result.EndReason)
	}

	//验证普通从属默认不可反击，显式AllowCounter=true的护卫可以反击。
	guardAttrs := phase2BaseAttrs(300, 0, 20000, 10)
	guardAttrs.Counter = 10000
	noCounterGuard := phase2Companion(TeamMyself, "NoCounter", "普通灵傀", guardAttrs, 0, goldenCounter)
	allowCounterGuard := phase2Companion(TeamMyself, "CounterGuard", "反击铁卫", guardAttrs, 0, goldenCounter)
	allowCounterGuard.AllowCounter = boolPointer(true)

	checkCounter := func(guard UnitInput) bool {
		r := rules
		r.MaxRoundLimit = 2
		p := goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &r,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {guard, phase2Hero(TeamMyself, "主角", phase2BaseAttrs(10, 0, 20000, 10), 1)},
				string(TeamEnemy):  {phase2Hero(TeamEnemy, "攻击者", phase2BaseAttrs(100, 0, 20000, 400), 0)},
			},
		})
		for _, step := range p.Steps {
			if step.Type == StepAction && step.IsCounter && step.ActorUnitTag == guard.UnitTag {
				return true
			}
		}
		return false
	}
	if checkCounter(noCounterGuard) {
		t.Fatalf("companion with default AllowCounter=false must not counter")
	}
	if !checkCounter(allowCounterGuard) {
		t.Fatalf("guard with explicit AllowCounter=true must counter")
	}
}

//TestPhase2HeroDeathInAnySlotAndSimultaneousDraw验证主角在前/中/后排阵亡立刻终局及双主角同归判Draw。
func TestPhase2HeroDeathInAnySlotAndSimultaneousDraw(t *testing.T) {
	cfg := goldenConfig(t)
	rules := Phase2DefaultRules()

	for _, heroSlot := range []int{0, 1, 2} {
		t.Run("HeroAtSlot"+strconv.Itoa(heroSlot), func(t *testing.T) {
			enemyUnits := []UnitInput{
				phase2Companion(TeamEnemy, "G1", "护卫甲", phase2BaseAttrs(10, 0, 99999, 10), 0),
				phase2Companion(TeamEnemy, "G2", "护卫乙", phase2BaseAttrs(10, 0, 99999, 10), 1),
				phase2Hero(TeamEnemy, "敌方主角", phase2BaseAttrs(10, 0, 500, 10), 2),
			}
			//把敌方主角放到目标槽位
			if heroSlot == 0 {
				enemyUnits[0].SlotIndex = 1
				enemyUnits[1].SlotIndex = 2
				enemyUnits[2].SlotIndex = 0
			} else if heroSlot == 1 {
				enemyUnits[0].SlotIndex = 0
				enemyUnits[1].SlotIndex = 2
				enemyUnits[2].SlotIndex = 1
			}
			assassin := phase2Hero(TeamMyself, "斩首刺客", phase2BaseAttrs(5000, 0, 50000, 500), 0)
			assassin.TargetPolicy = TargetLockHero

			packet := goldenSimulate(t, cfg, &Request{
				ProtocolVersion: ProtocolVersion,
				Seed:            goldenSeed,
				Rules:           &rules,
				Teams: map[string][]UnitInput{
					string(TeamMyself): {assassin},
					string(TeamEnemy):  enemyUnits,
				},
			})
			if packet.Result.EndReason != EndSuccess || packet.Result.Winner != TeamMyself {
				t.Fatalf("hero death at slot %d must end battle immediately with Myself win, got %+v", heroSlot, packet.Result)
			}
			//场上仍有2个存活护卫，但战斗已立即终局
			aliveCompanions := 0
			for _, comp := range packet.FinalSides.Enemy.Companions {
				if comp.HP > 0 {
					aliveCompanions++
				}
			}
			if aliveCompanions != 2 {
				t.Fatalf("expected 2 surviving enemy companions when enemy hero died, got %d", aliveCompanions)
			}
		})
	}

	t.Run("SimultaneousHeroDeathIsDraw", func(t *testing.T) {
		//攻击方打死敌方主角，同一步通过OnDamaged反伤打死己方主角 -> 同一步双主角归零判Draw。
		customSkills := map[string]*SkillSpec{
			"Battle.Occultism.Test.MutualThorns": {
				SkillTag:      "Battle.Occultism.Test.MutualThorns",
				Category:      "PassiveTrigger",
				TriggerTiming: "OnDamaged",
				AtomicEffects: []AtomicEffectSpec{
					{EffectType: "DirectDamage", AffectEnemySide: true, TargetPolicy: TargetLockHero, ScaleStat: "Attack", MultiplierBps: 10000, CanCrit: false, IgnoreDodge: true, ChanceBps: 10000},
				},
			},
		}
		//注意：在敌人hp归零时sendEvent(target, OnDamaged)仍会被调用；测试用一个高攻低血的双方互相一击归零场景。
		//更直接的同一步双归零：主角A施放一个同时对敌主和己方造成致命伤的技能。
		customSkills["Battle.Trick.Active.MutualBoom"] = &SkillSpec{
			SkillTag:      "Battle.Trick.Active.MutualBoom",
			Category:      "ActiveUlt",
			EnergyCost:    1000,
			AnimationSlot: "Skill",
			AtomicEffects: []AtomicEffectSpec{
				{EffectType: "DirectDamage", AffectEnemySide: true, TargetPolicy: TargetLockHero, ScaleStat: "Attack", MultiplierBps: 10000, CanCrit: false, IgnoreDodge: true, ChanceBps: 10000},
				{EffectType: "DirectDamage", AffectEnemySide: false, ScaleStat: "Attack", MultiplierBps: 10000, CanCrit: false, IgnoreDodge: true, ChanceBps: 10000},
			},
		}
		//用一个OnBattleStart自爆技能同时把敌主和自己打到0血
		customSkills["Battle.Occultism.Test.MutualStartBoom"] = &SkillSpec{
			SkillTag:      "Battle.Occultism.Test.MutualStartBoom",
			Category:      "PassiveTrigger",
			TriggerTiming: "OnBattleStart",
			AtomicEffects: []AtomicEffectSpec{
				{EffectType: "DirectDamage", AffectEnemySide: true, TargetPolicy: TargetLockHero, ScaleStat: "Attack", MultiplierBps: 10000, CanCrit: false, IgnoreDodge: true, ChanceBps: 10000},
				{EffectType: "DirectDamage", AffectEnemySide: false, ScaleStat: "Attack", MultiplierBps: 10000, CanCrit: false, IgnoreDodge: true, ChanceBps: 10000},
			},
		}
		packet := goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			CustomSkills:    customSkills,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {phase2Hero(TeamMyself, "同归甲", phase2BaseAttrs(5000, 0, 1000, 300), 0, "Battle.Occultism.Test.MutualStartBoom")},
				string(TeamEnemy):  {phase2Hero(TeamEnemy, "同归乙", phase2BaseAttrs(100, 0, 1000, 200), 0)},
			},
		})
		if !packet.Result.Draw || packet.Result.EndReason != EndDraw || packet.Result.Winner != TeamInvalid {
			t.Fatalf("simultaneous hero death must be Draw, got %+v", packet.Result)
		}
		if packet.Result.MyselfLivesDelta != 0 || packet.Result.MyselfVictoriesDelta != 0 {
			t.Fatalf("Draw must have zero lives/victories deltas, got %+v", packet.Result)
		}
	})
}

//TestPhase2BuildSidesHeroRecognition验证Pos 0为护卫时buildSides仍严格按isHero识别Hero与Companions[]。
func TestPhase2BuildSidesHeroRecognition(t *testing.T) {
	cfg := goldenConfig(t)
	rules := Phase2DefaultRules()
	rules.MaxRoundLimit = 1

	guard := phase2Companion(TeamMyself, "Guard.Front", "前排护卫", phase2BaseAttrs(100, 100, 5000, 100), 0)
	guard.VisualKind = VisualKindSpriteToken
	guard.VisualTemplateIndex = 5
	hero := phase2Hero(TeamMyself, "真主角", phase2BaseAttrs(500, 200, 12000, 200), 1)
	pet := UnitInput{
		UnitTag:       TagUnitMyselfPet,
		DisplayName:   "常驻灵宠",
		SpineTag:      "Unit.Spine.Pet.P1110010",
		VisualScale:   1.2,
		Attributes:    phase2BaseAttrs(200, 50, 4000, 150),
		SkillTags:     []string{goldenPetSkill},
		SlotIndex:     2,
		IsHero:        boolPointer(false),
		CanBeTargeted: boolPointer(true),
		VisualKind:    VisualKindSpine,
	}

	packet := goldenSimulate(t, cfg, &Request{
		ProtocolVersion: ProtocolVersion,
		Seed:            goldenSeed,
		Rules:           &rules,
		Teams: map[string][]UnitInput{
			string(TeamMyself): {guard, hero, pet},
			string(TeamEnemy):  {phase2Hero(TeamEnemy, "敌主", phase2BaseAttrs(100, 0, 20000, 100), 0)},
		},
	})

	side := packet.InitialSides.Myself
	if side.Hero == nil || side.Hero.UnitTag != TagUnitMyselfChar || !side.Hero.IsHero || side.Hero.SlotIndex != 1 {
		t.Fatalf("Hero must be strictly identified by isHero at slot 1, got %+v", side.Hero)
	}
	if side.Character == nil || side.Character.UnitTag != TagUnitMyselfChar {
		t.Fatalf("legacy Character must also point to real hero, not Pos 0 guard: %+v", side.Character)
	}
	if side.DisplayName != "真主角" {
		t.Fatalf("side display name must come from real hero, got %q", side.DisplayName)
	}
	if side.Pet == nil || side.Pet.UnitTag != TagUnitMyselfPet {
		t.Fatalf("legacy Pet field must be populated, got %+v", side.Pet)
	}
	if len(side.Companions) != 2 {
		t.Fatalf("expected 2 companions, got %d", len(side.Companions))
	}
	if side.Companions[0].UnitTag != guard.UnitTag || side.Companions[0].SlotIndex != 0 ||
		side.Companions[0].VisualKind != VisualKindSpriteToken || side.Companions[0].VisualTemplateIndex != 5 {
		t.Fatalf("companion[0] metadata wrong: %+v", side.Companions[0])
	}
	if side.Companions[1].UnitTag != TagUnitMyselfPet || side.Companions[1].SlotIndex != 2 ||
		side.Companions[1].VisualKind != VisualKindSpine {
		t.Fatalf("companion[1] metadata wrong: %+v", side.Companions[1])
	}
}

//TestPhase2OverflowPolicies验证3种满员溢出策略（MergeStrongest 5层上限与无从属兜底、ShieldHero、ExplodeEnemy+亡语）。
func TestPhase2OverflowPolicies(t *testing.T) {
	cfg := goldenConfig(t)

	newFullSim := func(t *testing.T, maxUnits int, withCompanions bool) *sim {
		t.Helper()
		rules := Phase2DefaultRules()
		rules.MaxUnitsPerTeam = maxUnits
		myself := []UnitInput{
			phase2Hero(TeamMyself, "主角", phase2BaseAttrs(1000, 1000, 10000, 300), 0),
		}
		if withCompanions {
			myself = append(myself,
				phase2Companion(TeamMyself, "Weak.1", "弱从属", phase2BaseAttrs(200, 0, 2000, 100), 1),
				phase2Companion(TeamMyself, "Strong.2", "最强从属", phase2BaseAttrs(1000, 0, 5000, 100), 2),
				phase2Companion(TeamMyself, "Mid.3", "中从属", phase2BaseAttrs(500, 0, 3000, 100), 3),
				phase2Companion(TeamMyself, "Mid.4", "从属四", phase2BaseAttrs(400, 0, 3000, 100), 4),
			)
		}
		enemy := []UnitInput{
			phase2Hero(TeamEnemy, "敌主", phase2BaseAttrs(10, 0, 20000, 100), 1),
		}
		if withCompanions {
			enemy = []UnitInput{
				phase2Companion(TeamEnemy, "EnemyGuard.0", "敌前卫", phase2BaseAttrs(10, 0, 20000, 100), 0),
				phase2Hero(TeamEnemy, "敌主", phase2BaseAttrs(10, 0, 20000, 100), 1),
			}
		}
		s, err := newSim(cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): myself,
				string(TeamEnemy):  enemy,
			},
		})
		if err != nil {
			t.Fatalf("newSim: %v", err)
		}
		s.currentRound = 1
		return s
	}

	t.Run("MergeStrongestAndFiveStackCap", func(t *testing.T) {
		s := newFullSim(t, 5, true)
		hero := s.heroOf(TeamMyself)
		strong := s.unitByTag["Battle.Unit.Myself.Strong.2"]
		strong.hp = 1000 //先扣血以验证30%最大生命回复

		spec := SummonSpec{
			SummonTag:      "Battle.Summon.MergeTest",
			BaseAttack:     500,  //60% = +300攻
			BaseMaxHP:      1000, //60% = +600血
			BaseSpeed:      100,
			OverflowPolicy: OverflowMergeStrongest,
		}
		for i := 1; i <= 5; i++ {
			s.executeSummonUnit(hero, spec)
			if strong.mergeStacks != i {
				t.Fatalf("iteration %d: expected mergeStacks=%d, got %d", i, i, strong.mergeStacks)
			}
		}
		atkAt5 := strong.stat(config.StatAttack)
		maxHpAt5 := strong.maxHP()
		if atkAt5 != 1000+5*300 || maxHpAt5 != 5000+5*600 {
			t.Fatalf("after 5 merges expected atk=2500 maxHP=8000, got atk=%.0f maxHP=%.0f", atkAt5, maxHpAt5)
		}
		if strong.hp <= 1000 {
			t.Fatalf("MergeStrongest must heal target by 30%% maxHP, hp stayed %.0f", strong.hp)
		}

		//第6次溢出：触及5层上限，不再继续叠加攻与最大生命。
		s.executeSummonUnit(hero, spec)
		if strong.mergeStacks != MaxMergeStacks {
			t.Fatalf("mergeStacks must cap at %d, got %d", MaxMergeStacks, strong.mergeStacks)
		}
		if strong.stat(config.StatAttack) != atkAt5 || strong.maxHP() != maxHpAt5 {
			t.Fatalf("6th merge must not add attack/maxHP past cap: atk %.0f vs %.0f, maxHP %.0f vs %.0f",
				strong.stat(config.StatAttack), atkAt5, strong.maxHP(), maxHpAt5)
		}
		if len(s.livingStack(TeamMyself)) != 5 {
			t.Fatalf("overflow must not exceed 5 units, got %d", len(s.livingStack(TeamMyself)))
		}
	})

	t.Run("MergeStrongestNoCompanionFallback", func(t *testing.T) {
		//单核上限1（无从属可合并）：明确兜底为ShieldHero，不崩溃也不静默丢收益。
		s := newFullSim(t, 1, false)
		hero := s.heroOf(TeamMyself)
		s.executeSummonUnit(hero, SummonSpec{
			SummonTag:      "Battle.Summon.FallbackTest",
			BaseAttack:     500,
			BaseMaxHP:      1000,
			BaseSpeed:      100,
			OverflowPolicy: OverflowMergeStrongest,
		})
		if hero.shield != 800 {
			t.Fatalf("no-companion MergeStrongest fallback must shield hero for 800, got %.0f", hero.shield)
		}
		if hero.stat(config.StatDefense) != 1100 {
			t.Fatalf("fallback ShieldHero must grant +10%% defense (1100), got %.0f", hero.stat(config.StatDefense))
		}
	})

	t.Run("ShieldHero", func(t *testing.T) {
		s := newFullSim(t, 5, true)
		hero := s.heroOf(TeamMyself)
		s.executeSummonUnit(hero, SummonSpec{
			SummonTag:      "Battle.Summon.ShieldTest",
			BaseAttack:     500,
			BaseMaxHP:      2000, //80% = 1600护盾
			BaseSpeed:      100,
			OverflowPolicy: OverflowShieldHero,
		})
		if hero.shield != 1600 {
			t.Fatalf("ShieldHero expected 1600 shield, got %.0f", hero.shield)
		}
		if hero.stat(config.StatDefense) != 1100 {
			t.Fatalf("ShieldHero expected +10%% defense (1100), got %.0f", hero.stat(config.StatDefense))
		}
		//下回合初防御Buff到期恢复1000
		s.advanceRoundStartTurnEffects()
		if hero.stat(config.StatDefense) != 1000 {
			t.Fatalf("ShieldHero +10%% defense buff must expire after 1 round, got %.0f", hero.stat(config.StatDefense))
		}
		foundOverflow := false
		for _, step := range s.steps {
			if step.Type == StepUnitOverflow && step.OverflowPolicy == OverflowShieldHero {
				foundOverflow = true
			}
		}
		if !foundOverflow {
			t.Fatalf("expected StepUnitOverflow with OverflowShieldHero")
		}
	})

	t.Run("ExplodeEnemyWithDeathrattle", func(t *testing.T) {
		s := newFullSim(t, 5, true)
		hero := s.heroOf(TeamMyself)
		enemyHero := s.heroOf(TeamEnemy)
		enemyGuard := s.unitByTag["Battle.Unit.Enemy.EnemyGuard.0"]

		s.executeSummonUnit(hero, SummonSpec{
			SummonTag:      "Battle.Summon.ExplodeTest",
			BaseAttack:     1000, //120%直伤 = 1200
			BaseMaxHP:      1000,
			BaseSpeed:      100,
			TargetPolicy:   TargetLockHero,
			OverflowPolicy: OverflowExplodeEnemy,
			DeathEffects: []AtomicEffectSpec{
				//自身亡语：再对敌前卫造成500直伤
				{EffectType: "DirectDamage", AffectEnemySide: true, TargetPolicy: TargetFrontFirst, ScaleStat: "Attack", MultiplierBps: 5000, CanCrit: false, IgnoreDodge: true, ChanceBps: 10000},
			},
		})
		if enemyHero.maxHP()-enemyHero.hp != 1200 {
			t.Fatalf("ExplodeEnemy LockHero expected 1200 damage to enemy hero, got %.0f", enemyHero.maxHP()-enemyHero.hp)
		}
		if enemyGuard.maxHP()-enemyGuard.hp != 500 {
			t.Fatalf("ExplodeEnemy deathrattle expected 500 damage to enemy guard, got %.0f", enemyGuard.maxHP()-enemyGuard.hp)
		}
	})
}

//TestPhase2SacrificeAndMaxChainDepth验证SacrificeUnit献祭收益/亡语及MaxChainDepth=8无限递归防死循环保护。
func TestPhase2SacrificeAndMaxChainDepth(t *testing.T) {
	cfg := goldenConfig(t)
	rules := Phase2DefaultRules()

	t.Run("SacrificeTriggersDeathrattleAndRewards", func(t *testing.T) {
		customSkills := map[string]*SkillSpec{
			"Battle.Occultism.Test.SacrificeOnStart": {
				SkillTag:      "Battle.Occultism.Test.SacrificeOnStart",
				Category:      "PassiveTrigger",
				TriggerTiming: "OnBattleStart",
				AtomicEffects: []AtomicEffectSpec{
					{
						EffectType: "SacrificeUnit",
						ChanceBps:  10000,
						Sacrifice: &SacrificeSpec{
							Selector:         SacrificeFrontCompanion,
							ShieldHeroPctBps: 5000, //50% * 2000 = 1000护盾
							EnergyGain:       2500,
						},
					},
				},
			},
		}
		sac := phase2Companion(TeamMyself, "Sac.0", "献祭灵傀", phase2BaseAttrs(400, 0, 2000, 10), 0)
		sac.DeathEffects = []AtomicEffectSpec{
			{EffectType: "DirectDamage", AffectEnemySide: true, TargetPolicy: TargetLockHero, ScaleStat: "Attack", MultiplierBps: 20000, CanCrit: false, IgnoreDodge: true, ChanceBps: 10000},
		}
		hero := phase2Hero(TeamMyself, "祭司", phase2BaseAttrs(10, 0, 10000, 10), 1, "Battle.Occultism.Test.SacrificeOnStart")
		enemy := phase2Hero(TeamEnemy, "木桩", phase2BaseAttrs(10, 0, 20000, 10), 0)
		r := rules
		r.MaxRoundLimit = 1

		packet := goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &r,
			CustomSkills:    customSkills,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {sac, hero},
				string(TeamEnemy):  {enemy},
			},
		})

		gotShieldGain := 0.0
		gotEnergyGain := 0.0
		for _, step := range packet.Steps {
			if step.Type == StepAction && step.SkillTag == "Battle.Occultism.Test.SacrificeOnStart" {
				for _, out := range step.Outcomes {
					if out.TargetUnitTag == TagUnitMyselfChar {
						gotShieldGain += out.ShieldGain
						gotEnergyGain += out.EnergyDelta
					}
				}
			}
		}
		if gotShieldGain != 1000 {
			t.Fatalf("sacrifice must grant 1000 shield to hero, got %.0f", gotShieldGain)
		}
		if gotEnergyGain != 2500 {
			t.Fatalf("sacrifice must grant 2500 energy to hero, got %.0f", gotEnergyGain)
		}
		if packet.FinalSides.Enemy.Hero.MaxHP-packet.FinalSides.Enemy.Hero.HP < 800 {
			t.Fatalf("sacrificed companion deathrattle must deal 800 dmg, enemy lost %.0f",
				packet.FinalSides.Enemy.Hero.MaxHP-packet.FinalSides.Enemy.Hero.HP)
		}
	})

	t.Run("MaxChainDepthPreventsInfiniteLoop", func(t *testing.T) {
		//构造无限自递归链：满员5单位时召唤ExplodeEnemy，其亡语再次召唤ExplodeEnemy（无限套娃）。
		var loopSkillTag = "Battle.Occultism.Test.InfiniteExplodeChain"
		loopSummon := SummonSpec{
			SummonTag:      "Battle.Summon.InfiniteLoop",
			BaseAttack:     10,
			BaseMaxHP:      100,
			BaseSpeed:      100,
			OverflowPolicy: OverflowExplodeEnemy,
			TargetPolicy:   TargetFrontFirst,
			DeathSkillTag:  loopSkillTag,
		}
		customSkills := map[string]*SkillSpec{
			loopSkillTag: {
				SkillTag:      loopSkillTag,
				Category:      "PassiveTrigger",
				TriggerTiming: "OnBattleStart",
				AtomicEffects: []AtomicEffectSpec{
					{EffectType: "SummonUnit", ChanceBps: 10000, Summon: &loopSummon},
				},
			},
		}
		r := rules
		r.MaxRoundLimit = 1
		packet := goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &r,
			CustomSkills:    customSkills,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {
					phase2Hero(TeamMyself, "主", phase2BaseAttrs(10, 0, 100000, 10), 0, loopSkillTag),
					phase2Companion(TeamMyself, "C1", "从1", phase2BaseAttrs(10, 0, 100000, 10), 1),
					phase2Companion(TeamMyself, "C2", "从2", phase2BaseAttrs(10, 0, 100000, 10), 2),
					phase2Companion(TeamMyself, "C3", "从3", phase2BaseAttrs(10, 0, 100000, 10), 3),
					phase2Companion(TeamMyself, "C4", "从4", phase2BaseAttrs(10, 0, 100000, 10), 4),
				},
				string(TeamEnemy): {
					phase2Hero(TeamEnemy, "木桩", phase2BaseAttrs(10, 0, 100000, 10), 0),
				},
			},
		})
		if packet.Result.EndReason == EndError {
			t.Fatalf("infinite summon/deathrattle chain must be truncated cleanly by MaxChainDepth=%d, not EndError", MaxChainDepth)
		}
		if !packet.Result.ChainTruncated {
			t.Fatalf("expected Result.ChainTruncated=true when recursion hits MaxChainDepth=%d", MaxChainDepth)
		}
		overflowCount := 0
		for _, step := range packet.Steps {
			if step.Type == StepUnitOverflow {
				overflowCount++
			}
		}
		if overflowCount == 0 || overflowCount > MaxChainDepth {
			t.Fatalf("expected overflow count bounded by MaxChainDepth=%d, got %d", MaxChainDepth, overflowCount)
		}
		t.Logf("infinite loop safely truncated: overflows=%d steps=%d", overflowCount, len(packet.Steps))
	})
}

//TestPhase2FourDaoBodiesIntegration验证4大道体（WanShou/JueYing/LianKui/WuGou）的Phase 2追加规则。
func TestPhase2FourDaoBodiesIntegration(t *testing.T) {
	cfg := goldenConfig(t)

	t.Run("WanShouInheritanceAndAutoSummon", func(t *testing.T) {
		rules := Phase2DefaultRules()
		rules.MaxRoundLimit = 6
		hero := phase2Hero(TeamMyself, "万兽真君", phase2BaseAttrs(1000, 1000, 10000, 100), 0)
		hero.DaoBodyTag = "DaoBody.WanShou"
		enemy := phase2Hero(TeamEnemy, "木桩", phase2BaseAttrs(1, 0, 500000, 100), 0)

		packet := goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {hero},
				string(TeamEnemy):  {enemy},
			},
		})

		var firstSpawn *Step
		overflowMerges := 0
		for i := range packet.Steps {
			step := &packet.Steps[i]
			if step.Type == StepUnitSpawned && step.SummonTag == TagSummonWanShouGuard && firstSpawn == nil {
				firstSpawn = step
			}
			if step.Type == StepUnitOverflow && step.OverflowPolicy == OverflowMergeStrongest {
				overflowMerges++
			}
		}
		if firstSpawn == nil {
			t.Fatalf("WanShou must auto-summon GuardGolem on round start")
		}
		if firstSpawn.SpawnPlacement != SpawnPushFront || firstSpawn.TargetSnapshot.SlotIndex != 0 {
			t.Fatalf("WanShou guard must PushFront to Pos 0, got placement=%s slot=%d",
				firstSpawn.SpawnPlacement, firstSpawn.TargetSnapshot.SlotIndex)
		}
		//防御1000 -> 生命继承+40% (10000*0.3*1.4=4200)，防御继承+50% (1000*0.5*1.5=750)
		if firstSpawn.TargetSnapshot.MaxHP != 4200 || firstSpawn.TargetSnapshot.Defense != 750 {
			t.Fatalf("WanShou summon inheritance mismatch: got hp=%.0f def=%.0f, want hp=4200 def=750",
				firstSpawn.TargetSnapshot.MaxHP, firstSpawn.TargetSnapshot.Defense)
		}
		//6回合共触发6次召唤，前4次填满至5单位，后2次溢出触发MergeStrongest
		if overflowMerges < 1 {
			t.Fatalf("WanShou must overflow via MergeStrongest once 5 units are on board, got %d merges", overflowMerges)
		}

		//校验生命继承上限+160%（防御5000本应+200%，钳制为+160%）
		derived, err := EvaluateDerived(DerivedInput{
			DaoBodyTag: "DaoBody.WanShou",
			Attributes: derivedAttributes(map[config.StatKind]float64{config.StatDefense: 5000}),
			Context:    DerivedContext{Phase2StackEnabled: true},
		})
		if err != nil {
			t.Fatalf("EvaluateDerived: %v", err)
		}
		if derived.Meta.SummonHpInheritBonusBps != 16000 {
			t.Fatalf("WanShou summon HP inherit cap must be 16000 bps, got %.0f", derived.Meta.SummonHpInheritBonusBps)
		}
	})

	t.Run("JueYingCap3AndUltLockHero", func(t *testing.T) {
		rules := Phase2DefaultRules()
		jueHero := phase2Hero(TeamMyself, "绝影剑尊", phase2BaseAttrs(2000, 100, 10000, 500), 0, "Battle.Trick.Active.TestJueUlt")
		jueHero.DaoBodyTag = "DaoBody.JueYing"

		//初始传4个单位应被MaxUnitsOverride=3拦截
		if _, err := Simulate(cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {
					jueHero,
					phase2Companion(TeamMyself, "A1", "从1", phase2BaseAttrs(10, 0, 1000, 10), 1),
					phase2Companion(TeamMyself, "A2", "从2", phase2BaseAttrs(10, 0, 1000, 10), 2),
					phase2Companion(TeamMyself, "A3", "从3", phase2BaseAttrs(10, 0, 1000, 10), 3),
				},
				string(TeamEnemy): {phase2Hero(TeamEnemy, "木桩", phase2BaseAttrs(10, 0, 10000, 100), 0)},
			},
		}); err == nil {
			t.Fatalf("JueYing Phase 2 must reject 4 initial units (MaxUnitsOverride=3)")
		}

		//满3单位后再召唤应触发溢出；且主动大招未配TargetPolicy时自动获得LockHero直切敌主
		customSkills := map[string]*SkillSpec{
			"Battle.Trick.Active.TestJueUlt": {
				SkillTag:      "Battle.Trick.Active.TestJueUlt",
				Category:      "ActiveUlt",
				EnergyCost:    2000,
				AnimationSlot: "Skill",
				AtomicEffects: []AtomicEffectSpec{
					{EffectType: "DirectDamage", AffectEnemySide: true, ScaleStat: "Attack", MultiplierBps: 20000, CanCrit: false, IgnoreDodge: true, ChanceBps: 10000},
				},
			},
			"Battle.Occultism.Test.JueSummonCheck": {
				SkillTag:      "Battle.Occultism.Test.JueSummonCheck",
				Category:      "PassiveTrigger",
				TriggerTiming: "OnBattleStart",
				AtomicEffects: []AtomicEffectSpec{
					{
						EffectType: "SummonUnit",
						ChanceBps:  10000,
						Summon: &SummonSpec{
							SummonTag:      "Battle.Summon.JueCap",
							BaseAttack:     100,
							BaseMaxHP:      1000,
							BaseSpeed:      100,
							OverflowPolicy: OverflowShieldHero,
						},
					},
				},
			},
		}
		jueHero.SkillTags = append(jueHero.SkillTags, "Battle.Occultism.Test.JueSummonCheck")
		r := rules
		r.MaxRoundLimit = 3
		packet := goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &r,
			CustomSkills:    customSkills,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {
					jueHero,
					phase2Companion(TeamMyself, "A1", "从1", phase2BaseAttrs(10, 0, 5000, 10), 1),
					phase2Companion(TeamMyself, "A2", "从2", phase2BaseAttrs(10, 0, 5000, 10), 2),
				},
				string(TeamEnemy): {
					phase2Companion(TeamEnemy, "EnemyGuard.0", "铁盾", phase2BaseAttrs(10, 0, 50000, 10), 0),
					phase2Hero(TeamEnemy, "敌主", phase2BaseAttrs(10, 0, 50000, 10), 1),
				},
			},
		})
		overflowAt3 := false
		ultLockedHero := false
		for _, step := range packet.Steps {
			if step.Type == StepUnitOverflow && step.SummonTag == "Battle.Summon.JueCap" {
				overflowAt3 = true
			}
			if step.Type == StepAction && step.SkillTag == "Battle.Trick.Active.TestJueUlt" {
				if step.TargetPolicy == TargetLockHero && len(step.Outcomes) == 1 && step.Outcomes[0].TargetUnitTag == TagUnitEnemyChar {
					ultLockedHero = true
				}
			}
		}
		if !overflowAt3 {
			t.Fatalf("JueYing must overflow summon at 3 units")
		}
		if !ultLockedHero {
			t.Fatalf("JueYing ActiveUlt must automatically LockHero and bypass EnemyGuard.0")
		}
	})

	t.Run("LianKuiCompanionDeathAndOverflowExplode", func(t *testing.T) {
		rules := Phase2DefaultRules()
		rules.MaxRoundLimit = 2
		hero := phase2Hero(TeamMyself, "炼傀魔尊", phase2BaseAttrs(10, 0, 10000, 10), 1)
		hero.DaoBodyTag = "DaoBody.LianKui"
		sac := phase2Companion(TeamMyself, "Puppet.0", "炸弹傀儡", phase2BaseAttrs(10, 0, 1000, 10), 0)
		//敌方前卫+敌主，前卫先秒杀我方Puppet.0
		enemyGuard := phase2Companion(TeamEnemy, "EG.0", "敌前卫", phase2BaseAttrs(5000, 0, 10000, 400), 0)
		enemyHero := phase2Hero(TeamEnemy, "敌主", phase2BaseAttrs(10, 0, 10000, 10), 1)

		packet := goldenSimulate(t, cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {sac, hero},
				string(TeamEnemy):  {enemyGuard, enemyHero},
			},
		})

		lianKuiHitBoth := false
		lianKuiEnergy := false
		for _, step := range packet.Steps {
			if step.Type == StepAction && step.SkillTag == TagDaoBodyLianKuiExplode {
				hitEG := false
				hitEH := false
				for _, out := range step.Outcomes {
					if out.TargetUnitTag == enemyGuard.UnitTag && out.Damage == 300 {
						hitEG = true
					}
					if out.TargetUnitTag == TagUnitEnemyChar && out.Damage == 300 {
						hitEH = true
					}
					if out.TargetUnitTag == TagUnitMyselfChar && out.EnergyDelta == 1500 {
						lianKuiEnergy = true
					}
				}
				if hitEG && hitEH {
					lianKuiHitBoth = true
				}
			}
		}
		if !lianKuiHitBoth || !lianKuiEnergy {
			t.Fatalf("LianKui companion death must deal 30%% maxHP (300) to all enemies and restore 1500 energy: hitBoth=%v energy=%v",
				lianKuiHitBoth, lianKuiEnergy)
		}

		//满员溢出时炼傀同样触发30%爆破与1500回能
		s, err := newSim(cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {
					hero,
					phase2Companion(TeamMyself, "P1", "傀1", phase2BaseAttrs(10, 0, 1000, 10), 1),
					phase2Companion(TeamMyself, "P2", "傀2", phase2BaseAttrs(10, 0, 1000, 10), 2),
					phase2Companion(TeamMyself, "P3", "傀3", phase2BaseAttrs(10, 0, 1000, 10), 3),
					phase2Companion(TeamMyself, "P4", "傀4", phase2BaseAttrs(10, 0, 1000, 10), 4),
				},
				string(TeamEnemy): {enemyGuard, enemyHero},
			},
		})
		if err != nil {
			t.Fatalf("newSim: %v", err)
		}
		s.currentRound = 1
		myHero := s.heroOf(TeamMyself)
		eHero := s.heroOf(TeamEnemy)
		s.executeSummonUnit(myHero, SummonSpec{
			SummonTag:      "Battle.Summon.LianKuiOverflow",
			BaseAttack:     100,
			BaseMaxHP:      2000, //30% = 600全屏伤
			BaseSpeed:      100,
			OverflowPolicy: OverflowShieldHero,
		})
		if eHero.maxHP()-eHero.hp != 600 {
			t.Fatalf("LianKui overflow must deal 600 AoE damage to enemy hero, got %.0f", eHero.maxHP()-eHero.hp)
		}
		if myHero.energy != 1500 {
			t.Fatalf("LianKui overflow must restore 1500 energy to hero, got %.0f", myHero.energy)
		}
	})

	t.Run("WuGouForbidSummonAndDynamicEmptySlots", func(t *testing.T) {
		rules := Phase2DefaultRules()
		hero := phase2Hero(TeamMyself, "无垢剑体", phase2BaseAttrs(1000, 1000, 10000, 100), 1)
		hero.DaoBodyTag = "DaoBody.WuGou"
		pet := phase2Companion(TeamMyself, "TempPet", "临时从属", phase2BaseAttrs(10, 0, 500, 10), 0)

		s, err := newSim(cfg, &Request{
			ProtocolVersion: ProtocolVersion,
			Seed:            goldenSeed,
			Rules:           &rules,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {pet, hero},
				string(TeamEnemy):  {phase2Hero(TeamEnemy, "木桩", phase2BaseAttrs(10, 0, 50000, 100), 0)},
			},
		})
		if err != nil {
			t.Fatalf("newSim: %v", err)
		}
		myHero := s.heroOf(TeamMyself)
		//开场2存活单位，MaxUnitsPerTeam=5 -> 3空槽 -> +3600增伤 / +2700减伤
		if myHero.stat(config.StatFinalDamageBonus) != 3600 || myHero.stat(config.StatFinalDamageReduction) != 2700 {
			t.Fatalf("WuGou with 1 companion expected 3600/2700, got %.0f/%.0f",
				myHero.stat(config.StatFinalDamageBonus), myHero.stat(config.StatFinalDamageReduction))
		}
		//禁止战内召唤：调用SummonUnit不得生成新单位也不得触发溢出
		s.executeSummonUnit(myHero, SummonSpec{SummonTag: "Forbidden", BaseAttack: 100, BaseMaxHP: 1000, BaseSpeed: 100})
		if len(s.livingStack(TeamMyself)) != 2 || len(s.steps) != 0 {
			t.Fatalf("WuGou must block all in-battle summons: stack=%d steps=%d", len(s.livingStack(TeamMyself)), len(s.steps))
		}
		//从属阵亡后，下回合派生重算变为4空槽 -> +4800增伤 / +3600减伤
		s.setHP(s.unitByTag[pet.UnitTag], 0)
		s.applyDerivedStats()
		if myHero.stat(config.StatFinalDamageBonus) != 4800 || myHero.stat(config.StatFinalDamageReduction) != 3600 {
			t.Fatalf("WuGou after companion died expected 4800/3600, got %.0f/%.0f",
				myHero.stat(config.StatFinalDamageBonus), myHero.stat(config.StatFinalDamageReduction))
		}
	})
}

//TestPhase2FlipSymmetryFiveVersusFive验证5v5动态召唤/位移/溢出战报在flip.go下的严格对称镜像。
func TestPhase2FlipSymmetryFiveVersusFive(t *testing.T) {
	cfg := goldenConfig(t)
	rules := Phase2DefaultRules()
	rules.MaxRoundLimit = 8

	myHero := phase2Hero(TeamMyself, "我方万兽", phase2BaseAttrs(1200, 800, 15000, 320), 0)
	myHero.DaoBodyTag = "DaoBody.WanShou"
	enHero := phase2Hero(TeamEnemy, "敌方万兽", phase2BaseAttrs(1200, 800, 15000, 300), 0)
	enHero.DaoBodyTag = "DaoBody.WanShou"

	packet := goldenSimulate(t, cfg, &Request{
		ProtocolVersion: ProtocolVersion,
		Seed:            goldenSeed,
		Rules:           &rules,
		Teams: map[string][]UnitInput{
			string(TeamMyself): {
				myHero,
				phase2Companion(TeamMyself, "Guard.1", "我卫", phase2BaseAttrs(400, 200, 3000, 250), 1),
			},
			string(TeamEnemy): {
				enHero,
				phase2Companion(TeamEnemy, "Guard.1", "敌卫", phase2BaseAttrs(400, 200, 3000, 240), 1),
			},
		},
	})

	sawSpawn := false
	sawMove := false
	sawOverflow := false
	for _, step := range packet.Steps {
		switch step.Type {
		case StepUnitSpawned:
			sawSpawn = true
		case StepUnitMoved:
			sawMove = true
		case StepUnitOverflow:
			sawOverflow = true
		}
	}
	if !sawSpawn || !sawMove || !sawOverflow {
		t.Fatalf("expected 5v5 battle to emit spawn/move/overflow steps, got spawn=%v move=%v overflow=%v",
			sawSpawn, sawMove, sawOverflow)
	}

	raw, err := json.Marshal(packet)
	if err != nil {
		t.Fatalf("marshal: %v", err)
	}
	flippedJSON, err := FlipReplayJSONForDefender(string(raw))
	if err != nil {
		t.Fatalf("flip: %v", err)
	}
	var flipped Packet
	if err := json.Unmarshal([]byte(flippedJSON), &flipped); err != nil {
		t.Fatalf("unmarshal flipped: %v", err)
	}

	//核查每条Step（含UnitSpawned/UnitMoved/UnitOverflow与SlotMoves）的阵营和前缀全部精准互换，槽位号不变
	for i := range packet.Steps {
		orig := packet.Steps[i]
		flp := flipped.Steps[i]
		if flp.ActorTeam != flipTeam(orig.ActorTeam) || flp.ActorUnitTag != flipUnitTag(orig.ActorUnitTag) {
			t.Fatalf("step %d actor flip mismatch: orig=%s/%s flp=%s/%s",
				i, orig.ActorTeam, orig.ActorUnitTag, flp.ActorTeam, flp.ActorUnitTag)
		}
		if flp.TargetTeam != flipTeam(orig.TargetTeam) || flp.TargetUnitTag != flipUnitTag(orig.TargetUnitTag) {
			t.Fatalf("step %d target flip mismatch: orig=%s/%s flp=%s/%s",
				i, orig.TargetTeam, orig.TargetUnitTag, flp.TargetTeam, flp.TargetUnitTag)
		}
		if len(flp.SlotMoves) != len(orig.SlotMoves) {
			t.Fatalf("step %d SlotMoves count changed", i)
		}
		for k := range orig.SlotMoves {
			if flp.SlotMoves[k].Team != flipTeam(orig.SlotMoves[k].Team) ||
				flp.SlotMoves[k].UnitTag != flipUnitTag(orig.SlotMoves[k].UnitTag) ||
				flp.SlotMoves[k].FromSlot != orig.SlotMoves[k].FromSlot ||
				flp.SlotMoves[k].ToSlot != orig.SlotMoves[k].ToSlot {
				t.Fatalf("step %d SlotMove[%d] flip mismatch: orig=%+v flp=%+v", i, k, orig.SlotMoves[k], flp.SlotMoves[k])
			}
		}
		if orig.Type == StepUnitSpawned && strings.HasPrefix(orig.TargetUnitTag, unitTagMyselfPrefix) &&
			!strings.HasPrefix(flp.TargetUnitTag, unitTagEnemyPrefix) {
			t.Fatalf("dynamic summon tag not flipped: %s -> %s", orig.TargetUnitTag, flp.TargetUnitTag)
		}
	}

	//二次翻转必须与原包字节级一致
	roundTrip, err := FlipReplayJSONForDefender(flippedJSON)
	if err != nil {
		t.Fatalf("flip back: %v", err)
	}
	if roundTrip != string(raw) {
		t.Fatalf("double flip of 5v5 Phase 2 packet must reproduce original JSON")
	}
}

//TestPhase2CompactSnapshotsFiveVersusFive验证5v5动态堆栈战报的CompactSnapshots压缩率与终态一致性。
func TestPhase2CompactSnapshotsFiveVersusFive(t *testing.T) {
	cfg := goldenConfig(t)
	rules := Phase2DefaultRules()
	rules.MaxRoundLimit = 10

	buildReq := func(compact bool) *Request {
		myHero := phase2Hero(TeamMyself, "我方万兽", phase2BaseAttrs(900, 600, 20000, 320), 0)
		myHero.DaoBodyTag = "DaoBody.WanShou"
		enHero := phase2Hero(TeamEnemy, "敌方万兽", phase2BaseAttrs(900, 600, 20000, 300), 0)
		enHero.DaoBodyTag = "DaoBody.WanShou"
		return &Request{
			ProtocolVersion:  ProtocolVersion,
			Seed:             goldenSeed,
			Rules:            &rules,
			CompactSnapshots: compact,
			Teams: map[string][]UnitInput{
				string(TeamMyself): {
					myHero,
					phase2Companion(TeamMyself, "A1", "卫1", phase2BaseAttrs(300, 100, 4000, 250), 1),
					phase2Companion(TeamMyself, "A2", "卫2", phase2BaseAttrs(300, 100, 4000, 220), 2),
				},
				string(TeamEnemy): {
					enHero,
					phase2Companion(TeamEnemy, "E1", "敌1", phase2BaseAttrs(300, 100, 4000, 240), 1),
					phase2Companion(TeamEnemy, "E2", "敌2", phase2BaseAttrs(300, 100, 4000, 210), 2),
				},
			},
		}
	}

	full := goldenSimulate(t, cfg, buildReq(false))
	compact := goldenSimulate(t, cfg, buildReq(true))

	fullJSON, err := json.Marshal(full)
	if err != nil {
		t.Fatalf("marshal full: %v", err)
	}
	compactJSON, err := json.Marshal(compact)
	if err != nil {
		t.Fatalf("marshal compact: %v", err)
	}
	reduction := 1 - float64(len(compactJSON))/float64(len(fullJSON))
	if reduction < 0.15 {
		t.Fatalf("5v5 compact reduction too small: full=%d compact=%d reduction=%.2f",
			len(fullJSON), len(compactJSON), reduction)
	}
	if len(compact.Steps) != len(full.Steps) || compact.Result != full.Result {
		t.Fatalf("compaction must preserve step count and result")
	}

	fullLast := lastSnapshots(full.Steps)
	compactLast := lastSnapshots(compact.Steps)
	for tag, want := range fullLast {
		got, ok := compactLast[tag]
		if !ok || got != want {
			t.Fatalf("5v5 compact terminal snapshot mismatch for %s:\ngot : %s\nwant: %s", tag, got, want)
		}
	}
	if math.Abs(float64(len(fullLast)-len(compactLast))) > 0 {
		t.Fatalf("unit snapshot key count mismatch: full=%d compact=%d", len(fullLast), len(compactLast))
	}
	t.Logf("5v5 compact snapshots: full=%d compact=%d reduction=%.1f%% units=%d steps=%d",
		len(fullJSON), len(compactJSON), reduction*100, len(fullLast), len(full.Steps))
}
