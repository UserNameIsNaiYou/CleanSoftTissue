package battle

import (
	"encoding/json"
	"math"
	"os"
	"path/filepath"
	"runtime"
	"testing"

	"cleansofttissue/server/internal/config"
)

// 黄金基准套件：钉住"当前现网行为"，供 T-010 起修改属性口径、派生层与多单位接缝时做回归对照。
// 约定：只断言 Steps 与 Result，绝不比较整包 JSON —— BattleID 含时间戳与随机串，逐次不同。
const (
	goldenSeed     int64 = 20261208
	goldenNormal         = "Battle.Trick.Normal.Default"
	goldenCounter        = "Battle.Trick.Counter.Default"
	goldenDeath          = "Battle.Trick.Death.Default"
	goldenPetSkill       = "Battle.Trick.Pet.Default"
)

// goldenCsvDir解析共享CSV真源目录，可用CST_CSV_DIR覆盖。
func goldenCsvDir(t *testing.T) string {
	t.Helper()
	if override := os.Getenv("CST_CSV_DIR"); override != "" {
		if _, err := os.Stat(filepath.Join(override, "DT_Character_Import.csv")); err != nil {
			t.Fatalf("CST_CSV_DIR %s has no DT_Character_Import.csv: %v", override, err)
		}
		return override
	}
	_, file, _, ok := runtime.Caller(0)
	if !ok {
		t.Fatalf("cannot resolve test file location")
	}
	dir := filepath.Join(filepath.Dir(file), "..", "..", "..", "Game", "Config", "Csv")
	if _, err := os.Stat(filepath.Join(dir, "DT_Character_Import.csv")); err != nil {
		t.Fatalf("shared CSV not found at %s: %v", dir, err)
	}
	return dir
}

// goldenConfig加载真实共享配置，测试只依赖技能标签族，不依赖具体配置数值。
func goldenConfig(t *testing.T) *config.Config {
	t.Helper()
	cfg, err := config.Load(goldenCsvDir(t))
	if err != nil {
		t.Fatalf("load shared CSV: %v", err)
	}
	return cfg
}

// goldenAttributes返回基准主角面板，与DT_Character主角行同量级。
func goldenAttributes() *AttributeInput {
	return &AttributeInput{
		Attack: 2400, Defense: 860, MaxHP: 12000, Speed: 320, MaxEnergy: 10000,
		Crit: 1600, Combo: 1400, Dodge: 600, Counter: 800, Stun: 600, LifeSteal: 800,
		CritDamageBonus: 2000,
	}
}

// goldenHeroUnit构造一个只带标签族技能的参战单位（不依赖CSV技能行）。
func goldenHeroUnit(tag string, name string, attributes *AttributeInput, extraSkills ...string) UnitInput {
	skills := []string{goldenNormal, goldenDeath}
	skills = append(skills, extraSkills...)
	return UnitInput{
		UnitTag:     tag,
		DisplayName: name,
		SpineTag:    "Unit.Spine.Character.Friendly",
		VisualScale: 1,
		Attributes:  attributes,
		SkillTags:   skills,
	}
}

// goldenPetUnit构造一个伴生灵宠单位。
func goldenPetUnit(tag string, name string) UnitInput {
	return UnitInput{
		UnitTag:     tag,
		DisplayName: name,
		SpineTag:    "Unit.Spine.Pet.P1110010",
		VisualScale: 1,
		Attributes:  &AttributeInput{MaxHP: 1, MaxEnergy: 10000},
		SkillTags:   []string{goldenPetSkill},
	}
}

// goldenRequest组装双方请求。
func goldenRequest(myself []UnitInput, enemy []UnitInput, roundCap int) *Request {
	return &Request{
		ProtocolVersion: ProtocolVersion,
		Seed:            goldenSeed,
		RoundCap:        roundCap,
		Teams: map[string][]UnitInput{
			string(TeamMyself): myself,
			string(TeamEnemy):  enemy,
		},
	}
}

// goldenSimulate执行一次权威演算。
func goldenSimulate(t *testing.T, cfg *config.Config, request *Request) *Packet {
	t.Helper()
	packet, err := Simulate(cfg, request)
	if err != nil {
		t.Fatalf("simulate failed: %v", err)
	}
	return packet
}

// goldenStepJSON把步骤序列化为可比较文本。
func goldenStepJSON(t *testing.T, step Step) string {
	t.Helper()
	raw, err := json.Marshal(step)
	if err != nil {
		t.Fatalf("marshal step %d: %v", step.Seq, err)
	}
	return string(raw)
}

