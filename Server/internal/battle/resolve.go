package battle

import (
	"fmt"
	"math"
	"sync"

	"cleansofttissue/server/internal/config"
)

// hitResult表示单段命中的判定结论
type hitResult struct {
	hit            bool
	crit           bool
	dodged         bool
	stunned        bool
	damage         float64
	shieldAbsorbed float64
	hpLoss         float64
	heal           float64
}

// computeDamage按平滑乘法防御公式计算单段伤害
func (s *sim) computeDamage(attacker *unit, target *unit, multiplierBps float64, crit bool, isPetDamage bool, attackOverride float64) float64 {
	attack := attacker.stat(config.StatAttack)
	if attackOverride > 0 {
		attack = attackOverride
	}
	defense := target.stat(config.StatDefense)
	multiplier := math.Max(1.0, multiplierBps)
	damage := attack * (multiplier / BasisPointScale) * (DamageConstantK / (DamageConstantK + math.Max(0, defense)))

	if crit {
		critBps := math.Max(10000.0, BaseCritDamageBps+attacker.stat(config.StatCritDamageBonus)-target.stat(config.StatCritDamageReduction))
		damage *= critBps / BasisPointScale
	}

	damage *= math.Max(MinimumMultiplier, 1.0+attacker.stat(config.StatFinalDamageBonus)/BasisPointScale)
	damage *= math.Max(MinimumMultiplier, 1.0-target.stat(config.StatFinalDamageReduction)/BasisPointScale)

	if isPetDamage {
		petBps := attacker.stat(config.StatPetDamageBonus) - target.stat(config.StatPetDamageReduction)
		damage *= math.Max(MinimumMultiplier, 1.0+petBps/BasisPointScale)
	}
	return math.Max(1, math.Floor(damage))
}

// resolveLifeSteal按吸血与治疗加成计算吸血治疗量
func (s *sim) resolveLifeSteal(attacker *unit, target *unit, hpLoss float64) float64 {
	if hpLoss <= 0 {
		return 0
	}
	netBps := clamp(attacker.stat(config.StatLifeSteal)-target.stat(config.StatAntiLifeSteal), 0, BasisPointScale)
	if netBps <= 0 {
		return 0
	}
	healBonus := 1.0 + attacker.stat(config.StatHealBonus)/BasisPointScale
	return hpLoss * (netBps / BasisPointScale) * math.Max(MinimumMultiplier, healBonus)
}

// resolveHit执行一次单段命中判定，落地伤害，吸血，击晕与战斗事件
func (s *sim) resolveHit(attacker *unit, target *unit, skillTag string, multiplierBps float64, canCrit bool, ignoreDodge bool, isPetDamage bool, attackOverride float64, extraFlags []string) hitResult {
	result := hitResult{}
	if attacker == nil || target == nil || !attacker.alive() || !target.alive() || target.isPet {
		return result
	}

	//暴击优先于闪避：暴击成立时必定命中，未暴击才进入闪避判定
	critChance := roundToInt(clamp(attacker.stat(config.StatCrit)-target.stat(config.StatAntiCrit), 0, BasisPointScale))
	result.crit = canCrit && s.rng.rollBps(critChance)
	if !result.crit && !ignoreDodge {
		dodgeChance := roundToInt(clamp(target.stat(config.StatDodge)-attacker.stat(config.StatAntiDodge), 0, BasisPointScale))
		result.dodged = s.rng.rollBps(dodgeChance)
	}

	var row *config.SkillRow
	if skillTag != "" {
		row = s.cfg.FindSkill(skillTag)
	}

	if !result.dodged {
		damage := s.computeDamage(attacker, target, multiplierBps, result.crit, isPetDamage, attackOverride)
		hpLoss, absorbed := s.applyIncomingDamage(target, damage)
		result.shieldAbsorbed = absorbed
		result.hpLoss = hpLoss
		result.damage = hpLoss + absorbed
		result.hit = true
	}
	s.lastHitLanded = result.hit

	if result.hit && result.hpLoss > 0 && attacker.alive() {
		healAmount := s.resolveLifeSteal(attacker, target, result.hpLoss)
		if healAmount > 0 {
			appliedHeal, _, _, _ := s.applyResourceChange(attacker, healAmount, 0, 0, 0)
			result.heal = appliedHeal
		}
	}

	if result.hit && target.alive() {
		result.stunned = s.tryApplyStun(attacker, target)
	}

	s.emitHitOutcome(attacker, target, skillTag, row, result, isPetDamage, extraFlags)

	if result.hit {
		if result.crit {
			s.sendEvent(attacker, TagEventOnCrit)
		} else {
			s.sendEvent(attacker, TagEventOnHit)
		}
		s.sendEvent(target, TagEventOnDamaged)
	} else if result.dodged {
		s.sendEvent(target, TagEventOnDodge)
	}
	return result
}

