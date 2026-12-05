package battle

import (
	"crypto/rand"
	"encoding/hex"
	"fmt"
	"math"
	"sort"
	"sync/atomic"
	"time"

	"cleansofttissue/server/internal/config"
)

const (
	MaxUnitsPerTeam    = 4
	MaxSkillsPerUnit   = 16
	MaxAttributeAbsVal = 1e9
)

// sim表示一次权威战斗演算的全部运行时状态
type sim struct {
	cfg              *config.Config
	rng              *rng
	seed             int64
	units            []*unit
	unitByTag        map[string]*unit
	initialSnapshots map[string]*UnitSnapshot
	queue            []*queueEntry
	nextSequence     int64
	currentDistance  float64
	currentRound     int
	maxRound         int
	battleStart      bool
	ended            bool
	steps            []*Step
	seq              int
	stepStack        []*Step
	syntheticSteps   int
	lastHitLanded    bool
	iterations       int
	result           Result
}

// battleCounter用于生成唯一战报编号
var battleCounter uint64

// Simulate按请求执行一次确定性战斗演算并返回权威战报
func Simulate(cfg *config.Config, req *Request) (*Packet, error) {
	simulator, err := newSim(cfg, req)
	if err != nil {
		return nil, err
	}
	simulator.run()
	return simulator.buildPacket(), nil
}

// newSim按请求构造演算上下文并完成参战单位与技能授予
func newSim(cfg *config.Config, req *Request) (*sim, error) {
	if cfg == nil {
		return nil, fmt.Errorf("config is not loaded")
	}
	if req == nil {
		return nil, fmt.Errorf("request body is empty")
	}

	seed := req.Seed
	if seed == 0 {
		//默认种子取毫秒时间戳，保证能被JSON双精度无损承载
		seed = time.Now().UnixMilli()
	}
	maxRound := req.RoundCap
	if maxRound <= 0 || maxRound > MaxRoundLimit {
		maxRound = MaxRoundLimit
	}

	simulator := &sim{
		cfg:              cfg,
		rng:              newRng(seed),
		seed:             seed,
		unitByTag:        map[string]*unit{},
		initialSnapshots: map[string]*UnitSnapshot{},
		maxRound:         maxRound,
	}

	for _, team := range []Team{TeamMyself, TeamEnemy} {
		inputs, ok := req.Teams[string(team)]
		if !ok || len(inputs) == 0 {
			return nil, fmt.Errorf("team %s is missing or empty", team)
		}
		if len(inputs) > MaxUnitsPerTeam {
			return nil, fmt.Errorf("team %s exceeds max unit count (%d)", team, MaxUnitsPerTeam)
		}
		sorted := make([]UnitInput, len(inputs))
		copy(sorted, inputs)
		sort.SliceStable(sorted, func(left int, right int) bool {
			leftPet := isPetUnitTag(sorted[left].UnitTag)
			rightPet := isPetUnitTag(sorted[right].UnitTag)
			if leftPet != rightPet {
				return !leftPet
			}
			return sorted[left].UnitTag < sorted[right].UnitTag
		})
		for _, input := range sorted {
			created, err := simulator.createUnit(team, input)
			if err != nil {
				return nil, err
			}
			simulator.units = append(simulator.units, created)
			simulator.unitByTag[created.tag] = created
		}
	}

	//普通攻击在授技时即按当前速度入队，反击不进入初始队列
	for _, current := range simulator.units {
		for _, instance := range current.skills {
			if instance.category == "NormalAttack" && !isCounterTag(instance.tag) {
				simulator.queueBySpeed(current, instance.tag)
			}
		}
	}
	return simulator, nil
}