// goldenAssertSameSteps逐条比对两个步骤序列。
func goldenAssertSameSteps(t *testing.T, left []Step, right []Step) {
	t.Helper()
	if len(left) != len(right) {
		t.Fatalf("step count differs: %d vs %d", len(left), len(right))
	}
	for index := range left {
		leftJSON := goldenStepJSON(t, left[index])
		rightJSON := goldenStepJSON(t, right[index])
		if leftJSON != rightJSON {
			t.Fatalf("step %d differs\nleft : %s\nright: %s", index, leftJSON, rightJSON)
		}
	}
}

// goldenActionSteps返回全部行动步骤。
func goldenActionSteps(packet *Packet) []Step {
	steps := make([]Step, 0, len(packet.Steps))
	for _, step := range packet.Steps {
		if step.Type == StepAction {
			steps = append(steps, step)
		}
	}
	return steps
}

// TestGoldenDeterminismTwoVersusTwo验证同seed两次运行的步骤与结算完全一致。
func TestGoldenDeterminismTwoVersusTwo(t *testing.T) {
	cfg := goldenConfig(t)
	build := func() *Request {
		return goldenRequest(
			[]UnitInput{
				goldenHeroUnit(TagUnitMyselfChar, "无名剑修", goldenAttributes()),
				goldenPetUnit(TagUnitMyselfPet, "灵宠"),
			},
			[]UnitInput{
				goldenHeroUnit(TagUnitEnemyChar, "黑翅狂鸟", goldenAttributes()),
				goldenPetUnit(TagUnitEnemyPet, "敌宠"),
			},
			MaxRoundLimit,
		)
	}

	first := goldenSimulate(t, cfg, build())
	second := goldenSimulate(t, cfg, build())

	if len(first.Steps) == 0 {
		t.Fatalf("no steps produced")
	}
	goldenAssertSameSteps(t, first.Steps, second.Steps)
	if first.Result != second.Result {
		t.Fatalf("result differs: %+v vs %+v", first.Result, second.Result)
	}
	if first.BattleID == "" || first.BattleID == second.BattleID {
		t.Fatalf("battle id must be non empty and unique per run, got %q and %q", first.BattleID, second.BattleID)
	}
	if first.Seed != goldenSeed || second.Seed != goldenSeed {
		t.Fatalf("seed not echoed back: %d and %d", first.Seed, second.Seed)
	}
	t.Logf("deterministic packet: steps=%d outcomes=%d end=%s/%d winner=%s",
		len(first.Steps), countOutcomes(first), first.Result.EndReason, first.Result.EndRound, first.Result.Winner)
}

// TestGoldenHeroDeathEndsBattle验证单位阵亡即终局，且胜负归属落在我方。
func TestGoldenHeroDeathEndsBattle(t *testing.T) {
	cfg := goldenConfig(t)

	attacker := goldenAttributes()
	attacker.Attack = 99999
	attacker.Crit = 0
	attacker.Combo = 0
	attacker.Counter = 0
	attacker.Stun = 0
	defender := &AttributeInput{Attack: 1, Defense: 0, MaxHP: 1000, Speed: 1, MaxEnergy: 10000}

	packet := goldenSimulate(t, cfg, goldenRequest(
		[]UnitInput{goldenHeroUnit(TagUnitMyselfChar, "无名剑修", attacker)},
		[]UnitInput{goldenHeroUnit(TagUnitEnemyChar, "一击必倒", defender)},
		MaxRoundLimit,
	))

	if packet.Result.EndReason != EndSuccess {
		t.Fatalf("expected EndSuccess, got %s", packet.Result.EndReason)
	}
	if packet.Result.Winner != TeamMyself {
		t.Fatalf("expected winner %s, got %s", TeamMyself, packet.Result.Winner)
	}
	if packet.Result.MyselfVictoriesDelta != 1 || packet.Result.MyselfLivesDelta != 0 {
		t.Fatalf("unexpected match deltas: victories=%d lives=%d",
			packet.Result.MyselfVictoriesDelta, packet.Result.MyselfLivesDelta)
	}

	last := packet.Steps[len(packet.Steps)-1]
	if last.Type != StepUnitDied {
		t.Fatalf("expected last step %s, got %s", StepUnitDied, last.Type)
	}
	if last.ActorUnitTag != TagUnitEnemyChar {
		t.Fatalf("expected %s to die, got %s", TagUnitEnemyChar, last.ActorUnitTag)
	}
	if packet.Result.EndRound != last.Round {
		t.Fatalf("end round %d differs from death step round %d", packet.Result.EndRound, last.Round)
	}
	t.Logf("death packet: end_round=%d winner=%s steps=%d", packet.Result.EndRound, packet.Result.Winner, len(packet.Steps))
}