// emitHitOutcome把单段命中结论写入当前行动步骤的结算列表
func (s *sim) emitHitOutcome(attacker *unit, target *unit, skillTag string, row *config.SkillRow, result hitResult, isPetDamage bool, extraFlags []string) {
	flags := make([]string, 0, 4)
	flags = append(flags, extraFlags...)
	if skillTag != "" && isCounterTag(skillTag) {
		flags = append(flags, TagCueFlagCounter)
	}
	if isPetDamage {
		flags = append(flags, TagCueFlagPet)
	}
	if result.crit {
		flags = append(flags, TagCueFlagCrit)
	}

	outcome := Outcome{
		TargetTeam:        target.team,
		TargetUnitTag:     target.tag,
		Hit:               result.hit,
		Crit:              result.crit,
		Dodged:            result.dodged,
		Stunned:           result.stunned,
		Damage:            result.damage,
		ShieldAbsorbed:    result.shieldAbsorbed,
		HPLoss:            result.hpLoss,
		Heal:              result.heal,
		SourceFlags:       flags,
		ActorHPAfter:      attacker.hp,
		ActorShieldAfter:  attacker.shield,
		ActorEnergyAfter:  attacker.energy,
		TargetHPAfter:     target.hp,
		TargetShieldAfter: target.shield,
		TargetEnergyAfter: target.energy,
		TargetStates:      target.states(),
		ActorSnapshot:     attacker.snapshot(),
		TargetSnapshot:    target.snapshot(),
	}
	if row != nil {
		outcome.ProjectileEffectTag = row.ProjectileEffectTag
		outcome.HitEffectTag = row.HitEffectTag
	}
	if result.stunned {
		outcome.Buffs = append(outcome.Buffs, AppliedBuff{
			BuffID:   StunBuffID,
			StateTag: TagStateStunned,
			Stacks:   1,
			Duration: StunBuffDuration,
		})
	}
	s.addOutcome(outcome)
}

// tryApplyStun按击晕概率向目标施加一次出手时机的眩晕状态
func (s *sim) tryApplyStun(attacker *unit, target *unit) bool {
	if !target.alive() {
		return false
	}
	stunBps := roundToInt(clamp(attacker.stat(config.StatStun)-target.stat(config.StatAntiStun), 0, BasisPointScale))
	if !s.rng.rollBps(stunBps) {
		return false
	}
	stunSpec := config.AtomicEffect{
		EffectType:    "ApplyControl",
		BuffID:        StunBuffID,
		StateTag:      TagStateStunned,
		Duration:      StunBuffDuration,
		TickTiming:    "OwnerAction",
		MaxStacks:     1,
		RefreshPolicy: "RefreshDuration",
	}
	applied, ok := s.applyTurnEffect(attacker, target, stunSpec, 0)
	return ok && applied != nil
}

// applyIncomingDamage按先扣护盾再扣生命的顺序落地一次伤害入口
func (s *sim) applyIncomingDamage(target *unit, amount float64) (float64, float64) {
	if amount <= 0 {
		return 0, 0
	}
	absorbed := math.Min(target.shield, amount)
	if absorbed > 0 {
		target.shield = math.Max(0, target.shield-absorbed)
	}
	hpLoss := math.Min(math.Max(0, target.hp), amount-absorbed)
	newHP := math.Max(0, target.hp-hpLoss)
	s.setHP(target, newHP)
	return hpLoss, absorbed
}

// setHP写入生命值并触发死亡与血线被动
func (s *sim) setHP(target *unit, newValue float64) {
	oldHP := target.hp
	maxHP := target.maxHP()
	if maxHP > 0 {
		newValue = clamp(newValue, 0, maxHP)
	} else {
		newValue = math.Max(0, newValue)
	}
	target.hp = newValue
	if !target.deathBroadcast && oldHP > 0 && newValue <= 0 {
		target.deathBroadcast = true
		s.onUnitDied(target)
	}
	s.checkHpThresholdPassives(target)
}