// createUnit按输入构造单个参战单位并授予全部技能
func (s *sim) createUnit(team Team, input UnitInput) (*unit, error) {
	if input.UnitTag == "" {
		return nil, fmt.Errorf("team %s has a unit with empty tag", team)
	}
	if len(input.SkillTags) > MaxSkillsPerUnit {
		return nil, fmt.Errorf("unit %s exceeds max skill count (%d)", input.UnitTag, MaxSkillsPerUnit)
	}
	if err := validateAttributeInput(input.Attributes); err != nil {
		return nil, fmt.Errorf("unit %s invalid attributes: %w", input.UnitTag, err)
	}
	if _, exists := s.unitByTag[input.UnitTag]; exists {
		return nil, fmt.Errorf("duplicate unit tag %s", input.UnitTag)
	}

	attributes := config.DefaultAttributes()
	maxEnergy := float64(DefaultMaxEnergy)
	if input.Attributes != nil {
		attributes[config.StatAttack] = input.Attributes.Attack
		attributes[config.StatDefense] = input.Attributes.Defense
		attributes[config.StatMaxHP] = input.Attributes.MaxHP
		attributes[config.StatSpeed] = input.Attributes.Speed
		attributes[config.StatCrit] = input.Attributes.Crit
		attributes[config.StatCombo] = input.Attributes.Combo
		attributes[config.StatDodge] = input.Attributes.Dodge
		attributes[config.StatCounter] = input.Attributes.Counter
		attributes[config.StatStun] = input.Attributes.Stun
		attributes[config.StatLifeSteal] = input.Attributes.LifeSteal
		attributes[config.StatAntiCrit] = input.Attributes.AntiCrit
		attributes[config.StatAntiCombo] = input.Attributes.AntiCombo
		attributes[config.StatAntiDodge] = input.Attributes.AntiDodge
		attributes[config.StatAntiCounter] = input.Attributes.AntiCounter
		attributes[config.StatAntiStun] = input.Attributes.AntiStun
		attributes[config.StatAntiLifeSteal] = input.Attributes.AntiLifeSteal
		attributes[config.StatCritDamageBonus] = input.Attributes.CritDamageBonus
		attributes[config.StatCritDamageReduction] = input.Attributes.CritDamageReduction
		attributes[config.StatFinalDamageBonus] = input.Attributes.FinalBonus
		attributes[config.StatFinalDamageReduction] = input.Attributes.FinalReduction
		attributes[config.StatPetDamageBonus] = input.Attributes.PetDamageBonus
		attributes[config.StatPetDamageReduction] = input.Attributes.PetDamageReduction
		attributes[config.StatHealBonus] = input.Attributes.HealBonus
		maxEnergy = input.Attributes.MaxEnergy
	}

	isPet := isPetUnitTag(input.UnitTag)
	if !isFinite(attributes[config.StatAttack]) || !isFinite(attributes[config.StatDefense]) ||
		!isFinite(attributes[config.StatMaxHP]) || !isFinite(attributes[config.StatSpeed]) {
		return nil, fmt.Errorf("unit %s has non finite attributes", input.UnitTag)
	}
	if !isPet && (attributes[config.StatMaxHP] <= 0 || attributes[config.StatSpeed] <= 0) {
		return nil, fmt.Errorf("unit %s requires positive max hp and speed", input.UnitTag)
	}
	attributes[config.StatMaxHP] = math.Max(1, attributes[config.StatMaxHP])
	attributes[config.StatSpeed] = math.Max(1, attributes[config.StatSpeed])
	if maxEnergy < 1 {
		maxEnergy = 1
	}

	scale := input.VisualScale
	if scale <= 0 {
		scale = 1
	}
	created := &unit{
		tag:         input.UnitTag,
		team:        team,
		displayName: input.DisplayName,
		spineTag:    input.SpineTag,
		scale:       scale,
		isPet:       isPet,
		order:       len(s.units),
		base:        attributes,
		maxEnergy:   maxEnergy,
		hp:          attributes[config.StatMaxHP],
	}

	granted := map[string]bool{}
	for _, skillTag := range input.SkillTags {
		if skillTag == "" || granted[skillTag] {
			continue
		}
		granted[skillTag] = true
		category, row, ok := resolveSkillCategory(s.cfg, skillTag)
		if !ok {
			return nil, fmt.Errorf("unit %s references unresolved skill %s", input.UnitTag, skillTag)
		}
		scaleBps := BasisPointScale
		if input.SkillScaleBps != nil {
			if customScale := input.SkillScaleBps[skillTag]; customScale > 0 {
				scaleBps = customScale
			}
		}
		instance := &skillInstance{
			tag:         skillTag,
			row:         row,
			category:    category,
			owner:       created,
			hpThreshold: 0.5,
			scaleBps:    scaleBps,
		}
		if row != nil {
			instance.eventTag = eventTagForTiming(row.TriggerTiming)
			for _, spec := range row.AtomicEffects {
				if spec.ConditionThresholdPercent > 0 {
					instance.hpThreshold = spec.ConditionThresholdPercent
					break
				}
			}
		}
		created.skills = append(created.skills, instance)
	}

	s.initialSnapshots[created.tag] = created.snapshot()
	return created, nil
}