// TestGoldenPercentBuffScalesByBaseStat钉住T-010修复后的双口径：
// 攻/防/血/速继续按基础值百分比走pct层；概率与比例型属性一律按绝对万分比叠加，
// 原始值保留受控负值与超10000溢出值，仅在掷骰前钳制。
func TestGoldenPercentBuffScalesByBaseStat(t *testing.T) {
	newUnit := func(overrides map[config.StatKind]float64) *unit {
		base := [config.StatArraySize]float64{}
		for kind, value := range overrides {
			base[kind] = value
		}
		return &unit{base: base, maxEnergy: 10000, hp: base[config.StatMaxHP]}
	}
	percentSpec := func(statTag string) config.AtomicEffect {
		return config.AtomicEffect{
			EffectType:    "ApplyStatBuff",
			BuffID:        9101,
			StatTag:       statTag,
			ModifierOp:    "AddPercentBps",
			Magnitude:     1000,
			Duration:      PermanentBuffDuration,
			TickTiming:    "RoundStart",
			MaxStacks:     3,
			RefreshPolicy: "StackAndRefresh",
		}
	}
	flatSpec := func(statTag string, magnitude float64) config.AtomicEffect {
		spec := percentSpec(statTag)
		spec.BuffID = 9102
		spec.ModifierOp = "AddFlat"
		spec.Magnitude = magnitude
		return spec
	}
	stack := func(target *unit, spec config.AtomicEffect, times int) {
		simulator := &sim{}
		for index := 0; index < times; index++ {
			if _, ok := simulator.applyTurnEffect(nil, target, spec, 0); !ok {
				t.Fatalf("apply buff %s failed at stack %d", spec.StatTag, index+1)
			}
		}
	}

	// 倍率型属性：攻/防/血/速保持“基础值百分比”分层，2400攻的10%×3层 = 3120。
	attackUnit := newUnit(map[config.StatKind]float64{config.StatAttack: 2400})
	stack(attackUnit, percentSpec("Battle.Stat.Attack"), 3)
	assertStatClose(t, "attack percent buff", attackUnit.stat(config.StatAttack), 3120)

	// 分层语义：先Flat后Percent，2400+600=3000 再乘1.1 = 3300。
	layeredUnit := newUnit(map[config.StatKind]float64{config.StatAttack: 2400})
	stack(layeredUnit, flatSpec("Battle.Stat.Attack", 600), 1)
	stack(layeredUnit, percentSpec("Battle.Stat.Attack"), 1)
	assertStatClose(t, "layered attack", layeredUnit.stat(config.StatAttack), 3300)

	// 概率型属性改为绝对万分比：1600暴击 + 1000×3 = 4600（不是按基础值稀释的2080）。
	critUnit := newUnit(map[config.StatKind]float64{config.StatCrit: 1600})
	stack(critUnit, percentSpec("Battle.Stat.Crit"), 3)
	assertStatClose(t, "crit percent buff must add absolute bps", critUnit.stat(config.StatCrit), 4600)

	// 六抗基础值为0时按绝对万分比同样生效：0 + 1000×3 = 3000，彻底修复“恒为0”。
	antiUnit := newUnit(map[config.StatKind]float64{config.StatAntiCrit: 0})
	stack(antiUnit, percentSpec("Battle.Stat.AntiCrit"), 3)
	assertStatClose(t, "anti crit percent buff must be non zero now", antiUnit.stat(config.StatAntiCrit), 3000)

	// AddFlat与AddPercentBps在概率型属性上等价：300/层 × 3层 = 900。
	flatAntiUnit := newUnit(map[config.StatKind]float64{config.StatAntiCrit: 0})
	stack(flatAntiUnit, flatSpec("Battle.Stat.AntiCrit", 300), 3)
	assertStatClose(t, "anti crit flat buff", flatAntiUnit.stat(config.StatAntiCrit), 900)

	// 受控负值可被派生公式读取，概率判定前才钳制：1600 - 1000×3 = -1400。
	negativeUnit := newUnit(map[config.StatKind]float64{config.StatCrit: 1600})
	negativeSpec := percentSpec("Battle.Stat.Crit")
	negativeSpec.Magnitude = -1000
	stack(negativeUnit, negativeSpec, 3)
	assertStatClose(t, "negative raw stat must stay readable", negativeUnit.stat(config.StatCrit), -1400)
	assertStatClose(t, "negative crit must clamp to 0 at roll time", clampRateBps(negativeUnit.stat(config.StatCrit)), 0)

	// 溢出值同样保留供派生读取：9900 + 1000×3 = 12900，掷骰前钳制到10000。
	overUnit := newUnit(map[config.StatKind]float64{config.StatCrit: 9900})
	stack(overUnit, percentSpec("Battle.Stat.Crit"), 3)
	assertStatClose(t, "stat() must stay unclamped", overUnit.stat(config.StatCrit), 12900)
	assertStatClose(t, "overflow crit must clamp to 10000 at roll time", clampRateBps(overUnit.stat(config.StatCrit)), BasisPointScale)
	t.Logf("percent buff pinned: attack=3120 layered=3300 crit=4600 anti=3000 flat_anti=900 negative=-1400 overflow=12900")
}