// onUnitDied在单位首次死亡时为死亡技能插入立即行动
func (s *sim) onUnitDied(dead *unit) {
	if deathSkill := dead.deathSkill(); deathSkill != nil {
		s.queueImmediate(dead, deathSkill.tag)
	}
}

// checkHpThresholdPassives在生命值变化后触发血线被动
func (s *sim) checkHpThresholdPassives(target *unit) {
	if target.hp <= 0 {
		return
	}
	for _, instance := range target.skills {
		if instance.category != "PassiveTrigger" || instance.row == nil {
			continue
		}
		if instance.row.TriggerTiming != "OnHpBelowThreshold" {
			continue
		}
		if target.hpRatioRaw() < instance.hpThreshold {
			s.triggerPassive(instance)
		}
	}
}

// applyResourceChange按治疗，护盾，能量与固定伤害的顺序一次性落地资源变化
func (s *sim) applyResourceChange(target *unit, heal float64, shieldGain float64, energyDelta float64, flatDamage float64) (float64, float64, float64, float64) {
	appliedHeal := 0.0
	appliedShield := 0.0
	appliedEnergy := 0.0
	appliedDamage := 0.0
	if target == nil {
		return appliedHeal, appliedShield, appliedEnergy, appliedDamage
	}

	if heal > 0 {
		oldHP := target.hp
		newHP := oldHP + heal
		maxHP := target.maxHP()
		if maxHP > 0 {
			newHP = math.Min(newHP, maxHP)
		}
		s.setHP(target, newHP)
		appliedHeal = target.hp - oldHP
	}

	if shieldGain > 0 {
		target.shield = math.Max(0, target.shield+shieldGain)
		appliedShield = shieldGain
	}

	if energyDelta != 0 {
		oldEnergy := target.energy
		newEnergy := clamp(oldEnergy+energyDelta, 0, target.maxEnergy)
		target.energy = newEnergy
		appliedEnergy = newEnergy - oldEnergy
		if newEnergy >= oldEnergy {
			s.tryQueueUltForUnit(target)
		}
	}

	if flatDamage > 0 {
		hpLoss, absorbed := s.applyIncomingDamage(target, flatDamage)
		appliedDamage = hpLoss + absorbed
	}
	return appliedHeal, appliedShield, appliedEnergy, appliedDamage
}