// resolveSkillCategory按配置行或标签族解析技能类别
func resolveSkillCategory(cfg *config.Config, tag string) (string, *config.SkillRow, bool) {
	if row := cfg.FindSkill(tag); row != nil {
		return row.Category, row, true
	}
	switch {
	case isAttackTag(tag):
		return "NormalAttack", nil, true
	case isSkillTag(tag):
		return "ActiveUlt", nil, true
	case isCounterTag(tag):
		return "Counter", nil, true
	case isDeathTag(tag):
		return "Death", nil, true
	case isPetActiveTag(tag):
		return "PetActive", nil, true
	case isPassiveTag(tag):
		return "PassiveTrigger", nil, true
	}
	return "", nil, false
}

// run推进整场战斗直到结算收口
func (s *sim) run() {
	s.battleStart = true
	s.currentDistance = 0
	s.currentRound = 1
	s.appendStep(&Step{Type: StepRoundStart, Round: 1})

	s.broadcastBattleStarted()
	if s.ended {
		return
	}
	s.broadcastRoundChanged()
	if s.ended {
		return
	}

	for s.battleStart && !s.ended {
		s.iterations++
		if s.iterations > MaxIterations {
			s.finish(EndError, TeamInvalid)
			return
		}
		if !s.executeNextAction() {
			return
		}
	}
	if !s.ended {
		s.finish(EndError, TeamInvalid)
	}
}

// broadcastBattleStarted触发全部开场被动
func (s *sim) broadcastBattleStarted() {
	for _, current := range s.units {
		for _, instance := range current.skills {
			if instance.category != "PassiveTrigger" || instance.row == nil {
				continue
			}
			if instance.row.TriggerTiming != "OnBattleStart" {
				continue
			}
			s.triggerPassive(instance)
		}
	}
	s.releaseSyntheticSteps()
}

// broadcastRoundChanged按回合推进触发大招兜底插队，灵宠间隔插队与回合被动
func (s *sim) broadcastRoundChanged() {
	round := s.currentRound
	for _, current := range s.units {
		s.tryQueueUltForUnit(current)
		for _, instance := range current.skills {
			switch instance.category {
			case "PetActive":
				interval := DefaultPetInterval
				if instance.row != nil && instance.row.CooldownRounds > 0 {
					interval = instance.row.CooldownRounds
				}
				if interval > 0 && round%interval == 0 {
					s.queueImmediate(current, instance.tag)
				}
			case "PassiveTrigger":
				if instance.row != nil && instance.row.TriggerTiming == "OnRoundStart" {
					s.triggerPassive(instance)
				}
			}
		}
	}
	s.releaseSyntheticSteps()
}

// advanceRoundStartTurnEffects推进全部存活单位回合开始阶段的Buff与持续效果
func (s *sim) advanceRoundStartTurnEffects() {
	for _, current := range s.units {
		if !current.alive() {
			continue
		}
		s.advanceTurnEffects(current, phaseRoundStart)
		s.releaseSyntheticSteps()
	}
}