// TestGoldenSpeedOrdering验证速度路程队列的出手顺序与回合推进口径。
func TestGoldenSpeedOrdering(t *testing.T) {
	cfg := goldenConfig(t)

	fast := goldenAttributes()
	fast.Speed = 400
	fast.Attack = 100
	fast.MaxHP = 10000000
	fast.Crit = 0
	fast.Combo = 0
	fast.Dodge = 0
	fast.Counter = 0
	fast.Stun = 0
	fast.LifeSteal = 0
	fast.CritDamageBonus = 0

	slow := goldenAttributes()
	slow.Speed = 100
	slow.Attack = 100
	slow.MaxHP = 10000000
	slow.Crit = 0
	slow.Combo = 0
	slow.Dodge = 0
	slow.Counter = 0
	slow.Stun = 0
	slow.LifeSteal = 0
	slow.CritDamageBonus = 0

	packet := goldenSimulate(t, cfg, goldenRequest(
		[]UnitInput{goldenHeroUnit(TagUnitMyselfChar, "疾行", fast)},
		[]UnitInput{goldenHeroUnit(TagUnitEnemyChar, "缓行", slow)},
		6,
	))

	actions := goldenActionSteps(packet)
	if len(actions) < 2 {
		t.Fatalf("expected at least 2 action steps, got %d", len(actions))
	}
	for index, step := range actions {
		t.Logf("action[%d] seq=%d round=%d actor=%s target=%s",
			index, step.Seq, step.Round, step.ActorUnitTag, step.TargetUnitTag)
	}
	t.Logf("end: %s/%d", packet.Result.EndReason, packet.Result.EndRound)

	if actions[0].ActorUnitTag != TagUnitMyselfChar {
		t.Fatalf("faster unit must act first, got %s", actions[0].ActorUnitTag)
	}

	// 现网口径：每次行动推进的距离恒为 10000（RoundDistance/speed×speed），
	// 因此"回合数"约等于"行动次数"，而不是"双方各出手一次算一回合"。
	// 速度 400 与 100 相差 4 倍，慢速单位要等 3 次快速行动后才首次出手。
	if actions[3].ActorUnitTag != TagUnitEnemyChar || actions[3].Round != 4 {
		t.Fatalf("slow unit must first act on round 4, got round=%d actor=%s",
			actions[3].Round, actions[3].ActorUnitTag)
	}

	if packet.Result.EndReason != EndTimeout {
		t.Fatalf("expected timeout with round cap 6, got %s", packet.Result.EndReason)
	}
	if packet.Result.EndRound != packet.Result.MaxRound+1 {
		t.Fatalf("timeout must report cap+1 rounds, got end=%d cap=%d",
			packet.Result.EndRound, packet.Result.MaxRound)
	}
	if actions[len(actions)-1].Round > packet.Result.MaxRound {
		t.Fatalf("no action may run past the round cap, got round %d", actions[len(actions)-1].Round)
	}
}

