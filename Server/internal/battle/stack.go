package battle

import (
	"fmt"
	"math"

	"cleansofttissue/server/internal/config"
)

//enterChain进入一次连锁触发层，达到MaxChainDepth硬上限时截断并记录标记。
func (s *sim) enterChain() bool {
	if s.chainDepth >= MaxChainDepth {
		s.markChainTruncated()
		return false
	}
	s.chainDepth++
	return true
}

//leaveChain退出当前连锁触发层。
func (s *sim) leaveChain() {
	if s.chainDepth > 0 {
		s.chainDepth--
	}
}

//markChainTruncated记录连锁深度触顶，并把标记写到当前归属步骤与终局结果。
func (s *sim) markChainTruncated() {
	s.chainTruncated = true
	if top := s.topStep(); top != nil {
		top.ChainTruncated = true
	}
}

//stackPtr返回指定阵营动态存活堆栈的切片指针。
func (s *sim) stackPtr(team Team) *[]*unit {
	switch team {
	case TeamMyself:
		return &s.myselfStack
	case TeamEnemy:
		return &s.enemyStack
	default:
		return nil
	}
}

//livingStack返回指定阵营按Pos 0..N-1顺序排列的存活单位列表。
func (s *sim) livingStack(team Team) []*unit {
	ptr := s.stackPtr(team)
	if ptr == nil {
		return nil
	}
	result := make([]*unit, 0, len(*ptr))
	for _, member := range *ptr {
		if member != nil && member.alive() {
			result = append(result, member)
		}
	}
	return result
}

//effectiveMaxUnits返回指定阵营在当前规则与道体约束下的存活单位上限。
func (s *sim) effectiveMaxUnits(team Team) int {
	limit := s.rules.MaxUnitsPerTeam
	if limit <= 0 {
		limit = MaxUnitsPerTeam
	}
	if hero := s.heroOf(team); hero != nil && hero.derived.Meta.MaxUnitsOverride > 0 {
		if hero.derived.Meta.MaxUnitsOverride < limit {
			limit = hero.derived.Meta.MaxUnitsOverride
		}
	}
	return limit
}

//insertUnitIntoStack按SpawnPlacement把新单位插入动态堆栈并重算全队槽位，返回既有单位的位移列表。
func (s *sim) insertUnitIntoStack(team Team, created *unit, placement SpawnPlacement) []SlotMove {
	ptr := s.stackPtr(team)
	if ptr == nil || created == nil {
		return nil
	}
	stack := *ptr
	insertIndex := len(stack)
	switch placement {
	case SpawnPushFront:
		insertIndex = 0
	case SpawnInsertBeforeHero:
		heroIndex := indexOfHeroInStack(stack)
		if heroIndex >= 0 {
			insertIndex = heroIndex
		} else {
			insertIndex = 0
		}
	case SpawnInsertBehindHero:
		heroIndex := indexOfHeroInStack(stack)
		if heroIndex >= 0 {
			insertIndex = heroIndex + 1
		} else {
			insertIndex = len(stack)
		}
	default:
		insertIndex = len(stack)
	}
	if insertIndex < 0 {
		insertIndex = 0
	}
	if insertIndex > len(stack) {
		insertIndex = len(stack)
	}

	updated := make([]*unit, 0, len(stack)+1)
	updated = append(updated, stack[:insertIndex]...)
	updated = append(updated, created)
	updated = append(updated, stack[insertIndex:]...)
	*ptr = updated

	moves := make([]SlotMove, 0, len(updated))
	for index, member := range updated {
		if member == created {
			member.slotID = index
			continue
		}
		if member.slotID != index {
			moves = append(moves, SlotMove{
				UnitTag:  member.tag,
				Team:     member.team,
				FromSlot: member.slotID,
				ToSlot:   index,
			})
			member.slotID = index
		}
	}
	return moves
}

//removeUnitFromStack把阵亡从属移出动态堆栈并紧缩补位，返回前移单位的位移列表。
func (s *sim) removeUnitFromStack(dead *unit) []SlotMove {
	if dead == nil {
		return nil
	}
	ptr := s.stackPtr(dead.team)
	if ptr == nil {
		return nil
	}
	stack := *ptr
	kept := make([]*unit, 0, len(stack))
	for _, member := range stack {
		if member == nil || member == dead || !member.alive() {
			continue
		}
		kept = append(kept, member)
	}
	*ptr = kept

	moves := make([]SlotMove, 0, len(kept))
	for index, member := range kept {
		if member.slotID != index {
			moves = append(moves, SlotMove{
				UnitTag:  member.tag,
				Team:     member.team,
				FromSlot: member.slotID,
				ToSlot:   index,
			})
			member.slotID = index
		}
	}
	return moves
}