// executeNextAction推进到下一次行动，返回是否仍需继续推进
func (s *sim) executeNextAction() bool {
	if !s.battleStart {
		return false
	}

	best := s.findNextAction()
	if best == nil {
		s.finish(EndError, TeamInvalid)
		return false
	}

	actionTime := best.remaining
	actionSpeed := best.speed
	if !isFinite(actionTime) || actionTime < 0 || !isFinite(actionSpeed) || actionSpeed < 0 ||
		(actionTime > 0 && actionSpeed <= 0) {
		s.finish(EndError, TeamInvalid)
		return false
	}
	actionDistance := actionTime * actionSpeed
	if !isFinite(actionDistance) || actionDistance < 0 {
		s.finish(EndError, TeamInvalid)
		return false
	}

	//先对既有队列条目扣除本次推进时间，避免后面回合广播新插队的行动被误扣时间
	for _, entry := range s.queue {
		if entry == best {
			entry.remaining = 0
		} else {
			entry.remaining = math.Max(0, entry.remaining-actionTime)
		}
	}

	s.currentDistance += actionDistance
	roundAdvanced := false
	for s.currentDistance > float64(s.currentRound)*RoundDistance+TimeEpsilon {
		s.currentRound++
		if s.currentRound > s.maxRound {
			s.finish(EndTimeout, TeamEnemy)
			return false
		}
		roundAdvanced = true
		s.appendStep(&Step{Type: StepRoundStart, Round: s.currentRound})
		s.advanceRoundStartTurnEffects()
		if s.ended || !s.battleStart {
			return false
		}
		s.broadcastRoundChanged()
		if s.ended || !s.battleStart {
			return false
		}
	}

	//回合广播可能通过Buff或灵宠插入立即行动，重新选出最高优先级条目
	if roundAdvanced {
		best = s.findNextAction()
		if best == nil {
			s.finish(EndError, TeamInvalid)
			return false
		}
	}

	s.removeFromQueue(best)
	s.executeAction(best)
	return !s.ended
}

// findNextAction查找排序最优的行动条目，任一条目非法时返回空
func (s *sim) findNextAction() *queueEntry {
	var best *queueEntry
	for _, entry := range s.queue {
		if !isValidEntry(entry) {
			return nil
		}
		if best == nil || higherPriority(entry, best) {
			best = entry
		}
	}
	return best
}

// removeFromQueue把指定条目移出行动队列
func (s *sim) removeFromQueue(target *queueEntry) {
	for index, entry := range s.queue {
		if entry == target {
			s.queue = append(s.queue[:index], s.queue[index+1:]...)
			return
		}
	}
}

// queueBySpeed按单位当前速度把行动排入队列
func (s *sim) queueBySpeed(target *unit, actionTag string) bool {
	if target == nil || !target.alive() {
		return false
	}
	speed := target.stat(config.StatSpeed)
	if !isFinite(speed) || speed <= 0 {
		return false
	}
	return s.addQueueEntry(target, actionTag, false, speed)
}

// queueImmediate以立即出手方式把行动插入队列
func (s *sim) queueImmediate(target *unit, actionTag string) bool {
	if target == nil {
		return false
	}
	return s.addQueueEntry(target, actionTag, true, 0)
}

// queueImmediateForUnit在目标单位持有指定技能时插入立即行动
func (s *sim) queueImmediateForUnit(target *unit, actionTag string) bool {
	if target == nil || target.findSkill(actionTag) == nil {
		return false
	}
	return s.queueImmediate(target, actionTag)
}