// applyTurnEffect按配置规格施加或刷新一个回合制Buff
func (s *sim) applyTurnEffect(caster *unit, target *unit, spec config.AtomicEffect, dotSnapshot float64) (*AppliedBuff, bool) {
	if target == nil {
		return nil, false
	}

	buffID := spec.BuffID
	if buffID == 0 {
		buffID = effectTypeOrdinal(spec.EffectType)
		if buffID < 1 {
			buffID = 1
		}
	}
	maxStacks := spec.MaxStacks
	if maxStacks < 1 {
		maxStacks = 1
	}

	hasStat := spec.EffectType == "ApplyStatBuff" && spec.StatTag != ""
	statKind := config.StatAttack
	if hasStat {
		resolvedKind, ok := config.ResolveStatKind(spec.StatTag)
		if ok {
			statKind = resolvedKind
		} else {
			hasStat = false
		}
	}

	perStackMagnitude := 0.0
	if hasStat {
		if spec.ModifierOp == "AddFlat" {
			perStackMagnitude = spec.Magnitude
		} else {
			perStackMagnitude = target.base[statKind] * spec.Magnitude / BasisPointScale
		}
	}

	phase := phaseRoundStart
	if spec.TickTiming == "OwnerAction" {
		phase = phaseOwnerAction
	}
	durationTurns := 0
	if spec.Duration > 0 && spec.Duration < PermanentBuffDuration {
		durationTurns = spec.Duration
	}
	ignoreIfPresent := spec.RefreshPolicy == "IgnoreIfPresent"
	extendIfPresent := spec.ExtendDurationIfPresent
	refreshDuration := !ignoreIfPresent && !extendIfPresent
	isDot := spec.EffectType == "ApplyDot" && dotSnapshot > 0

	statKey := -1
	if hasStat {
		statKey = int(statKind)
	}
	defKey := fmt.Sprintf("%d|%d|%s|%d", buffID, statKey, spec.StateTag, maxStacks)

	if existing := s.findMatchingBuff(target, defKey, spec.StateTag); existing != nil {
		if ignoreIfPresent {
			described := describeBuff(existing)
			return &described, true
		}
		if existing.stacks < existing.maxStacks {
			existing.stacks++
		}
		if hasStat {
			existing.perStackMagnitude = perStackMagnitude
			existing.modifierOp = spec.ModifierOp
			existing.rawMagnitude = spec.Magnitude
		}
		if durationTurns > 0 {
			if extendIfPresent {
				baseRemaining := existing.remaining
				if baseRemaining < 0 {
					baseRemaining = 0
				}
				existing.remaining = baseRemaining + durationTurns
			} else if refreshDuration {
				existing.remaining = durationTurns
			}
		}
		if isDot {
			existing.isDot = true
			existing.dotKind = spec.DotKind
			existing.dotAmount = dotSnapshot
		}
		described := describeBuff(existing)
		return &described, true
	}

	target.nextBuffHandle++
	entry := &buffEntry{
		handle:            target.nextBuffHandle,
		buffID:            buffID,
		hasStat:           hasStat,
		statKind:          statKind,
		modifierOp:        spec.ModifierOp,
		rawMagnitude:      spec.Magnitude,
		perStackMagnitude: perStackMagnitude,
		stateTag:          spec.StateTag,
		maxStacks:         maxStacks,
		stacks:            1,
		remaining:         durationTurns,
		phase:             phase,
		isDot:             isDot,
		dotKind:           spec.DotKind,
		dotAmount:         dotSnapshot,
		defKey:            defKey,
	}
	target.buffs = append(target.buffs, entry)
	described := describeBuff(entry)
	return &described, true
}

// findMatchingBuff按授予的状态标签或相同Buff定义查找已存在的条目
func (s *sim) findMatchingBuff(target *unit, defKey string, stateTag string) *buffEntry {
	for _, entry := range target.buffs {
		if stateTag != "" && entry.stateTag == stateTag {
			return entry
		}
		if entry.defKey == defKey {
			return entry
		}
	}
	return nil
}

// describeBuff导出Buff条目的战报描述
func describeBuff(entry *buffEntry) AppliedBuff {
	described := AppliedBuff{
		BuffID:   entry.buffID,
		StateTag: entry.stateTag,
		Stacks:   entry.stacks,
		Duration: entry.remaining,
	}
	if entry.hasStat {
		described.StatTag = statTagName(entry.statKind)
		described.ModifierOp = entry.modifierOp
		described.Magnitude = entry.rawMagnitude
	}
	return described
}

// statTagName按面板属性下标还原属性标签
func statTagName(kind config.StatKind) string {
	for tag, mapped := range statTagLookup() {
		if mapped == kind {
			return tag
		}
	}
	return ""
}

// statTagLookup线程安全懒初始化属性标签到下标的只读映射
func statTagLookup() map[string]config.StatKind {
	statTagLookupOnce.Do(func() {
		lookup := make(map[string]config.StatKind)
		for _, tag := range config.StatTagNames() {
			if kind, ok := config.ResolveStatKind(tag); ok {
				lookup[tag] = kind
			}
		}
		cachedStatTagLookup = lookup
	})
	return cachedStatTagLookup
}

// cachedStatTagLookup缓存属性标签只读映射，通过sync.Once保证并发安全
var (
	statTagLookupOnce   sync.Once
	cachedStatTagLookup map[string]config.StatKind
)