//indexOfHeroInStack返回己方主角在堆栈中的下标，未找到返回-1。
func indexOfHeroInStack(stack []*unit) int {
	for index, member := range stack {
		if member != nil && member.isHero {
			return index
		}
	}
	return -1
}

//WanShouGuardSummonSpec返回万兽真君Phase 2每回合初自动召唤的护卫灵傀规格。
func WanShouGuardSummonSpec() SummonSpec {
	return SummonSpec{
		SummonTag:           TagSummonWanShouGuard,
		DisplayName:         "护卫灵傀",
		VisualKind:          VisualKindSpriteToken,
		VisualTemplateIndex: 0,
		VisualScale:         0.75,
		AttackRatioBps:      4500,
		DefenseRatioBps:     5000,
		MaxHpRatioBps:       3000,
		SpeedRatioBps:       8000,
		SpawnPlacement:      SpawnPushFront,
		OverflowPolicy:      OverflowMergeStrongest,
		TargetPolicy:        TargetFrontFirst,
		AllowCounter:        false,
	}
}

//applyRoundSummons结算回合初道体自动召唤（万兽真君Phase 2）。
func (s *sim) applyRoundSummons() {
	if !s.rules.EnablePhase2Stack {
		return
	}
	snapshotUnits := append([]*unit(nil), s.units...)
	for _, current := range snapshotUnits {
		if s.ended {
			return
		}
		if current == nil || !current.alive() || !current.isHero {
			continue
		}
		if !current.derived.Meta.AutoSummonOnRoundStart {
			continue
		}
		s.executeSummonUnit(current, WanShouGuardSummonSpec())
	}
}

//computeSummonStats按召唤规格、施法方主角面板与万兽真君继承加成计算召唤物攻防血速。
func (s *sim) computeSummonStats(caster *unit, spec SummonSpec) (attack float64, defense float64, maxHP float64, speed float64) {
	source := s.heroOf(caster.team)
	if source == nil {
		source = caster
	}
	attack = spec.BaseAttack
	defense = spec.BaseDefense
	maxHP = spec.BaseMaxHP
	speed = spec.BaseSpeed
	if source != nil {
		if spec.AttackRatioBps > 0 {
			attack += source.stat(config.StatAttack) * float64(spec.AttackRatioBps) / BasisPointScale
		}
		if spec.DefenseRatioBps > 0 {
			defense += source.stat(config.StatDefense) * float64(spec.DefenseRatioBps) / BasisPointScale
		}
		if spec.MaxHpRatioBps > 0 {
			maxHP += source.stat(config.StatMaxHP) * float64(spec.MaxHpRatioBps) / BasisPointScale
		}
		if spec.SpeedRatioBps > 0 {
			speed += source.stat(config.StatSpeed) * float64(spec.SpeedRatioBps) / BasisPointScale
		}
		if s.rules.EnablePhase2Stack {
			if bonusBps := source.derived.Meta.SummonHpInheritBonusBps; bonusBps > 0 {
				maxHP *= 1 + bonusBps/BasisPointScale
			}
			if bonusBps := source.derived.Meta.SummonDefenseInheritBonusBps; bonusBps > 0 {
				defense *= 1 + bonusBps/BasisPointScale
			}
		}
	}
	attack = math.Max(1, math.Floor(attack))
	defense = math.Max(0, math.Floor(defense))
	maxHP = math.Max(1, math.Floor(maxHP))
	speed = math.Max(1, math.Floor(speed))
	return attack, defense, maxHP, speed
}