// addQueueEntry按立即插队或速度路程两种口径写入一条队列记录
func (s *sim) addQueueEntry(target *unit, actionTag string, immediate bool, speed float64) bool {
	if actionTag == "" || target.team == TeamInvalid {
		return false
	}
	for _, entry := range s.queue {
		if entry.unit == target && entry.actionTag == actionTag {
			return false
		}
	}

	remaining := 0.0
	entrySpeed := 0.0
	if !immediate {
		if !isFinite(speed) || speed <= 0 {
			return false
		}
		remaining = RoundDistance / speed
		entrySpeed = speed
	}

	entry := &queueEntry{
		team:      target.team,
		unit:      target,
		actionTag: actionTag,
		remaining: remaining,
		speed:     entrySpeed,
		sequence:  s.nextSequence,
		immediate: immediate,
	}
	s.nextSequence++
	s.queue = append(s.queue, entry)
	return true
}

// appendStep追加一条战报步骤并分配序号
func (s *sim) appendStep(step *Step) *Step {
	s.seq++
	step.Seq = s.seq
	if step.Round == 0 {
		step.Round = s.currentRound
	}
	s.steps = append(s.steps, step)
	return step
}

// pushStep追加步骤并压入结算归属栈
func (s *sim) pushStep(step *Step) *Step {
	appended := s.appendStep(step)
	s.stepStack = append(s.stepStack, appended)
	return appended
}

// popStep弹出结算归属栈顶
func (s *sim) popStep() {
	if len(s.stepStack) > 0 {
		s.stepStack = s.stepStack[:len(s.stepStack)-1]
	}
}

// topStep返回当前结算归属的步骤
func (s *sim) topStep() *Step {
	if len(s.stepStack) == 0 {
		return nil
	}
	return s.stepStack[len(s.stepStack)-1]
}

// addOutcome把结算结果写入当前归属步骤
func (s *sim) addOutcome(outcome Outcome) {
	step := s.topStep()
	if step == nil {
		step = s.pushStep(&Step{Type: StepAction, Round: s.currentRound, IsPassive: true})
		s.syntheticSteps++
	}
	step.Outcomes = append(step.Outcomes, outcome)
}

// releaseSyntheticSteps释放兜底创建的归属步骤
func (s *sim) releaseSyntheticSteps() {
	for s.syntheticSteps > 0 {
		s.popStep()
		s.syntheticSteps--
	}
}

// beginActionStep创建一条行动步骤并压入结算归属栈
func (s *sim) beginActionStep(actor *unit, instance *skillInstance, isCounter bool, isCombo bool, isPassive bool, animSlotOverride string) *Step {
	step := &Step{
		Type:         StepAction,
		Round:        s.currentRound,
		ActorTeam:    actor.team,
		ActorUnitTag: actor.tag,
		SkillTag:     instance.tag,
		IsComboHit:   isCombo,
		IsCounter:    isCounter,
		IsPassive:    isPassive,
	}
	if instance.row != nil {
		step.AnimSlot = instance.row.AnimationSlot
		step.CastEffectTag = instance.row.CastEffectTag
		step.ProjectileEffectTag = instance.row.ProjectileEffectTag
		step.HitEffectTag = instance.row.HitEffectTag
	} else {
		step.AnimSlot = defaultAnimSlotForCategory(instance.category)
	}
	if animSlotOverride != "" {
		step.AnimSlot = animSlotOverride
	}
	if isPassive {
		step.AnimSlot = ""
	}
	s.lastHitLanded = false
	return s.pushStep(step)
}

// finalizeActionStep写入行动者终值快照并把该步骤全部结算结果同步到行动结束状态
func (s *sim) finalizeActionStep(step *Step, actor *unit) {
	step.ActorSnapshot = actor.snapshot()
	for index := range step.Outcomes {
		outcome := &step.Outcomes[index]
		outcome.ActorHPAfter = actor.hp
		outcome.ActorShieldAfter = actor.shield
		outcome.ActorEnergyAfter = actor.energy
		outcome.ActorSnapshot = actor.snapshot()
		if targetUnit := s.unitByTag[outcome.TargetUnitTag]; targetUnit != nil {
			outcome.TargetHPAfter = targetUnit.hp
			outcome.TargetShieldAfter = targetUnit.shield
			outcome.TargetEnergyAfter = targetUnit.energy
			outcome.TargetStates = targetUnit.states()
			outcome.TargetSnapshot = targetUnit.snapshot()
		}
	}
	for len(s.stepStack) > 0 {
		top := s.stepStack[len(s.stepStack)-1]
		s.stepStack = s.stepStack[:len(s.stepStack)-1]
		if top == step {
			break
		}
		if s.syntheticSteps > 0 {
			s.syntheticSteps--
		}
	}
}