// TestGoldenComboStunAndCounter验证连击、眩晕跳过与反击的基础结算。
func TestGoldenComboStunAndCounter(t *testing.T) {
	cfg := goldenConfig(t)

	comboAttacker := goldenAttributes()
	comboAttacker.Attack = 50
	comboAttacker.Crit = 0
	comboAttacker.Combo = 10000
	comboAttacker.Stun = 10000
	comboAttacker.Dodge = 0
	defender := goldenAttributes()
	defender.MaxHP = 10000000
	defender.Speed = 300
	defender.Crit = 0
	defender.Combo = 0
	defender.Dodge = 0
	defender.Counter = 0
	defender.Stun = 0

	comboPacket := goldenSimulate(t, cfg, goldenRequest(
		[]UnitInput{goldenHeroUnit(TagUnitMyselfChar, "连击者", comboAttacker)},
		[]UnitInput{goldenHeroUnit(TagUnitEnemyChar, "木桩", defender)},
		MaxRoundLimit,
	))
	actions := goldenActionSteps(comboPacket)
	if len(actions) < 2 {
		t.Fatalf("expected combo to produce at least 2 action steps, got %d", len(actions))
	}
	if actions[0].IsComboHit || actions[0].ActorUnitTag != TagUnitMyselfChar {
		t.Fatalf("first action must be a normal hit by the attacker, got %+v", actions[0])
	}
	if !actions[1].IsComboHit || actions[1].ActorUnitTag != TagUnitMyselfChar {
		t.Fatalf("second action must be a combo hit by the attacker, got combo=%v actor=%s",
			actions[1].IsComboHit, actions[1].ActorUnitTag)
	}
	stunSkipped := 0
	for _, step := range comboPacket.Steps {
		if step.Type == StepStunSkipped {
			stunSkipped++
		}
	}
	if stunSkipped == 0 {
		t.Fatalf("expected at least one %s step with stun 10000", StepStunSkipped)
	}

	// 反击：受击方持有反击技能且反击概率拉满时，应立即插队一次IsCounter行动。
	counterAttacker := goldenAttributes()
	counterAttacker.Attack = 50
	counterAttacker.Crit = 0
	counterAttacker.Combo = 0
	counterAttacker.Stun = 0
	counterTarget := goldenAttributes()
	counterTarget.MaxHP = 10000000
	counterTarget.Speed = 1
	counterTarget.Crit = 0
	counterTarget.Combo = 0
	counterTarget.Dodge = 0
	counterTarget.Counter = 10000

	counterPacket := goldenSimulate(t, cfg, goldenRequest(
		[]UnitInput{goldenHeroUnit(TagUnitMyselfChar, "攻击者", counterAttacker)},
		[]UnitInput{goldenHeroUnit(TagUnitEnemyChar, "反击者", counterTarget, goldenCounter)},
		MaxRoundLimit,
	))
	foundCounter := false
	for _, step := range goldenActionSteps(counterPacket) {
		if step.IsCounter {
			foundCounter = true
			if step.ActorUnitTag != TagUnitEnemyChar {
				t.Fatalf("counter must be performed by the defender, got %s", step.ActorUnitTag)
			}
			if len(step.Outcomes) == 0 || step.Outcomes[0].TargetUnitTag != TagUnitMyselfChar {
				t.Fatalf("counter must target the original attacker, got %+v", step.Outcomes)
			}
			break
		}
	}
	if !foundCounter {
		t.Fatalf("expected a counter action with counter 10000")
	}
	t.Logf("combo/stun/counter pinned: second_action_combo=%v stun_skipped=%d counter=true",
		actions[1].IsComboHit, stunSkipped)
}