//executeSummonUnit执行一次SummonUnit原子效果，处理禁召、正常入栈与满员溢出。
func (s *sim) executeSummonUnit(caster *unit, spec SummonSpec) {
	if caster == nil || s.ended {
		return
	}
	if !s.enterChain() {
		return
	}
	defer s.leaveChain()

	hero := s.heroOf(caster.team)
	if (hero != nil && hero.derived.Meta.ForbidSummon) || caster.derived.Meta.ForbidSummon {
		return
	}

	attack, defense, maxHP, speed := s.computeSummonStats(caster, spec)
	living := s.livingStack(caster.team)
	if !s.rules.EnablePhase2Stack {
		living = s.livingAllies(caster.team)
	}
	if len(living) >= s.effectiveMaxUnits(caster.team) {
		s.executeSummonOverflow(caster, spec, attack, defense, maxHP)
		return
	}

	s.nextSummonSeq++
	prefix := unitTagMyselfPrefix
	if caster.team == TeamEnemy {
		prefix = unitTagEnemyPrefix
	}
	unitTag := fmt.Sprintf("%sSummon.%d", prefix, s.nextSummonSeq)

	displayName := spec.DisplayName
	if displayName == "" {
		displayName = spec.SummonTag
	}
	if displayName == "" {
		displayName = "召唤物"
	}
	visualKind := spec.VisualKind
	if visualKind == "" {
		visualKind = VisualKindSpriteToken
	}
	placement := spec.SpawnPlacement
	if !IsValidSpawnPlacement(placement) {
		placement = SpawnPushBack
	}
	skillTags := append([]string(nil), spec.SkillTags...)
	if len(skillTags) == 0 {
		skillTags = []string{TagNormalDefault}
	}
	if spec.AllowCounter {
		hasCounter := false
		for _, tag := range skillTags {
			if isCounterTag(tag) {
				hasCounter = true
				break
			}
		}
		if !hasCounter {
			skillTags = append(skillTags, TagCounterDefault)
		}
	}

	isHeroFalse := false
	targetableTrue := true
	allowCounter := spec.AllowCounter
	input := UnitInput{
		UnitTag:             unitTag,
		DisplayName:         displayName,
		SpineTag:            spec.SpineTag,
		VisualScale:         spec.VisualScale,
		Attributes:          &AttributeInput{Attack: attack, Defense: defense, MaxHP: maxHP, Speed: speed, MaxEnergy: 0},
		SkillTags:           skillTags,
		IsHero:              &isHeroFalse,
		CanBeTargeted:       &targetableTrue,
		TargetPolicy:        spec.TargetPolicy,
		PierceRatioBps:      spec.PierceRatioBps,
		AllowCounter:        &allowCounter,
		VisualKind:          visualKind,
		VisualTemplateIndex: spec.VisualTemplateIndex,
		DeathEffects:        append([]AtomicEffectSpec(nil), spec.DeathEffects...),
		DeathSkillTag:       spec.DeathSkillTag,
	}

	created, moves, err := s.addUnitWithPlacement(caster.team, input, placement, true, spec.SummonTag)
	if err != nil || created == nil {
		return
	}

	//召唤物入速度队列，携带疾行标记时首次行动路程减半。
	for _, instance := range created.skills {
		if instance.category == "NormalAttack" && !isCounterTag(instance.tag) {
			if s.queueBySpeed(created, instance.tag) && spec.HasteStart {
				for _, entry := range s.queue {
					if entry.unit == created && entry.actionTag == instance.tag {
						entry.remaining *= 0.5
						break
					}
				}
			}
		}
	}

	s.appendStep(&Step{
		Type:           StepUnitSpawned,
		Round:          s.currentRound,
		ActorTeam:      caster.team,
		ActorUnitTag:   caster.tag,
		TargetTeam:     created.team,
		TargetUnitTag:  created.tag,
		SummonTag:      spec.SummonTag,
		SpawnPlacement: placement,
		TargetSnapshot: created.snapshot(),
	})
	if len(moves) > 0 {
		s.appendStep(&Step{
			Type:      StepUnitMoved,
			Round:     s.currentRound,
			ActorTeam: created.team,
			SlotMoves: moves,
		})
	}
}

//addUnitWithPlacement创建单位并按指定入位策略插入动态堆栈，供战中召唤复用addUnit底座。
func (s *sim) addUnitWithPlacement(team Team, input UnitInput, placement SpawnPlacement, isSummon bool, summonTag string) (*unit, []SlotMove, error) {
	created, err := s.addUnit(team, input)
	if err != nil {
		return nil, nil, err
	}
	created.isSummon = isSummon
	created.summonTag = summonTag
	if isSummon {
		created.hasEnergyBar = false
		created.maxEnergy = 0
		created.energy = 0
		if created.visualKind == "" {
			created.visualKind = VisualKindSpriteToken
		}
	}
	moves := s.insertUnitIntoStack(team, created, placement)
	return created, moves, nil
}

//executeSummonOverflow执行满员时的三种溢出转化策略，并在炼傀魔尊激活时追加溢出爆破。
func (s *sim) executeSummonOverflow(caster *unit, spec SummonSpec, attack float64, defense float64, maxHP float64) {
	policy := spec.OverflowPolicy
	if !IsValidOverflowPolicy(policy) {
		policy = OverflowMergeStrongest
	}
	switch policy {
	case OverflowShieldHero:
		s.executeOverflowShieldHero(caster, spec, maxHP)
	case OverflowExplodeEnemy:
		s.executeOverflowExplodeEnemy(caster, spec, attack, defense, maxHP)
	default:
		s.executeOverflowMergeStrongest(caster, spec, attack, maxHP)
	}

	if s.rules.EnablePhase2Stack && !s.ended {
		if hero := s.heroOf(caster.team); hero != nil && hero.alive() && hero.derived.Meta.LianKuiExplodeHpRatioBps > 0 {
			s.triggerLianKuiExplosion(hero, spec.SummonTag, maxHP)
		}
	}
}