// advanceTurnEffects推进指定时机下的全部回合制Buff，先执行周期效果再统一扣减寿命
func (s *sim) advanceTurnEffects(target *unit, phase tickPhase) {
	if target == nil {
		return
	}
	handles := make([]int, 0, len(target.buffs))
	for _, entry := range target.buffs {
		if entry.phase == phase {
			handles = append(handles, entry.handle)
		}
	}

	expired := make([]int, 0, 4)
	for _, handle := range handles {
		entry := target.findBuffByHandle(handle)
		if entry == nil {
			continue
		}
		if entry.isDot && entry.dotAmount > 0 {
			step := s.pushStep(&Step{
				Type:          StepDotTick,
				Round:         s.currentRound,
				TargetTeam:    target.team,
				TargetUnitTag: target.tag,
				BuffID:        entry.buffID,
			})
			stackCount := entry.stacks
			if stackCount < 1 {
				stackCount = 1
			}
			totalDamage := 0.0
			totalHeal := 0.0
			for stackIndex := 0; stackIndex < stackCount; stackIndex++ {
				if entry.dotKind == "Heal" {
					appliedHeal, _, _, _ := s.applyResourceChange(target, entry.dotAmount, 0, 0, 0)
					totalHeal += appliedHeal
				} else {
					_, _, _, appliedDamage := s.applyResourceChange(target, 0, 0, 0, entry.dotAmount)
					totalDamage += appliedDamage
				}
			}
			step.Damage = totalDamage
			step.Heal = totalHeal
			step.TargetSnapshot = target.snapshot()
			s.popStep()
		}

		entry = target.findBuffByHandle(handle)
		if entry == nil {
			continue
		}
		if entry.remaining > 0 {
			entry.remaining--
			if entry.remaining <= 0 {
				expired = append(expired, handle)
			}
		}
	}

	for _, handle := range expired {
		s.removeBuffWithStep(target, handle)
	}
}

// consumeTurnEffectByTag按状态标签消耗指定次数的寿命
func (s *sim) consumeTurnEffectByTag(target *unit, tag string, turns int) bool {
	if target == nil || tag == "" || turns <= 0 {
		return false
	}
	consumed := false
	expired := make([]int, 0, 2)
	for _, entry := range target.buffs {
		if entry.stateTag == "" || !tagMatches(entry.stateTag, tag) {
			continue
		}
		consumed = true
		if entry.remaining > 0 {
			entry.remaining -= turns
			if entry.remaining <= 0 {
				expired = append(expired, entry.handle)
			}
		}
	}
	for _, handle := range expired {
		s.removeBuffWithStep(target, handle)
	}
	return consumed
}

// removeBuffWithStep移除Buff并写入一条到期步骤
func (s *sim) removeBuffWithStep(target *unit, handle int) {
	removed := target.removeBuffByHandle(handle)
	if removed == nil {
		return
	}
	s.appendStep(&Step{
		Type:           StepBuffExpired,
		Round:          s.currentRound,
		TargetTeam:     target.team,
		TargetUnitTag:  target.tag,
		BuffID:         removed.buffID,
		TargetSnapshot: target.snapshot(),
	})
}

// executeSkillByTag执行指定技能标签配置的全部原子效果
func (s *sim) executeSkillByTag(caster *unit, skillTag string) {
	if caster == nil || !caster.alive() {
		return
	}
	s.lastHitLanded = false
	row := s.cfg.FindSkill(skillTag)
	primaryTarget := s.resolveTarget(caster, true, false)
	ownerAttack := 0.0
	if caster.isPet {
		if owner := s.resolveTarget(caster, false, false); owner != nil {
			ownerAttack = owner.stat(config.StatAttack)
		}
	}

	if row == nil {
		result := s.resolveHit(caster, primaryTarget, "", BasisPointScale, true, false, caster.isPet, ownerAttack, nil)
		if result.hpLoss > 0 {
			s.chargeTargetEnergy(primaryTarget, result.hpLoss)
		}
		return
	}

	scaleBps := BasisPointScale
	if inst := caster.findSkill(skillTag); inst != nil && inst.scaleBps > 0 {
		scaleBps = inst.scaleBps
	}

	if len(row.AtomicEffects) == 0 {
		scaledMult := float64(row.DamageMultiplierBps) * float64(scaleBps) / float64(BasisPointScale)
		result := s.resolveHit(caster, primaryTarget, row.SkillTag, scaledMult, true, false, caster.isPet, ownerAttack, nil)
		if result.hpLoss > 0 {
			s.chargeTargetEnergy(primaryTarget, result.hpLoss)
		}
		return
	}

	for _, spec := range row.AtomicEffects {
		s.executeAtomicEffect(caster, primaryTarget, scaleAtomicEffect(spec, scaleBps))
	}
}

