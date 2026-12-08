package battle

import (
	"encoding/json"
	"strconv"
	"testing"

	"cleansofttissue/server/internal/config"
)

// boolPointer返回布尔指针，供单位输入的三个可选身份覆盖使用。
func boolPointer(value bool) *bool {
	return &value
}

// TestStunChanceHardCap验证击晕生效概率被75%硬上限钳制。
func TestStunChanceHardCap(t *testing.T) {
	if got := clampStunBps(20000); got != float64(MaxStunChanceBps) {
		t.Fatalf("stun clamp: got %.0f, want %d", got, MaxStunChanceBps)
	}
	if got := clampStunBps(-500); got != 0 {
		t.Fatalf("negative stun must clamp to 0, got %.0f", got)
	}

	// 同 seed 掷骰2000次：上限7500时命中率应显著低于100%，落在75%附近。
	probeSim := &sim{rng: newRng(goldenSeed)}
	success := 0
	for index := 0; index < 2000; index++ {
		if probeSim.rng.rollBps(roundToInt(clampStunBps(20000))) {
			success++
		}
	}
	ratio := float64(success) / 2000
	if ratio < 0.68 || ratio > 0.82 {
		t.Fatalf("stun roll ratio must sit near 0.75, got %.3f", ratio)
	}

	cfg := goldenConfig(t)
	attacker := goldenAttributes()
	attacker.Speed = 400
	attacker.Attack = 20
	attacker.Crit = 0
	attacker.Combo = 0
	attacker.Stun = 20000
	attacker.Dodge = 0
	defender := goldenAttributes()
	defender.Speed = 300
	defender.MaxHP = 10000000
	defender.Crit = 0
	defender.Combo = 0
	defender.Counter = 0
	defender.Dodge = 0

	packet := goldenSimulate(t, cfg, goldenRequest(
		[]UnitInput{goldenHeroUnit(TagUnitMyselfChar, "雷法", attacker)},
		[]UnitInput{goldenHeroUnit(TagUnitEnemyChar, "木桩", defender)},
		MaxRoundLimit,
	))
	hits := 0
	stunSkipped := 0
	for _, step := range packet.Steps {
		if step.Type == StepAction && step.ActorUnitTag == TagUnitMyselfChar {
			hits++
		}
		if step.Type == StepStunSkipped {
			stunSkipped++
		}
	}
	if hits < 10 {
		t.Fatalf("expected enough hits to observe stun cap, got %d", hits)
	}
	if stunSkipped >= hits {
		t.Fatalf("stun must not be guaranteed with cap 7500: skipped=%d hits=%d", stunSkipped, hits)
	}
	t.Logf("stun cap pinned: hits=%d stun_skipped=%d", hits, stunSkipped)
}