//selectStrongestCompanion选出己方最强存活从属，按攻击降序、最大生命降序、槽位升序确定性裁决。
func (s *sim) selectStrongestCompanion(team Team) *unit {
	candidates := s.livingStack(team)
	if !s.rules.EnablePhase2Stack {
		candidates = s.livingAllies(team)
	}
	var best *unit
	for _, candidate := range candidates {
		if candidate == nil || !candidate.alive() || candidate.isHero {
			continue
		}
		if best == nil {
			best = candidate
			continue
		}
		candAtk := candidate.stat(config.StatAttack)
		bestAtk := best.stat(config.StatAttack)
		if candAtk > bestAtk {
			best = candidate
			continue
		}
		if candAtk == bestAtk {
			candHP := candidate.maxHP()
			bestHP := best.maxHP()
			if candHP > bestHP || (candHP == bestHP && candidate.slotID < best.slotID) {
				best = candidate
			}
		}
	}
	return best
}

//executeOverflowMergeStrongest执行灵体融合：把待召唤物60%攻血永久叠入最强从属（上限5层）并回血30%。
//当场上无从属可合并时（如单核满编上限1）明确兜底为护主灵盾。
func (s *sim) executeOverflowMergeStrongest(caster *unit, spec SummonSpec, attack float64, maxHP float64) {
	target := s.selectStrongestCompanion(caster.team)
	if target == nil {
		s.executeOverflowShieldHero(caster, spec, maxHP)
		return
	}

	if target.mergeStacks < MaxMergeStacks {
		target.mergeStacks++
		target.base[config.StatAttack] += math.Floor(attack * 0.6)
		target.base[config.StatMaxHP] += math.Floor(maxHP * 0.6)
	}
	healAmount := math.Floor(target.maxHP() * 0.3)
	appliedHeal, _, _, _ := s.applyResourceChange(target, healAmount, 0, 0, 0)

	step := &Step{
		Type:           StepUnitOverflow,
		Round:          s.currentRound,
		ActorTeam:      caster.team,
		ActorUnitTag:   caster.tag,
		TargetTeam:     target.team,
		TargetUnitTag:  target.tag,
		SummonTag:      spec.SummonTag,
		OverflowPolicy: OverflowMergeStrongest,
		MergeStacks:    target.mergeStacks,
		Heal:           appliedHeal,
		TargetSnapshot: target.snapshot(),
	}
	if appliedHeal > 0 {
		step.Outcomes = append(step.Outcomes, s.buildBaseOutcome(caster, target, appliedHeal, 0, 0))
	}
	s.appendStep(step)
}

//executeOverflowShieldHero执行护主灵盾：把80%待召唤物最大生命转为主角护盾并予本回合防御+10%。
func (s *sim) executeOverflowShieldHero(caster *unit, spec SummonSpec, maxHP float64) {
	hero := s.heroOf(caster.team)
	if hero == nil || !hero.alive() {
		return
	}
	shieldGain := math.Max(1, math.Floor(maxHP*0.8))
	_, appliedShield, _, _ := s.applyResourceChange(hero, 0, shieldGain, 0, 0)
	defBuffSpec := config.AtomicEffect{
		EffectType:    "ApplyStatBuff",
		BuffID:        OverflowShieldDefenseBuffID,
		StatTag:       "Battle.Stat.Defense",
		ModifierOp:    "AddPercentBps",
		Magnitude:     OverflowShieldDefenseBps,
		Duration:      1,
		TickTiming:    "RoundStart",
		MaxStacks:     5,
		RefreshPolicy: "StackAndRefresh",
	}
	appliedBuff, ok := s.applyTurnEffect(caster, hero, defBuffSpec, 0)

	step := &Step{
		Type:           StepUnitOverflow,
		Round:          s.currentRound,
		ActorTeam:      caster.team,
		ActorUnitTag:   caster.tag,
		TargetTeam:     hero.team,
		TargetUnitTag:  hero.tag,
		SummonTag:      spec.SummonTag,
		OverflowPolicy: OverflowShieldHero,
		TargetSnapshot: hero.snapshot(),
	}
	outcome := s.buildBaseOutcome(caster, hero, 0, appliedShield, 0)
	if ok && appliedBuff != nil {
		outcome.Buffs = append(outcome.Buffs, *appliedBuff)
	}
	step.Outcomes = append(step.Outcomes, outcome)
	s.appendStep(step)
}