//scaleAtomicEffect按技能星级万分比缩放原子效果的数值与倍率字段
func scaleAtomicEffect(spec config.AtomicEffect, scaleBps int) config.AtomicEffect {
	if scaleBps <= 0 || scaleBps == BasisPointScale {
		return spec
	}
	factor := float64(scaleBps) / float64(BasisPointScale)
	spec.MultiplierBps = roundToInt(float64(spec.MultiplierBps) * factor)
	spec.LostHpRatioBonusBps = roundToInt(float64(spec.LostHpRatioBonusBps) * factor)
	spec.ConditionalBonusBps = roundToInt(float64(spec.ConditionalBonusBps) * factor)
	spec.FlatValue *= factor
	spec.Magnitude *= factor
	return spec
}

// executeAtomicEffect执行单条原子效果
func (s *sim) executeAtomicEffect(caster *unit, primaryTarget *unit, spec config.AtomicEffect) {
	if caster == nil {
		return
	}
	affected := s.resolveTarget(caster, spec.AffectEnemySide, spec.EffectType == "GrantExtraAction")
	if spec.AffectEnemySide && !spec.IgnoreDodge && primaryTarget != nil {
		affected = primaryTarget
	}
	if affected == nil {
		return
	}

	conditionMet := s.checkCondition(spec, caster, affected)
	if !conditionMet || !s.rng.rollBps(spec.ChanceBps) {
		return
	}

	applyConditionalBonus := spec.Condition != "None" && conditionMet
	scaleValue := s.resolveScaleValue(spec, caster, affected)
	effectiveMultiplier := spec.MultiplierBps
	if applyConditionalBonus {
		effectiveMultiplier += spec.ConditionalBonusBps
	}
	if effectiveMultiplier < 0 {
		effectiveMultiplier = 0
	}
	if spec.LostHpRatioBonusBps != 0 {
		lostRatio := 1 - caster.hpRatio()
		effectiveMultiplier += int(math.Floor(lostRatio * float64(spec.LostHpRatioBonusBps)))
		if effectiveMultiplier < 0 {
			effectiveMultiplier = 0
		}
	}
	scaledAmount := scaleValue * float64(effectiveMultiplier) / BasisPointScale

	ownerAttack := 0.0
	if caster.isPet {
		if owner := s.resolveTarget(caster, false, false); owner != nil {
			ownerAttack = owner.stat(config.StatAttack)
		}
	}

	switch spec.EffectType {
	case "DirectDamage":
		result := s.resolveHit(caster, affected, "", float64(effectiveMultiplier), spec.CanCrit, spec.IgnoreDodge, spec.IsPetDamage, ownerAttack, nil)
		if result.hpLoss > 0 {
			s.chargeTargetEnergy(affected, result.hpLoss)
		}
	case "Heal":
		healBonus := 1.0 + caster.stat(config.StatHealBonus)/BasisPointScale
		appliedHeal, _, _, _ := s.applyResourceChange(affected, scaledAmount*math.Max(MinimumMultiplier, healBonus), 0, 0, 0)
		s.addResourceOutcome(caster, affected, appliedHeal, 0, 0)
	case "AddShield":
		_, appliedShield, _, _ := s.applyResourceChange(affected, 0, scaledAmount, 0, 0)
		s.addResourceOutcome(caster, affected, 0, appliedShield, 0)
	case "ModifyEnergy":
		energyDelta := scaledAmount
		if spec.FlatValue != 0 {
			energyDelta = spec.FlatValue
		}
		_, _, appliedEnergy, _ := s.applyResourceChange(affected, 0, 0, energyDelta, 0)
		s.addResourceOutcome(caster, affected, 0, 0, appliedEnergy)
	case "ApplyStatBuff", "ApplyControl", "ApplyDot":
		dotSnapshot := 0.0
		if spec.EffectType == "ApplyDot" {
			dotSnapshot = scaledAmount
		}
		applied, ok := s.applyTurnEffect(caster, affected, spec, dotSnapshot)
		if ok && applied != nil {
			s.addBuffOutcome(caster, affected, *applied)
		}
	case "GrantExtraAction":
		if spec.ExtraActionTag != "" && affected.findSkill(spec.ExtraActionTag) != nil && s.rng.rollBps(spec.ProcChanceBps) {
			if s.queueImmediate(affected, spec.ExtraActionTag) {
				s.addExtraActionOutcome(caster, affected, spec.ExtraActionTag)
			}
		}
	}
}