// TestCompanionDeathIsNonFatal验证从属阵亡只退场不结算终局（接缝 #1）。
func TestCompanionDeathIsNonFatal(t *testing.T) {
	cfg := goldenConfig(t)

	hero := goldenAttributes()
	hero.Speed = 1
	hero.MaxHP = 10000000
	guard := &AttributeInput{Attack: 10, Defense: 0, MaxHP: 500, Speed: 1, MaxEnergy: 10000}
	enemy := goldenAttributes()
	enemy.Speed = 400
	enemy.Attack = 5000
	enemy.Crit = 0
	enemy.Combo = 0

	guardInput := UnitInput{
		UnitTag:       "Battle.Unit.Myself.Guard.1",
		DisplayName:   "灵傀",
		SpineTag:      "Unit.Spine.Monster.M1000090",
		VisualScale:   0.65,
		Attributes:    guard,
		SkillTags:     []string{goldenNormal, goldenDeath},
		IsHero:        boolPointer(false),
		CanBeTargeted: boolPointer(true),
		SlotIndex:     1,
	}
	heroInput := goldenHeroUnit(TagUnitMyselfChar, "无名剑修", hero)
	heroInput.SlotIndex = 2

	packet := goldenSimulate(t, cfg, goldenRequest(
		[]UnitInput{heroInput, guardInput},
		[]UnitInput{goldenHeroUnit(TagUnitEnemyChar, "斩首者", enemy)},
		3,
	))

	if packet.Result.Draw || packet.Result.EndReason == EndSuccess {
		t.Fatalf("companion death must not decide the battle, got reason=%s draw=%v",
			packet.Result.EndReason, packet.Result.Draw)
	}
	nonFatalDeaths := 0
	fatalDeaths := 0
	var guardDeathRound int
	for _, step := range packet.Steps {
		if step.Type != StepUnitDied {
			continue
		}
		if step.NonFatal {
			nonFatalDeaths++
			if step.ActorUnitTag == "Battle.Unit.Myself.Guard.1" {
				guardDeathRound = step.Round
			}
		} else {
			fatalDeaths++
		}
	}
	if nonFatalDeaths != 1 {
		t.Fatalf("expected exactly one non fatal death, got %d", nonFatalDeaths)
	}
	if fatalDeaths != 0 {
		t.Fatalf("hero must survive, got %d fatal death steps", fatalDeaths)
	}
	if guardDeathRound != 1 {
		t.Fatalf("guard must die on round 1, got %d", guardDeathRound)
	}
	if packet.Result.EndReason != EndTimeout {
		t.Fatalf("battle must continue to timeout after companion death, got %s", packet.Result.EndReason)
	}
	t.Logf("companion death pinned: round=%d end=%s/%d", guardDeathRound, packet.Result.EndReason, packet.Result.EndRound)
}

// TestDrawOnSimultaneousHeroDeath验证双方主角同一步归零判平局（接缝 #1）。
func TestDrawOnSimultaneousHeroDeath(t *testing.T) {
	cfg := goldenConfig(t)
	simulator, err := newSim(cfg, goldenRequest(
		[]UnitInput{goldenHeroUnit(TagUnitMyselfChar, "甲", goldenAttributes())},
		[]UnitInput{goldenHeroUnit(TagUnitEnemyChar, "乙", goldenAttributes())},
		MaxRoundLimit,
	))
	if err != nil {
		t.Fatalf("newSim: %v", err)
	}

	myselfHero := simulator.unitByTag[TagUnitMyselfChar]
	enemyHero := simulator.unitByTag[TagUnitEnemyChar]
	simulator.setHP(myselfHero, 0)
	simulator.setHP(enemyHero, 0)
	simulator.checkBattleEnd(myselfHero)

	result := simulator.result
	if result.EndReason != EndDraw || !result.Draw {
		t.Fatalf("expected draw, got reason=%s draw=%v winner=%s", result.EndReason, result.Draw, result.Winner)
	}
	if result.Winner != TeamInvalid {
		t.Fatalf("draw must not declare a winner, got %s", result.Winner)
	}
	if result.MyselfLivesDelta != 0 || result.MyselfVictoriesDelta != 0 {
		t.Fatalf("draw must not change lives or victories, got lives=%d victories=%d",
			result.MyselfLivesDelta, result.MyselfVictoriesDelta)
	}
}