//executeOverflowExplodeEnemy执行溢灵爆破：按召唤物TargetPolicy造成120%攻击直伤并触发自身亡语。
func (s *sim) executeOverflowExplodeEnemy(caster *unit, spec SummonSpec, attack float64, defense float64, maxHP float64) {
	policy := spec.TargetPolicy
	if !IsValidTargetPolicy(policy) {
		policy = TargetFrontFirst
	}
	pierceRatio := spec.PierceRatioBps
	if pierceRatio <= 0 {
		pierceRatio = s.rules.DefaultPierceRatioBps
	}
	explodeDamage := math.Max(1, math.Floor(attack*1.2))

	step := s.pushStep(&Step{
		Type:           StepUnitOverflow,
		Round:          s.currentRound,
		ActorTeam:      caster.team,
		ActorUnitTag:   caster.tag,
		SummonTag:      spec.SummonTag,
		OverflowPolicy: OverflowExplodeEnemy,
		TargetPolicy:   policy,
	})

	targets := s.resolveTargets(caster, policy)
	totalDamage := 0.0
	var primaryTarget *unit
	if len(targets) > 0 {
		primaryTarget = targets[0]
		if policy == TargetPierce {
			primary := targets[0]
			var secondary *unit
			if len(targets) >= 2 {
				secondary = targets[1]
			}
			applied := s.applyDirectBurstDamage(caster, primary, explodeDamage, nil)
			totalDamage += applied
			if applied > 0 && !s.ended {
				secondary = s.resolvePierceFallback(caster, primary, secondary)
				if secondary != nil && secondary.alive() {
					pierceDmg := math.Max(1, math.Floor(applied*float64(pierceRatio)/BasisPointScale))
					totalDamage += s.applyDirectBurstDamage(caster, secondary, pierceDmg, nil)
				}
			}
		} else {
			for _, target := range targets {
				if s.ended {
					break
				}
				if target == nil || !target.alive() {
					continue
				}
				totalDamage += s.applyDirectBurstDamage(caster, target, explodeDamage, nil)
			}
		}
	}
	step.Damage = totalDamage
	if primaryTarget != nil {
		step.TargetTeam = primaryTarget.team
		step.TargetUnitTag = primaryTarget.tag
		step.TargetSnapshot = primaryTarget.snapshot()
	}
	s.finalizeActionStep(step, caster)

	//溢灵爆破触发待召唤物自身亡语效果（受MaxChainDepth保护）。
	if !s.ended && (len(spec.DeathEffects) > 0 || spec.DeathSkillTag != "") {
		phantom := &unit{
			tag:           caster.tag,
			team:          caster.team,
			displayName:   spec.DisplayName,
			isSummon:      true,
			summonTag:     spec.SummonTag,
			canBeTargeted: true,
			deathEffects:  spec.DeathEffects,
			deathSkillTag: spec.DeathSkillTag,
		}
		phantom.base[config.StatAttack] = attack
		phantom.base[config.StatDefense] = defense
		phantom.base[config.StatMaxHP] = maxHP
		phantom.base[config.StatSpeed] = math.Max(1, spec.BaseSpeed)
		s.executeDeathrattleEffects(phantom, spec.DeathEffects, spec.DeathSkillTag)
	}
}

//applyDirectBurstDamage把一段固定/直伤落地到目标并写入当前归属步骤的Outcome。
func (s *sim) applyDirectBurstDamage(attacker *unit, target *unit, amount float64, sourceFlags []string) float64 {
	if attacker == nil || target == nil || !target.alive() || !target.canBeTargeted || amount <= 0 {
		return 0
	}
	hpLoss, absorbed := s.applyIncomingDamage(target, amount)
	damage := hpLoss + absorbed
	if hpLoss > 0 && target.alive() {
		s.chargeTargetEnergy(target, hpLoss)
	}
	outcome := s.buildBaseOutcome(attacker, target, 0, 0, 0)
	outcome.Hit = true
	outcome.Damage = damage
	outcome.ShieldAbsorbed = absorbed
	outcome.HPLoss = hpLoss
	if len(sourceFlags) > 0 {
		outcome.SourceFlags = append([]string(nil), sourceFlags...)
	}
	s.addOutcome(outcome)
	return damage
}