// checkCondition检查原子效果的前置条件
func (s *sim) checkCondition(spec config.AtomicEffect, caster *unit, target *unit) bool {
	switch spec.Condition {
	case "TargetHasTag":
		return spec.ConditionTag != "" && target.hasState(spec.ConditionTag)
	case "SelfHpBelowPct":
		return caster.maxHP() > 0 && caster.hpRatioRaw() < spec.ConditionThresholdPercent
	case "TargetHpBelowPct":
		return target.maxHP() > 0 && target.hpRatioRaw() < spec.ConditionThresholdPercent
	case "PreviousHitLanded":
		return s.lastHitLanded
	}
	return true
}

// resolveScaleValue按缩放来源换算效果基数
func (s *sim) resolveScaleValue(spec config.AtomicEffect, caster *unit, target *unit) float64 {
	switch spec.ScaleStat {
	case "Attack":
		return caster.stat(config.StatAttack)
	case "OwnerAttack":
		if owner := s.resolveTarget(caster, false, false); owner != nil {
			return owner.stat(config.StatAttack)
		}
		return caster.stat(config.StatAttack)
	case "TargetMaxHp":
		return target.stat(config.StatMaxHP)
	case "SelfMaxHp":
		return caster.stat(config.StatMaxHP)
	}
	return 1
}

// resolveTarget按单位身份标签解析目标单位
func (s *sim) resolveTarget(caster *unit, affectEnemySide bool, preferPet bool) *unit {
	if caster == nil {
		return nil
	}
	targetTeam := caster.team
	if affectEnemySide {
		targetTeam = oppositeTeam(caster.team)
	}
	if targetTeam == TeamInvalid {
		return nil
	}

	if !affectEnemySide && !preferPet && !caster.isPet {
		return caster
	}

	if preferPet {
		if pet := s.findUnit(targetTeam, petUnitTag(targetTeam)); pet != nil {
			return pet
		}
	}
	if character := s.findUnit(targetTeam, characterUnitTag(targetTeam)); character != nil {
		return character
	}
	for _, candidate := range s.units {
		if candidate.team == targetTeam && !candidate.isPet {
			return candidate
		}
	}
	for _, candidate := range s.units {
		if candidate.team == targetTeam {
			return candidate
		}
	}
	return nil
}

// findUnit按阵营与身份标签精确查找单位
func (s *sim) findUnit(team Team, tag string) *unit {
	if tag == "" {
		return nil
	}
	found, ok := s.unitByTag[tag]
	if !ok || found.team != team {
		return nil
	}
	return found
}

// chargeAttackerEnergy结算攻方普攻充能
func (s *sim) chargeAttackerEnergy(attacker *unit) {
	if attacker == nil || !attacker.alive() {
		return
	}
	gain := math.Min(NormalAttackEnergyGain, math.Max(0, attacker.maxEnergy-attacker.energy))
	if gain > 0 {
		s.applyResourceChange(attacker, 0, 0, gain, 0)
	}
}

// chargeTargetEnergy结算受击方按扣血比例充能
func (s *sim) chargeTargetEnergy(target *unit, hpLoss float64) {
	if target == nil || !target.alive() || hpLoss <= 0 {
		return
	}
	maxHP := target.maxHP()
	if maxHP <= 0 || target.maxEnergy <= 0 {
		return
	}
	ratio := clamp(hpLoss/maxHP, 0, 1)
	gain := math.Min(ratio*target.maxEnergy, MaxDamagedEnergyGain)
	if gain > 0 {
		s.applyResourceChange(target, 0, 0, gain, 0)
	}
}

// resolveRequiredEnergy读取大招释放所需能量门槛
func (s *sim) resolveRequiredEnergy(caster *unit, instance *skillInstance) float64 {
	if instance.row != nil && instance.row.EnergyCost > 0 {
		return float64(instance.row.EnergyCost)
	}
	if caster.maxEnergy > 0 {
		return caster.maxEnergy
	}
	return DefaultMaxEnergy
}