// TestFlipDynamicUnitTags验证镜像对任意动态单位标签与前缀翻转（接缝 #4/#5）。
func TestFlipDynamicUnitTags(t *testing.T) {
	cases := map[string]string{
		"Battle.Unit.Myself.Summon.7": "Battle.Unit.Enemy.Summon.7",
		"Battle.Unit.Enemy.Summon.12": "Battle.Unit.Myself.Summon.12",
		TagUnitMyselfChar:             TagUnitEnemyChar,
		TagUnitEnemyPet:               TagUnitMyselfPet,
		"Battle.Unit.Other.Something": "Battle.Unit.Other.Something",
		"Unrelated.Tag":               "Unrelated.Tag",
	}
	for input, want := range cases {
		if got := flipUnitTag(input); got != want {
			t.Fatalf("flipUnitTag(%q) = %q, want %q", input, got, want)
		}
	}

	companion := &UnitSnapshot{UnitTag: "Battle.Unit.Myself.Summon.3", Team: TeamMyself, SlotIndex: 2, IsHero: false}
	packet := &Packet{
		BattleID:        "btl_flip_test",
		ProtocolVersion: ProtocolVersion,
		Seed:            1,
		RoundCap:        10,
		InitialSides: Sides{
			Myself: SideInfo{
				DisplayName: "我",
				Character:   &UnitSnapshot{UnitTag: TagUnitMyselfChar, Team: TeamMyself, SlotIndex: 0, IsHero: true},
				Companions:  []*UnitSnapshot{companion},
				Hero:        &UnitSnapshot{UnitTag: TagUnitMyselfChar, Team: TeamMyself, SlotIndex: 0, IsHero: true},
			},
			Enemy: SideInfo{
				DisplayName: "敌",
				Character:   &UnitSnapshot{UnitTag: TagUnitEnemyChar, Team: TeamEnemy, SlotIndex: 0, IsHero: true},
			},
		},
		Steps: []Step{{
			Seq:          1,
			Type:         StepAction,
			Round:        1,
			ActorTeam:    TeamMyself,
			ActorUnitTag: "Battle.Unit.Myself.Summon.3",
			Outcomes: []Outcome{{
				TargetTeam:    TeamEnemy,
				TargetUnitTag: TagUnitEnemyChar,
				ActorSnapshot: &UnitSnapshot{UnitTag: "Battle.Unit.Myself.Summon.3", Team: TeamMyself, SlotIndex: 2},
			}},
		}},
		Result: Result{EndReason: EndTimeout, Winner: TeamEnemy, MyselfLivesDelta: -1, EndRound: 10, MaxRound: 10},
	}

	original, err := json.Marshal(packet)
	if err != nil {
		t.Fatalf("marshal: %v", err)
	}
	flippedJSON, err := FlipReplayJSONForDefender(string(original))
	if err != nil {
		t.Fatalf("flip: %v", err)
	}
	var flipped Packet
	if err := json.Unmarshal([]byte(flippedJSON), &flipped); err != nil {
		t.Fatalf("unmarshal: %v", err)
	}
	if flipped.InitialSides.Enemy.Companions[0].UnitTag != "Battle.Unit.Enemy.Summon.3" {
		t.Fatalf("companion tag not flipped: %s", flipped.InitialSides.Enemy.Companions[0].UnitTag)
	}
	if flipped.InitialSides.Enemy.Companions[0].SlotIndex != 2 {
		t.Fatalf("slot index must not be flipped, got %d", flipped.InitialSides.Enemy.Companions[0].SlotIndex)
	}
	if flipped.InitialSides.Enemy.Hero.UnitTag != TagUnitEnemyChar {
		t.Fatalf("hero snapshot not flipped: %s", flipped.InitialSides.Enemy.Hero.UnitTag)
	}
	if flipped.InitialSides.Myself.Character.UnitTag != TagUnitMyselfChar {
		t.Fatalf("enemy hero must become myself hero, got %s", flipped.InitialSides.Myself.Character.UnitTag)
	}
	roundTrip, err := FlipReplayJSONForDefender(flippedJSON)
	if err != nil {
		t.Fatalf("flip back: %v", err)
	}
	if roundTrip != string(original) {
		t.Fatalf("double flip must reproduce the original packet")
	}
}