//selectSacrificeTarget按指定策略选择己方待献祭存活从属，绝不选择主角。
func (s *sim) selectSacrificeTarget(team Team, selector SacrificeSelector) *unit {
	candidates := s.livingStack(team)
	if !s.rules.EnablePhase2Stack {
		candidates = s.livingAllies(team)
	}
	companions := make([]*unit, 0, len(candidates))
	for _, member := range candidates {
		if member != nil && member.alive() && !member.isHero {
			companions = append(companions, member)
		}
	}
	if len(companions) == 0 {
		return nil
	}
	switch selector {
	case SacrificeBackCompanion:
		return companions[len(companions)-1]
	case SacrificeLowestHpCompanion:
		best := companions[0]
		for _, cand := range companions[1:] {
			if cand.hp < best.hp || (cand.hp == best.hp && cand.slotID < best.slotID) {
				best = cand
			}
		}
		return best
	case SacrificeWeakestCompanion:
		best := companions[0]
		for _, cand := range companions[1:] {
			candAtk := cand.stat(config.StatAttack)
			bestAtk := best.stat(config.StatAttack)
			if candAtk < bestAtk || (candAtk == bestAtk && cand.maxHP() < best.maxHP()) {
				best = cand
			}
		}
		return best
	default:
		return companions[0]
	}
}

//executeSacrificeUnit执行献祭原子效果：献祭己方从属触发其亡语并结算收益。
func (s *sim) executeSacrificeUnit(caster *unit, spec SacrificeSpec) {
	if caster == nil || s.ended {
		return
	}
	if !s.enterChain() {
		return
	}
	defer s.leaveChain()

	target := s.selectSacrificeTarget(caster.team, spec.Selector)
	if target == nil {
		return
	}
	sacMaxHP := target.maxHP()
	s.setHP(target, 0)
	if s.ended {
		return
	}

	hero := s.heroOf(caster.team)
	if hero != nil && hero.alive() {
		if spec.HealHeroPctBps > 0 {
			healBase := math.Floor(sacMaxHP * float64(spec.HealHeroPctBps) / BasisPointScale)
			healBonus := 1.0 + caster.stat(config.StatHealBonus)/BasisPointScale
			appliedHeal, _, _, _ := s.applyResourceChange(hero, healBase*math.Max(MinimumMultiplier, healBonus), 0, 0, 0)
			s.addResourceOutcome(caster, hero, appliedHeal, 0, 0)
		}
		if spec.ShieldHeroPctBps > 0 {
			shieldGain := math.Floor(sacMaxHP * float64(spec.ShieldHeroPctBps) / BasisPointScale)
			_, appliedShield, _, _ := s.applyResourceChange(hero, 0, shieldGain, 0, 0)
			s.addResourceOutcome(caster, hero, 0, appliedShield, 0)
		}
		if spec.EnergyGain != 0 {
			_, _, appliedEnergy, _ := s.applyResourceChange(hero, 0, 0, spec.EnergyGain, 0)
			s.addResourceOutcome(caster, hero, 0, 0, appliedEnergy)
		}
	}
	if spec.DamageEnemyPctBps > 0 && !s.ended {
		policy := spec.TargetPolicy
		if !IsValidTargetPolicy(policy) {
			policy = TargetFrontFirst
		}
		burst := math.Max(1, math.Floor(sacMaxHP*float64(spec.DamageEnemyPctBps)/BasisPointScale))
		targets := s.resolveTargets(caster, policy)
		for _, enemy := range targets {
			if s.ended {
				break
			}
			s.applyDirectBurstDamage(caster, enemy, burst, nil)
		}
	}
}

//triggerLianKuiExplosion结算炼傀魔尊Phase 2效果：己方从属阵亡或溢出时全屏造成30%最大生命伤害并为主角回能1500。
func (s *sim) triggerLianKuiExplosion(hero *unit, sourceTag string, unitMaxHP float64) {
	if hero == nil || !hero.alive() || s.ended || unitMaxHP <= 0 {
		return
	}
	if !s.enterChain() {
		return
	}
	defer s.leaveChain()

	damage := math.Max(1, math.Floor(unitMaxHP*hero.derived.Meta.LianKuiExplodeHpRatioBps/BasisPointScale))
	step := s.pushStep(&Step{
		Type:         StepAction,
		Round:        s.currentRound,
		ActorTeam:    hero.team,
		ActorUnitTag: hero.tag,
		SkillTag:     TagDaoBodyLianKuiExplode,
		IsPassive:    true,
		TargetPolicy: TargetSweepAll,
		SummonTag:    sourceTag,
	})
	enemies := s.resolveTargets(hero, TargetSweepAll)
	for _, enemy := range enemies {
		if s.ended {
			break
		}
		s.applyDirectBurstDamage(hero, enemy, damage, nil)
	}
	if !s.ended && hero.alive() && hero.derived.Meta.LianKuiExplodeEnergyGain > 0 {
		_, _, appliedEnergy, _ := s.applyResourceChange(hero, 0, 0, hero.derived.Meta.LianKuiExplodeEnergyGain, 0)
		s.addResourceOutcome(hero, hero, 0, 0, appliedEnergy)
	}
	s.finalizeActionStep(step, hero)
}