// TestGoldenFlipSymmetry验证双人镜像的对称性：翻两次回到原包。
func TestGoldenFlipSymmetry(t *testing.T) {
	cfg := goldenConfig(t)
	packet := goldenSimulate(t, cfg, goldenRequest(
		[]UnitInput{
			goldenHeroUnit(TagUnitMyselfChar, "无名剑修", goldenAttributes()),
			goldenPetUnit(TagUnitMyselfPet, "灵宠"),
		},
		[]UnitInput{
			goldenHeroUnit(TagUnitEnemyChar, "黑翅狂鸟", goldenAttributes()),
			goldenPetUnit(TagUnitEnemyPet, "敌宠"),
		},
		MaxRoundLimit,
	))

	original, err := json.Marshal(packet)
	if err != nil {
		t.Fatalf("marshal packet: %v", err)
	}
	flippedJSON, err := FlipReplayJSONForDefender(string(original))
	if err != nil {
		t.Fatalf("flip replay: %v", err)
	}
	var flipped Packet
	if err := json.Unmarshal([]byte(flippedJSON), &flipped); err != nil {
		t.Fatalf("unmarshal flipped packet: %v", err)
	}

	if flipped.InitialSides.Myself.DisplayName != packet.InitialSides.Enemy.DisplayName {
		t.Fatalf("initial display name not swapped: %q vs %q",
			flipped.InitialSides.Myself.DisplayName, packet.InitialSides.Enemy.DisplayName)
	}
	if flipped.Result.Winner != flipTeam(packet.Result.Winner) {
		t.Fatalf("winner not flipped: %s vs %s", flipped.Result.Winner, flipTeam(packet.Result.Winner))
	}
	if len(flipped.Steps) != len(packet.Steps) {
		t.Fatalf("flip changed step count: %d vs %d", len(flipped.Steps), len(packet.Steps))
	}
	for index := range packet.Steps {
		if flipped.Steps[index].ActorTeam != flipTeam(packet.Steps[index].ActorTeam) {
			t.Fatalf("step %d actor team not flipped: %s vs %s",
				index, flipped.Steps[index].ActorTeam, flipTeam(packet.Steps[index].ActorTeam))
		}
		if flipped.Steps[index].ActorUnitTag != flipUnitTag(packet.Steps[index].ActorUnitTag) {
			t.Fatalf("step %d actor tag not flipped: %s vs %s",
				index, flipped.Steps[index].ActorUnitTag, flipUnitTag(packet.Steps[index].ActorUnitTag))
		}
	}

	roundTripJSON, err := FlipReplayJSONForDefender(flippedJSON)
	if err != nil {
		t.Fatalf("flip replay back: %v", err)
	}
	if roundTripJSON != string(original) {
		t.Fatalf("double flip must reproduce the original packet")
	}
	t.Logf("flip symmetry verified: steps=%d", len(packet.Steps))
}

// TestGoldenTimeoutEndsWithEnemyWin钉住回合耗尽判负的现网口径。
func TestGoldenTimeoutEndsWithEnemyWin(t *testing.T) {
	cfg := goldenConfig(t)

	myAttributes := goldenAttributes()
	myAttributes.Attack = 1
	myAttributes.MaxHP = 10000000
	myAttributes.Crit = 0
	myAttributes.Combo = 0
	enemyAttributes := goldenAttributes()
	enemyAttributes.Attack = 1
	enemyAttributes.MaxHP = 10000000
	enemyAttributes.Crit = 0
	enemyAttributes.Combo = 0

	packet := goldenSimulate(t, cfg, goldenRequest(
		[]UnitInput{goldenHeroUnit(TagUnitMyselfChar, "不死身", myAttributes)},
		[]UnitInput{goldenHeroUnit(TagUnitEnemyChar, "铁壁", enemyAttributes)},
		3,
	))

	if packet.Result.EndReason != EndTimeout {
		t.Fatalf("expected %s, got %s", EndTimeout, packet.Result.EndReason)
	}
	if packet.Result.Winner != TeamEnemy {
		t.Fatalf("timeout currently ends with %s winning, got %s", TeamEnemy, packet.Result.Winner)
	}
	if packet.Result.MyselfLivesDelta != -1 || packet.Result.MyselfVictoriesDelta != 0 {
		t.Fatalf("timeout must cost one life, got victories=%d lives=%d",
			packet.Result.MyselfVictoriesDelta, packet.Result.MyselfLivesDelta)
	}
	if packet.Result.EndRound <= packet.Result.MaxRound {
		t.Fatalf("timeout must be reported past the round cap, end=%d cap=%d",
			packet.Result.EndRound, packet.Result.MaxRound)
	}
	t.Logf("timeout pinned: end_round=%d cap=%d winner=%s", packet.Result.EndRound, packet.Result.MaxRound, packet.Result.Winner)
}

// assertStatClose按1e-6容差比较属性值，避免浮点乘除产生尾差。
func assertStatClose(t *testing.T, label string, got float64, want float64) {
	t.Helper()
	if math.Abs(got-want) > 1e-6 {
		t.Fatalf("%s: got %.6f, want %.6f", label, got, want)
	}
}

// countOutcomes统计整包结算条数，供日志输出。
func countOutcomes(packet *Packet) int {
	total := 0
	for _, step := range packet.Steps {
		total += len(step.Outcomes)
	}
	return total
}