// TestCompactSnapshots验证快照去重开关能显著压缩体积且终端状态一致（接缝 #8）。
func TestCompactSnapshots(t *testing.T) {
	cfg := goldenConfig(t)
	build := func(compact bool) *Request {
		request := goldenRequest(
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
		request.CompactSnapshots = compact
		return request
	}

	full := goldenSimulate(t, cfg, build(false))
	compact := goldenSimulate(t, cfg, build(true))
	fullJSON, err := json.Marshal(full)
	if err != nil {
		t.Fatalf("marshal full: %v", err)
	}
	compactJSON, err := json.Marshal(compact)
	if err != nil {
		t.Fatalf("marshal compact: %v", err)
	}
	if len(compactJSON) >= len(fullJSON) {
		t.Fatalf("compact packet must be smaller: full=%d compact=%d", len(fullJSON), len(compactJSON))
	}
	reduction := 1 - float64(len(compactJSON))/float64(len(fullJSON))
	if reduction < 0.2 {
		t.Fatalf("compact packet reduction too small: %.2f", reduction)
	}
	if len(compact.Steps) != len(full.Steps) {
		t.Fatalf("compaction must not change step count: %d vs %d", len(compact.Steps), len(full.Steps))
	}
	if compact.Result != full.Result {
		t.Fatalf("compaction must not change the result")
	}

	// 终端状态一致：每个单位最后一次下发的快照必须与完整包的末次快照相同。
	fullLast := lastSnapshots(full.Steps)
	compactLast := lastSnapshots(compact.Steps)
	for tag, want := range fullLast {
		got, ok := compactLast[tag]
		if !ok {
			t.Fatalf("compact packet lost terminal snapshot for %s", tag)
		}
		if got != want {
			t.Fatalf("terminal snapshot differs for %s: %s vs %s", tag, got, want)
		}
	}
	for tag := range compactLast {
		if _, ok := fullLast[tag]; !ok {
			t.Fatalf("compact packet invented a snapshot for %s", tag)
		}
	}
	t.Logf("compact snapshots: full=%d compact=%d reduction=%.1f%%", len(fullJSON), len(compactJSON), reduction*100)
}

// lastSnapshots收集每条战报里每个单位最后一次出现的快照文本。
func lastSnapshots(steps []Step) map[string]string {
	last := map[string]string{}
	record := func(snapshot *UnitSnapshot) {
		if snapshot == nil {
			return
		}
		raw, err := json.Marshal(snapshot)
		if err != nil {
			return
		}
		last[snapshot.UnitTag] = string(raw)
	}
	for index := range steps {
		record(steps[index].ActorSnapshot)
		record(steps[index].TargetSnapshot)
		for outcomeIndex := range steps[index].Outcomes {
			record(steps[index].Outcomes[outcomeIndex].ActorSnapshot)
			record(steps[index].Outcomes[outcomeIndex].TargetSnapshot)
		}
	}
	return last
}

// TestRulesOverrideAndCataclysm验证上限配置化与天劫层数（接缝 #7）。
func TestRulesOverrideAndCataclysm(t *testing.T) {
	cfg := goldenConfig(t)

	// 默认上限4：5个单位应被拒绝。
	sturdyAttributes := func() *AttributeInput {
		attributes := goldenAttributes()
		attributes.MaxHP = 10000000
		attributes.Attack = 1
		attributes.Crit = 0
		attributes.Combo = 0
		return attributes
	}
	fiveUnits := func(team Team, count int) []UnitInput {
		units := []UnitInput{goldenHeroUnit(characterUnitTag(team), "主角", sturdyAttributes())}
		for index := 0; index < count; index++ {
			units = append(units, UnitInput{
				UnitTag:       "Battle.Unit." + string(team) + ".Filler." + strconv.Itoa(index),
				DisplayName:   "填充",
				Attributes:    sturdyAttributes(),
				SkillTags:     []string{goldenNormal},
				CanBeTargeted: boolPointer(true),
			})
		}
		return units
	}
	if _, err := Simulate(cfg, goldenRequest(fiveUnits(TeamMyself, 4), fiveUnits(TeamEnemy, 0), 5)); err == nil {
		t.Fatalf("default rule must reject 5 units per team")
	}

	five := Rules{MaxUnitsPerTeam: 5, MaxRoundLimit: 2}
	packet := goldenSimulate(t, cfg, &Request{
		ProtocolVersion: ProtocolVersion,
		Seed:            goldenSeed,
		Rules:           &five,
		Teams: map[string][]UnitInput{
			string(TeamMyself): fiveUnits(TeamMyself, 4),
			string(TeamEnemy):  fiveUnits(TeamEnemy, 4),
		},
	})
	if packet.Result.MaxRound != 2 {
		t.Fatalf("round cap override failed: %d", packet.Result.MaxRound)
	}
	if packet.Result.EndRound != 3 {
		t.Fatalf("expected timeout at cap+1, got %d", packet.Result.EndRound)
	}

	// 天劫：第2回合起每回合叠一层，最终增伤每层+2000bps，最多9层。
	cataclysmRules := Rules{MaxUnitsPerTeam: 4, MaxRoundLimit: 30, CataclysmStartRound: 2}
	simulator, err := newSim(cfg, &Request{
		ProtocolVersion: ProtocolVersion,
		Seed:            goldenSeed,
		Rules:           &cataclysmRules,
		Teams: map[string][]UnitInput{
			string(TeamMyself): {goldenHeroUnit(TagUnitMyselfChar, "甲", goldenAttributes())},
			string(TeamEnemy):  {goldenHeroUnit(TagUnitEnemyChar, "乙", goldenAttributes())},
		},
	})
	if err != nil {
		t.Fatalf("newSim: %v", err)
	}
	hero := simulator.unitByTag[TagUnitMyselfChar]
	baseDamageBonus := hero.stat(config.StatFinalDamageBonus)
	simulator.currentRound = 2
	simulator.applyCataclysm()
	if hero.cataclysmStacks != 1 {
		t.Fatalf("cataclysm stacks: got %d, want 1", hero.cataclysmStacks)
	}
	if got := hero.stat(config.StatFinalDamageBonus) - baseDamageBonus; got != 2000 {
		t.Fatalf("cataclysm damage bonus: got %.4f, want +2000", got)
	}
	simulator.currentRound = 20
	simulator.applyCataclysm()
	if hero.cataclysmStacks != MaxCataclysmStacks {
		t.Fatalf("cataclysm stack cap: got %d, want %d", hero.cataclysmStacks, MaxCataclysmStacks)
	}
	if got := hero.stat(config.StatHealBonus); got != float64(MaxCataclysmStacks*CataclysmHealBpsPerStack) {
		t.Fatalf("cataclysm heal penalty: got %.4f", got)
	}
}

// TestAddUnitRuntimeSeam验证反复用造兵入口与身份元字段（接缝 #3/#6）。
func TestAddUnitRuntimeSeam(t *testing.T) {
	cfg := goldenConfig(t)
	rules := Rules{MaxUnitsPerTeam: 5, MaxRoundLimit: 30}
	simulator, err := newSim(cfg, &Request{
		ProtocolVersion: ProtocolVersion,
		Seed:            goldenSeed,
		Rules:           &rules,
		Teams: map[string][]UnitInput{
			string(TeamMyself): {goldenHeroUnit(TagUnitMyselfChar, "甲", goldenAttributes())},
			string(TeamEnemy):  {goldenHeroUnit(TagUnitEnemyChar, "乙", goldenAttributes())},
		},
	})
	if err != nil {
		t.Fatalf("newSim: %v", err)
	}
	hero := simulator.unitByTag[TagUnitMyselfChar]
	if !hero.isHero || !hero.canBeTargeted || hero.slotID != 0 {
		t.Fatalf("hero metadata wrong: hero=%v targetable=%v slot=%d", hero.isHero, hero.canBeTargeted, hero.slotID)
	}

	summon := UnitInput{
		UnitTag:       "Battle.Unit.Myself.Summon.1",
		DisplayName:   "召唤物",
		Attributes:    goldenAttributes(),
		SkillTags:     []string{goldenNormal},
		IsHero:        boolPointer(false),
		CanBeTargeted: boolPointer(true),
		SlotIndex:     3,
	}
	created, err := simulator.addUnit(TeamMyself, summon)
	if err != nil {
		t.Fatalf("addUnit: %v", err)
	}
	if created.isHero || !created.canBeTargeted || created.slotID != 3 {
		t.Fatalf("summon metadata wrong: hero=%v targetable=%v slot=%d", created.isHero, created.canBeTargeted, created.slotID)
	}
	if !simulator.queueBySpeed(created, goldenNormal) {
		t.Fatalf("runtime summoned unit must join the action queue")
	}
	if _, err := simulator.addUnit(TeamMyself, summon); err == nil {
		t.Fatalf("duplicate unit tag must be rejected")
	}
	unknown := summon
	unknown.UnitTag = "Battle.Unit.Myself.Summon.2"
	unknown.DaoBodyTag = "DaoBody.NotExist"
	if _, err := simulator.addUnit(TeamMyself, unknown); err == nil {
		t.Fatalf("unknown dao body must be rejected")
	}

	targets := simulator.resolveTargets(hero, TargetSweepAll)
	if len(targets) != 1 || targets[0].tag != TagUnitEnemyChar {
		t.Fatalf("sweep all must return the single enemy hero, got %d", len(targets))
	}
	if targets := simulator.resolveTargets(hero, TargetLockHero); len(targets) != 1 || !targets[0].isHero {
		t.Fatalf("lock hero must return the enemy hero")
	}
	t.Logf("runtime unit seam verified: units=%d", len(simulator.units))
}

// TestProtocolBackwardCompatibility验证默认配置下战报仍兼容现有客户端解析。
func TestProtocolBackwardCompatibility(t *testing.T) {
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
	raw, err := json.Marshal(packet)
	if err != nil {
		t.Fatalf("marshal: %v", err)
	}
	var decoded map[string]any
	if err := json.Unmarshal(raw, &decoded); err != nil {
		t.Fatalf("unmarshal: %v", err)
	}

	sides, ok := decoded["initial_sides"].(map[string]any)
	if !ok {
		t.Fatalf("initial_sides missing")
	}
	myself, ok := sides["myself"].(map[string]any)
	if !ok {
		t.Fatalf("initial_sides.myself missing")
	}
	for _, legacy := range []string{"character", "pet", "display_name"} {
		if _, exists := myself[legacy]; !exists {
			t.Fatalf("legacy side field %q missing", legacy)
		}
	}
	for _, added := range []string{"hero", "companions"} {
		if _, exists := myself[added]; exists {
			t.Fatalf("phase 1 must not emit %q in side info", added)
		}
	}
	character, ok := myself["character"].(map[string]any)
	if !ok {
		t.Fatalf("character snapshot missing")
	}
	legacySnapshotFields := []string{
		"unit_tag", "team", "display_name", "spine_tag", "scale", "hp", "max_hp",
		"shield", "energy", "max_energy", "attack", "defense", "speed", "states",
	}
	for _, field := range legacySnapshotFields {
		if _, exists := character[field]; !exists {
			t.Fatalf("legacy snapshot field %q missing", field)
		}
	}

	result, ok := decoded["result"].(map[string]any)
	if !ok {
		t.Fatalf("result missing")
	}
	if _, exists := result["draw"]; exists {
		t.Fatalf("phase 1 must not emit draw on a decided battle")
	}
	steps, ok := decoded["steps"].([]any)
	if !ok || len(steps) == 0 {
		t.Fatalf("steps missing")
	}
	for index, stepValue := range steps {
		step, ok := stepValue.(map[string]any)
		if !ok {
			t.Fatalf("step %d is not an object", index)
		}
		if _, exists := step["non_fatal"]; exists {
			t.Fatalf("phase 1 must not emit non_fatal for fatal-only battles")
		}
	}
	t.Logf("protocol compatible: steps=%d", len(steps))
}