// finish写入权威结算结果并停止战斗推进
func (s *sim) finish(reason EndReason, winner Team) {
	if s.ended {
		return
	}
	s.ended = true
	s.battleStart = false
	s.queue = nil
	s.result = Result{
		EndReason: reason,
		Winner:    winner,
		EndRound:  s.currentRound,
		MaxRound:  s.maxRound,
	}
	if winner == TeamMyself {
		s.result.MyselfVictoriesDelta = 1
	}
	if winner == TeamEnemy {
		s.result.MyselfLivesDelta = -1
	}
}

// buildPacket组装完整权威战报
func (s *sim) buildPacket() *Packet {
	steps := make([]Step, 0, len(s.steps))
	for _, step := range s.steps {
		steps = append(steps, *step)
	}
	finalSnapshots := map[string]*UnitSnapshot{}
	for _, current := range s.units {
		finalSnapshots[current.tag] = current.snapshot()
	}
	return &Packet{
		BattleID:        makeBattleID(),
		ProtocolVersion: ProtocolVersion,
		Seed:            s.seed,
		RoundCap:        s.maxRound,
		InitialSides:    s.buildSides(s.initialSnapshots),
		Steps:           steps,
		FinalSides:      s.buildSides(finalSnapshots),
		Result:          s.result,
	}
}

// buildSides按快照表组装双方阵营信息
func (s *sim) buildSides(snapshots map[string]*UnitSnapshot) Sides {
	sides := Sides{}
	for _, team := range []Team{TeamMyself, TeamEnemy} {
		info := SideInfo{}
		for _, current := range s.units {
			if current.team != team {
				continue
			}
			snapshot := snapshots[current.tag]
			if snapshot == nil {
				continue
			}
			if current.isPet {
				if info.Pet == nil {
					info.Pet = snapshot
				}
			} else if info.Character == nil {
				info.Character = snapshot
				info.DisplayName = snapshot.DisplayName
			}
		}
		if team == TeamMyself {
			sides.Myself = info
		} else {
			sides.Enemy = info
		}
	}
	return sides
}

// validateAttributeInput校验面板属性无NaN/Inf与越界极端值
func validateAttributeInput(attr *AttributeInput) error {
	if attr == nil {
		return nil
	}
	values := []float64{
		attr.Attack, attr.Defense, attr.MaxHP, attr.Speed, attr.MaxEnergy,
		attr.Crit, attr.Combo, attr.Dodge, attr.Counter, attr.Stun, attr.LifeSteal,
		attr.AntiCrit, attr.AntiCombo, attr.AntiDodge, attr.AntiCounter, attr.AntiStun, attr.AntiLifeSteal,
		attr.CritDamageBonus, attr.CritDamageReduction, attr.FinalBonus, attr.FinalReduction,
		attr.PetDamageBonus, attr.PetDamageReduction, attr.HealBonus,
	}
	for _, v := range values {
		if math.IsNaN(v) || math.IsInf(v, 0) || math.Abs(v) > MaxAttributeAbsVal {
			return fmt.Errorf("attribute out of allowed range")
		}
	}
	return nil
}

// makeBattleID生成不可预测的唯一战报编号
func makeBattleID() string {
	randomBytes := make([]byte, 12)
	if _, err := rand.Read(randomBytes); err == nil {
		return fmt.Sprintf("btl_%d_%s", time.Now().UnixMilli(), hex.EncodeToString(randomBytes))
	}
	index := atomic.AddUint64(&battleCounter, 1)
	return fmt.Sprintf("btl_%d_%04d", time.Now().UnixMilli(), index%10000)
}