//executeDeathrattleEffects执行亡语原子效果列表或指定亡语技能（允许已阵亡单位执行）。
func (s *sim) executeDeathrattleEffects(owner *unit, effects []AtomicEffectSpec, skillTag string) {
	if owner == nil || s.ended {
		return
	}
	if !s.enterChain() {
		return
	}
	defer s.leaveChain()

	prev := s.allowDeadCaster
	s.allowDeadCaster = true
	defer func() { s.allowDeadCaster = prev }()

	var resolvedEffects []AtomicEffectSpec
	stepSkillTag := TagEventOnSelfDied
	defaultPolicy := TargetPolicy("")
	defaultPierce := 0
	if skillTag != "" {
		stepSkillTag = skillTag
		if spec := s.resolveSkillSpec(skillTag); spec != nil {
			resolvedEffects = append(resolvedEffects, spec.AtomicEffects...)
			defaultPolicy = spec.TargetPolicy
			defaultPierce = spec.PierceRatioBps
		}
	}
	if len(effects) > 0 {
		resolvedEffects = append(resolvedEffects, effects...)
	}
	if len(resolvedEffects) == 0 {
		return
	}

	step := s.pushStep(&Step{
		Type:         StepAction,
		Round:        s.currentRound,
		ActorTeam:    owner.team,
		ActorUnitTag: owner.tag,
		SkillTag:     stepSkillTag,
		IsPassive:    true,
		TargetPolicy: defaultPolicy,
	})
	primaryTarget := s.resolveTarget(owner, true, false)
	for _, effectSpec := range resolvedEffects {
		if s.ended {
			break
		}
		if effectSpec.TargetPolicy == "" && defaultPolicy != "" {
			effectSpec.TargetPolicy = defaultPolicy
		}
		if effectSpec.PierceRatioBps <= 0 && defaultPierce > 0 {
			effectSpec.PierceRatioBps = defaultPierce
		}
		s.executeAtomicEffectSpec(owner, primaryTarget, effectSpec, stepSkillTag)
	}
	s.finalizeActionStep(step, owner)
}

//fromConfigAtomicEffect把共享配置表的AtomicEffect转换为战斗核AtomicEffectSpec。
func fromConfigAtomicEffect(effect config.AtomicEffect) AtomicEffectSpec {
	return AtomicEffectSpec{
		EffectType:                effect.EffectType,
		AffectEnemySide:           effect.AffectEnemySide,
		ScaleStat:                 effect.ScaleStat,
		MultiplierBps:             effect.MultiplierBps,
		LostHpRatioBonusBps:       effect.LostHpRatioBonusBps,
		FlatValue:                 effect.FlatValue,
		ChanceBps:                 effect.ChanceBps,
		CanCrit:                   effect.CanCrit,
		IgnoreDodge:               effect.IgnoreDodge,
		IsPetDamage:               effect.IsPetDamage,
		BuffID:                    effect.BuffID,
		StatTag:                   effect.StatTag,
		StateTag:                  effect.StateTag,
		ModifierOp:                effect.ModifierOp,
		Magnitude:                 effect.Magnitude,
		Duration:                  effect.Duration,
		TickTiming:                effect.TickTiming,
		MaxStacks:                 effect.MaxStacks,
		RefreshPolicy:             effect.RefreshPolicy,
		ExtendDurationIfPresent:   effect.ExtendDurationIfPresent,
		DotKind:                   effect.DotKind,
		Condition:                 effect.Condition,
		ConditionTag:              effect.ConditionTag,
		ConditionThresholdPercent: effect.ConditionThresholdPercent,
		ConditionalBonusBps:       effect.ConditionalBonusBps,
		ExtraActionTag:            effect.ExtraActionTag,
		ProcChanceBps:             effect.ProcChanceBps,
	}
}

//toConfigAtomicEffect把战斗核AtomicEffectSpec投影为回合制Buff所需的config.AtomicEffect。
func toConfigAtomicEffect(spec AtomicEffectSpec) config.AtomicEffect {
	return config.AtomicEffect{
		EffectType:                spec.EffectType,
		AffectEnemySide:           spec.AffectEnemySide,
		ScaleStat:                 spec.ScaleStat,
		MultiplierBps:             spec.MultiplierBps,
		LostHpRatioBonusBps:       spec.LostHpRatioBonusBps,
		FlatValue:                 spec.FlatValue,
		ChanceBps:                 spec.ChanceBps,
		CanCrit:                   spec.CanCrit,
		IgnoreDodge:               spec.IgnoreDodge,
		IsPetDamage:               spec.IsPetDamage,
		BuffID:                    spec.BuffID,
		StatTag:                   spec.StatTag,
		StateTag:                  spec.StateTag,
		ModifierOp:                spec.ModifierOp,
		Magnitude:                 spec.Magnitude,
		Duration:                  spec.Duration,
		TickTiming:                spec.TickTiming,
		MaxStacks:                 spec.MaxStacks,
		RefreshPolicy:             spec.RefreshPolicy,
		ExtendDurationIfPresent:   spec.ExtendDurationIfPresent,
		DotKind:                   spec.DotKind,
		Condition:                 spec.Condition,
		ConditionTag:              spec.ConditionTag,
		ConditionThresholdPercent: spec.ConditionThresholdPercent,
		ConditionalBonusBps:       spec.ConditionalBonusBps,
		ExtraActionTag:            spec.ExtraActionTag,
		ProcChanceBps:             spec.ProcChanceBps,
	}
}