// tryQueueUltForUnit检查能量是否达到门槛并立即插队
func (s *sim) tryQueueUltForUnit(caster *unit) {
	if caster == nil || !caster.alive() {
		return
	}
	for _, instance := range caster.skills {
		if instance.category != "ActiveUlt" {
			continue
		}
		required := s.resolveRequiredEnergy(caster, instance)
		if required > 0 && caster.energy+TimeEpsilon >= required {
			s.queueImmediate(caster, instance.tag)
		}
	}
}

// rollCombo按逐击减半的连击概率掷点
func (s *sim) rollCombo(chanceBps float64) (bool, float64) {
	clamped := clamp(chanceBps, 0, BasisPointScale)
	triggered := s.rng.rollBps(roundToInt(clamped))
	return triggered, clamped * 0.5
}

// rollCounter按反击概率掷点
func (s *sim) rollCounter(attacker *unit, target *unit) bool {
	if target == nil || !target.alive() || target.isPet {
		return false
	}
	chance := roundToInt(clamp(target.stat(config.StatCounter)-attacker.stat(config.StatAntiCounter), 0, BasisPointScale))
	return s.rng.rollBps(chance)
}

// sendEvent向目标单位的全部匹配被动派发一次战斗事件
func (s *sim) sendEvent(target *unit, eventTag string) {
	if target == nil || eventTag == "" {
		return
	}
	for _, instance := range target.skills {
		if instance.category != "PassiveTrigger" {
			continue
		}
		if instance.eventTag != eventTag {
			continue
		}
		s.triggerPassive(instance)
	}
}

// triggerPassive触发一次被动技能并写入一条被动行动步骤
func (s *sim) triggerPassive(instance *skillInstance) {
	owner := instance.owner
	if owner == nil || !owner.alive() || instance.active {
		return
	}
	instance.active = true
	step := s.beginActionStep(owner, instance, false, false, true, "")
	s.executeConfiguredAtomicEffects(owner, instance)
	s.finalizeActionStep(step, owner)
	instance.active = false
}

// executeConfiguredAtomicEffects带触发上限校验地执行技能配置的全部原子效果
func (s *sim) executeConfiguredAtomicEffects(caster *unit, instance *skillInstance) {
	if instance.row != nil && instance.row.MaxTriggerCount > 0 && instance.executed >= instance.row.MaxTriggerCount {
		return
	}
	instance.executed++
	s.executeSkillByTag(caster, instance.tag)
}

// addResourceOutcome写入一条资源变化结算结果
func (s *sim) addResourceOutcome(caster *unit, target *unit, heal float64, shieldGain float64, energyDelta float64) {
	if heal == 0 && shieldGain == 0 && energyDelta == 0 {
		return
	}
	s.addOutcome(s.buildBaseOutcome(caster, target, heal, shieldGain, energyDelta))
}

// addBuffOutcome写入一条Buff施加结算结果
func (s *sim) addBuffOutcome(caster *unit, target *unit, applied AppliedBuff) {
	outcome := s.buildBaseOutcome(caster, target, 0, 0, 0)
	outcome.Buffs = append(outcome.Buffs, applied)
	if applied.StateTag == TagStateStunned {
		outcome.Stunned = true
	}
	s.addOutcome(outcome)
}

// addExtraActionOutcome写入一条追加行动结算结果
func (s *sim) addExtraActionOutcome(caster *unit, target *unit, extraActionTag string) {
	outcome := s.buildBaseOutcome(caster, target, 0, 0, 0)
	outcome.ExtraActionTag = extraActionTag
	s.addOutcome(outcome)
}

// buildBaseOutcome按施法者与目标当前状态构造结算结果骨架
func (s *sim) buildBaseOutcome(caster *unit, target *unit, heal float64, shieldGain float64, energyDelta float64) Outcome {
	return Outcome{
		TargetTeam:        target.team,
		TargetUnitTag:     target.tag,
		Heal:              heal,
		ShieldGain:        shieldGain,
		EnergyDelta:       energyDelta,
		ActorHPAfter:      caster.hp,
		ActorShieldAfter:  caster.shield,
		ActorEnergyAfter:  caster.energy,
		TargetHPAfter:     target.hp,
		TargetShieldAfter: target.shield,
		TargetEnergyAfter: target.energy,
		TargetStates:      target.states(),
		ActorSnapshot:     caster.snapshot(),
		TargetSnapshot:    target.snapshot(),
	}
}