//resolveSkillSpec优先查找请求注入的CustomSkills，再回退到共享配置表SkillRow。
func (s *sim) resolveSkillSpec(skillTag string) *SkillSpec {
	if skillTag == "" {
		return nil
	}
	if s.customSkills != nil {
		if spec, ok := s.customSkills[skillTag]; ok && spec != nil {
			return spec
		}
	}
	if s.cfg != nil {
		if row := s.cfg.FindSkill(skillTag); row != nil {
			effects := make([]AtomicEffectSpec, 0, len(row.AtomicEffects))
			for _, eff := range row.AtomicEffects {
				effects = append(effects, fromConfigAtomicEffect(eff))
			}
			return &SkillSpec{
				SkillTag:            row.SkillTag,
				Category:            row.Category,
				TriggerTiming:       row.TriggerTiming,
				EnergyCost:          row.EnergyCost,
				CooldownRounds:      row.CooldownRounds,
				MaxTriggerCount:     row.MaxTriggerCount,
				AnimationSlot:       row.AnimationSlot,
				DamageMultiplierBps: row.DamageMultiplierBps,
				CastEffectTag:       row.CastEffectTag,
				ProjectileEffectTag: row.ProjectileEffectTag,
				HitEffectTag:        row.HitEffectTag,
				AtomicEffects:       effects,
			}
		}
	}
	return nil
}

//resolveEffectiveTargetPolicy按原子效果 > 技能规格 > 请求技能覆盖 > 绝影大招斩首 > 单位默认 > FrontFirst解析寻靶策略。
func (s *sim) resolveEffectiveTargetPolicy(caster *unit, skillTag string, explicit TargetPolicy) (TargetPolicy, bool) {
	if IsValidTargetPolicy(explicit) {
		return explicit, true
	}
	if skillTag != "" {
		if s.customSkills != nil {
			if spec, ok := s.customSkills[skillTag]; ok && spec != nil && IsValidTargetPolicy(spec.TargetPolicy) {
				return spec.TargetPolicy, true
			}
		}
		if s.skillTargetPolicies != nil {
			if override, ok := s.skillTargetPolicies[skillTag]; ok && IsValidTargetPolicy(override) {
				return override, true
			}
		}
		if s.rules.EnablePhase2Stack && caster != nil && caster.isHero && isSkillTag(skillTag) && caster.derived.Meta.UltLockHero {
			return TargetLockHero, true
		}
	}
	if caster != nil && IsValidTargetPolicy(caster.targetPolicy) {
		return caster.targetPolicy, true
	}
	return TargetFrontFirst, false
}

//resolveEffectivePierceRatioBps解析穿透伤害比例（默认5000 bps = 50%）。
func (s *sim) resolveEffectivePierceRatioBps(caster *unit, skillTag string, explicit int) int {
	if explicit > 0 {
		return explicit
	}
	if skillTag != "" && s.customSkills != nil {
		if spec, ok := s.customSkills[skillTag]; ok && spec != nil && spec.PierceRatioBps > 0 {
			return spec.PierceRatioBps
		}
	}
	if caster != nil && caster.pierceRatioBps > 0 {
		return caster.pierceRatioBps
	}
	if s.rules.DefaultPierceRatioBps > 0 {
		return s.rules.DefaultPierceRatioBps
	}
	return DefaultPierceRatioBps
}

//resolvePierceFallback在原Pos 1不存在或已阵亡时，回退至敌方主角（保证不重复波及同一主目标）。
func (s *sim) resolvePierceFallback(caster *unit, primary *unit, secondary *unit) *unit {
	if secondary != nil && secondary.alive() && secondary != primary {
		return secondary
	}
	if caster == nil {
		return nil
	}
	enemyHero := s.heroOf(oppositeTeam(caster.team))
	if enemyHero != nil && enemyHero.alive() && enemyHero.canBeTargeted && enemyHero != primary {
		return enemyHero
	}
	return nil
}
