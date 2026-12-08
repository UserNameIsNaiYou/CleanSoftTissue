package battle

import (
	"fmt"
	"math"
	"sort"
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
		petBonus := attacker.stat(config.StatPetDamageBonus)
		if attacker.isPet || attacker.isSummon {
			if owner := s.heroOf(attacker.team); owner != nil && owner != attacker {
				petBonus += owner.stat(config.StatPetDamageBonus)
			}
		}
		petBps := petBonus - target.stat(config.StatPetDamageReduction)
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
	if attacker == nil || target == nil || (!attacker.alive() && !s.allowDeadCaster) || !target.alive() || !target.canBeTargeted {
		return result
	}

	//暴击优先于闪避：暴击成立时必定命中，未暴击才进入闪避判定
	critChance := roundToInt(clampRateBps(attacker.stat(config.StatCrit) - target.stat(config.StatAntiCrit)))
	result.crit = canCrit && s.rng.rollBps(critChance)
	if !result.crit && !ignoreDodge {
		dodgeChance := roundToInt(clampRateBps(target.stat(config.StatDodge) - attacker.stat(config.StatAntiDodge)))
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
	stunBps := roundToInt(clampStunBps(attacker.stat(config.StatStun) - target.stat(config.StatAntiStun)))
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

	//炼傀魔尊：单次掉血超过最大生命10%时额外回能。
	if hpLoss > 0 && target.alive() {
		if gain := target.derived.Meta.BigHitEnergyGain; gain > 0 {
			if maxHP := target.maxHP(); maxHP > 0 && hpLoss > maxHP*0.1 {
				s.applyResourceChange(target, 0, 0, gain, 0)
			}
		}
	}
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

// onUnitDied在单位首次死亡时分流处理：主角走终局流程，从属非致命退场。
func (s *sim) onUnitDied(dead *unit) {
	if dead == nil {
		return
	}
	if !dead.isHero {
		s.onCompanionDied(dead)
		return
	}
	if deathSkill := dead.deathSkill(); deathSkill != nil {
		s.queueImmediate(dead, deathSkill.tag)
		return
	}
	//没有死亡技能的主角也必须立刻结算，避免归零后战斗继续推进。
	s.appendStep(&Step{
		Type:          StepUnitDied,
		Round:         s.currentRound,
		ActorTeam:     dead.team,
		ActorUnitTag:  dead.tag,
		AnimSlot:      "Death",
		ActorSnapshot: dead.snapshot(),
	})
	s.checkBattleEnd(dead)
}

// onCompanionDied从属阵亡：移出行动队列、紧缩补位、广播亡语/友军阵亡与炼傀爆破，不结算胜负。
func (s *sim) onCompanionDied(dead *unit) {
	s.removeUnitFromQueue(dead)
	if !dead.deathStepEmitted {
		dead.deathStepEmitted = true
		s.appendStep(&Step{
			Type:          StepUnitDied,
			Round:         s.currentRound,
			ActorTeam:     dead.team,
			ActorUnitTag:  dead.tag,
			AnimSlot:      "Death",
			ActorSnapshot: dead.snapshot(),
			NonFatal:      true,
		})
	}
	if s.rules.EnablePhase2Stack {
		if moves := s.removeUnitFromStack(dead); len(moves) > 0 {
			s.appendStep(&Step{
				Type:      StepUnitMoved,
				Round:     s.currentRound,
				ActorTeam: dead.team,
				SlotMoves: moves,
			})
		}
	}
	if s.ended {
		return
	}

	//亡语、友军阵亡监听与炼傀爆破统一受MaxChainDepth硬上限保护。
	if !s.enterChain() {
		return
	}
	defer s.leaveChain()

	s.sendDeadUnitEvent(dead, TagEventOnSelfDied)
	if !s.ended && (len(dead.deathEffects) > 0 || dead.deathSkillTag != "") {
		prev := s.allowDeadCaster
		s.allowDeadCaster = true
		s.executeDeathrattleEffects(dead, dead.deathEffects, dead.deathSkillTag)
		s.allowDeadCaster = prev
	}
	if !s.ended {
		allies := s.livingStack(dead.team)
		if !s.rules.EnablePhase2Stack {
			allies = s.livingAllies(dead.team)
		}
		for _, ally := range allies {
			if s.ended {
				break
			}
			if ally == nil || !ally.alive() || ally == dead {
				continue
			}
			s.sendEvent(ally, TagEventOnAllyDied)
		}
	}
	if !s.ended && s.rules.EnablePhase2Stack {
		if hero := s.heroOf(dead.team); hero != nil && hero.alive() && hero.derived.Meta.LianKuiExplodeHpRatioBps > 0 {
			s.triggerLianKuiExplosion(hero, dead.tag, dead.maxHP())
		}
	}
}

// checkBattleEnd按主角阵亡结算终局，双方主角同一步归零判平局（接缝 #1）。
func (s *sim) checkBattleEnd(dead *unit) {
	if dead == nil {
		return
	}
	if opposite := s.heroOf(oppositeTeam(dead.team)); opposite != nil && opposite.hp <= 0 {
		s.finish(EndDraw, TeamInvalid)
		return
	}
	winner := oppositeTeam(dead.team)
	reason := EndFail
	if winner == TeamMyself {
		reason = EndSuccess
	}
	s.finish(reason, winner)
}

// checkHpThresholdPassives在生命值变化后触发血线被动
func (s *sim) checkHpThresholdPassives(target *unit) {
	if target.hp <= 0 || s.ended {
		return
	}
	for _, instance := range target.skills {
		if s.ended {
			break
		}
		if instance.category != "PassiveTrigger" {
			continue
		}
		timing := ""
		if instance.spec != nil {
			timing = instance.spec.TriggerTiming
		} else if instance.row != nil {
			timing = instance.row.TriggerTiming
		}
		if timing != "OnHpBelowThreshold" {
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

	if energyDelta != 0 && target.hasEnergyBar && target.maxEnergy > 0 {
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

	//口径分流：攻/防/血/速的AddPercentBps按基础值百分比分层叠加；
	//六维六抗、爆伤、最终增减伤、治疗与灵宠增减伤等一律按绝对万分比叠加，base=0时不再恒为0。
	layer := buffLayerFlat
	perStackMagnitude := 0.0
	if hasStat {
		perStackMagnitude = spec.Magnitude
		if spec.ModifierOp != "AddFlat" && isScalingStat(statKind) {
			layer = buffLayerPercent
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
			existing.layer = layer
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
		layer:             layer,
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
	if caster == nil || (!caster.alive() && !s.allowDeadCaster) {
		return
	}
	s.lastHitLanded = false
	skillSpec := s.resolveSkillSpec(skillTag)
	skillPolicy, hasExplicitPolicy := s.resolveEffectiveTargetPolicy(caster, skillTag, "")
	pierceRatio := s.resolveEffectivePierceRatioBps(caster, skillTag, 0)
	primaryTarget := s.resolveTarget(caster, true, false)
	if targets := s.resolveTargets(caster, skillPolicy); len(targets) > 0 {
		primaryTarget = targets[0]
	}

	ownerAttack := 0.0
	if caster.isPet && (!caster.canBeTargeted || caster.stat(config.StatAttack) <= 0) {
		if owner := s.heroOf(caster.team); owner != nil {
			ownerAttack = owner.stat(config.StatAttack)
		}
	}

	if skillSpec == nil {
		if !s.rules.EnablePhase2Stack && !hasExplicitPolicy {
			result := s.resolveHit(caster, primaryTarget, "", BasisPointScale, true, false, caster.isPet, ownerAttack, nil)
			if result.hpLoss > 0 {
				s.chargeTargetEnergy(primaryTarget, result.hpLoss)
			}
			return
		}
		s.resolveDirectDamageWithPolicy(caster, "", skillPolicy, pierceRatio, BasisPointScale, true, false, caster.isPet, ownerAttack, nil, true)
		return
	}

	scaleBps := BasisPointScale
	if inst := caster.findSkill(skillTag); inst != nil && inst.scaleBps > 0 {
		scaleBps = inst.scaleBps
	}

	if len(skillSpec.AtomicEffects) == 0 {
		scaledMult := float64(skillSpec.DamageMultiplierBps) * float64(scaleBps) / float64(BasisPointScale)
		if !s.rules.EnablePhase2Stack && !hasExplicitPolicy {
			result := s.resolveHit(caster, primaryTarget, skillSpec.SkillTag, scaledMult, true, false, caster.isPet, ownerAttack, nil)
			if result.hpLoss > 0 {
				s.chargeTargetEnergy(primaryTarget, result.hpLoss)
			}
			return
		}
		s.resolveDirectDamageWithPolicy(caster, skillSpec.SkillTag, skillPolicy, pierceRatio, scaledMult, true, false, caster.isPet, ownerAttack, nil, true)
		return
	}

	for _, spec := range skillSpec.AtomicEffects {
		if s.ended {
			break
		}
		scaled := scaleAtomicEffectSpec(spec, scaleBps)
		if scaled.TargetPolicy == "" && hasExplicitPolicy {
			scaled.TargetPolicy = skillPolicy
		}
		if scaled.PierceRatioBps <= 0 && skillSpec.PierceRatioBps > 0 {
			scaled.PierceRatioBps = skillSpec.PierceRatioBps
		}
		s.executeAtomicEffectSpec(caster, primaryTarget, scaled, skillTag)
	}
}

// scaleAtomicEffectSpec按技能星级万分比缩放原子效果的数值与倍率字段
func scaleAtomicEffectSpec(spec AtomicEffectSpec, scaleBps int) AtomicEffectSpec {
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

// resolveDirectDamageWithPolicy按TargetPolicy执行直伤结算（含SweepAll全体独立结算与Pierce穿透波及）。
func (s *sim) resolveDirectDamageWithPolicy(attacker *unit, skillTag string, policy TargetPolicy, pierceRatioBps int, multiplierBps float64, canCrit bool, ignoreDodge bool, isPetDamage bool, attackOverride float64, extraFlags []string, chargeTarget bool) hitResult {
	targets := s.resolveTargets(attacker, policy)
	if len(targets) == 0 {
		return hitResult{}
	}
	switch policy {
	case TargetSweepAll:
		var combined hitResult
		for _, target := range targets {
			if s.ended {
				break
			}
			if target == nil || !target.alive() {
				continue
			}
			res := s.resolveHit(attacker, target, skillTag, multiplierBps, canCrit, ignoreDodge, isPetDamage, attackOverride, extraFlags)
			if chargeTarget && res.hpLoss > 0 && target.alive() {
				s.chargeTargetEnergy(target, res.hpLoss)
			}
			if res.hit {
				combined.hit = true
			}
			if res.crit {
				combined.crit = true
			}
			combined.damage += res.damage
			combined.shieldAbsorbed += res.shieldAbsorbed
			combined.hpLoss += res.hpLoss
			combined.heal += res.heal
		}
		s.lastHitLanded = combined.hit
		return combined
	case TargetPierce:
		primary := targets[0]
		var secondary *unit
		if len(targets) >= 2 {
			secondary = targets[1]
		}
		primaryRes := s.resolveHit(attacker, primary, skillTag, multiplierBps, canCrit, ignoreDodge, isPetDamage, attackOverride, extraFlags)
		if chargeTarget && primaryRes.hpLoss > 0 && primary.alive() {
			s.chargeTargetEnergy(primary, primaryRes.hpLoss)
		}
		if primaryRes.hit && primaryRes.damage > 0 && !s.ended {
			if pierceRatioBps <= 0 {
				pierceRatioBps = s.rules.DefaultPierceRatioBps
			}
			if pierceRatioBps <= 0 {
				pierceRatioBps = DefaultPierceRatioBps
			}
			secondary = s.resolvePierceFallback(attacker, primary, secondary)
			if secondary != nil && secondary.alive() {
				pierceDmg := math.Max(1, math.Floor(primaryRes.damage*float64(pierceRatioBps)/BasisPointScale))
				s.applyDirectBurstDamage(attacker, secondary, pierceDmg, extraFlags)
			}
		}
		return primaryRes
	default:
		target := targets[0]
		res := s.resolveHit(attacker, target, skillTag, multiplierBps, canCrit, ignoreDodge, isPetDamage, attackOverride, extraFlags)
		if chargeTarget && res.hpLoss > 0 && target.alive() {
			s.chargeTargetEnergy(target, res.hpLoss)
		}
		return res
	}
}

// executeAtomicEffectSpec执行单条战斗核原子效果规格，支持Phase 2寻靶策略、SummonUnit与SacrificeUnit。
func (s *sim) executeAtomicEffectSpec(caster *unit, primaryTarget *unit, spec AtomicEffectSpec, skillTag string) {
	if caster == nil || s.ended {
		return
	}
	//缺省字段兼容：外部构造AtomicEffectSpec未填ChanceBps/ScaleStat/Condition时给安全默认。
	if spec.ChanceBps == 0 {
		spec.ChanceBps = BasisPointScale
	}
	if spec.Condition == "" {
		spec.Condition = "None"
	}
	if spec.ScaleStat == "" {
		spec.ScaleStat = "Attack"
	}
	if spec.ProcChanceBps == 0 {
		spec.ProcChanceBps = BasisPointScale
	}

	//召唤与献祭属于己方栈操作原语，先过条件与概率检定后直接执行。
	if spec.EffectType == "SummonUnit" {
		if spec.Summon == nil {
			return
		}
		if !s.checkConditionSpec(spec, caster, caster) || !s.rng.rollBps(spec.ChanceBps) {
			return
		}
		s.executeSummonUnit(caster, *spec.Summon)
		return
	}
	if spec.EffectType == "SacrificeUnit" {
		if spec.Sacrifice == nil {
			return
		}
		if !s.checkConditionSpec(spec, caster, caster) || !s.rng.rollBps(spec.ChanceBps) {
			return
		}
		s.executeSacrificeUnit(caster, *spec.Sacrifice)
		return
	}

	policy, hasExplicitPolicy := s.resolveEffectiveTargetPolicy(caster, skillTag, spec.TargetPolicy)
	usePhase2Policy := spec.AffectEnemySide && (s.rules.EnablePhase2Stack || hasExplicitPolicy)

	var affected *unit
	var enemyTargets []*unit
	if usePhase2Policy {
		enemyTargets = s.resolveTargets(caster, policy)
		if len(enemyTargets) == 0 {
			return
		}
		affected = enemyTargets[0]
	} else {
		affected = s.resolveTarget(caster, spec.AffectEnemySide, spec.EffectType == "GrantExtraAction")
		if spec.AffectEnemySide && !spec.IgnoreDodge && primaryTarget != nil {
			affected = primaryTarget
		}
	}
	if affected == nil {
		return
	}

	conditionMet := s.checkConditionSpec(spec, caster, affected)
	if !conditionMet || !s.rng.rollBps(spec.ChanceBps) {
		return
	}

	applyConditionalBonus := spec.Condition != "None" && conditionMet
	scaleValue := s.resolveScaleValueSpec(spec, caster, affected)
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
	if spec.ScaleStat == "OwnerAttack" || (caster.isPet && (!caster.canBeTargeted || caster.stat(config.StatAttack) <= 0)) {
		if owner := s.heroOf(caster.team); owner != nil {
			ownerAttack = owner.stat(config.StatAttack)
		}
	}

	switch spec.EffectType {
	case "DirectDamage":
		if usePhase2Policy {
			pierceRatio := s.resolveEffectivePierceRatioBps(caster, skillTag, spec.PierceRatioBps)
			s.resolveDirectDamageWithPolicy(caster, "", policy, pierceRatio, float64(effectiveMultiplier), spec.CanCrit, spec.IgnoreDodge, spec.IsPetDamage, ownerAttack, nil, true)
		} else {
			result := s.resolveHit(caster, affected, "", float64(effectiveMultiplier), spec.CanCrit, spec.IgnoreDodge, spec.IsPetDamage, ownerAttack, nil)
			if result.hpLoss > 0 {
				s.chargeTargetEnergy(affected, result.hpLoss)
			}
		}
	case "Heal":
		healBonus := 1.0 + caster.stat(config.StatHealBonus)/BasisPointScale
		appliedHeal, _, _, _ := s.applyResourceChange(affected, scaledAmount*math.Max(MinimumMultiplier, healBonus), 0, 0, 0)
		s.addResourceOutcome(caster, affected, appliedHeal, 0, 0)
	case "AddShield":
		_, appliedShield, _, _ := s.applyResourceChange(affected, 0, scaledAmount, 0, 0)
		s.addResourceOutcome(caster, affected, 0, appliedShield, 0)
	case "ModifyEnergy":
		targets := []*unit{affected}
		if usePhase2Policy && len(enemyTargets) > 1 {
			targets = enemyTargets
		}
		for _, target := range targets {
			if s.ended || target == nil || !target.alive() {
				continue
			}
			energyDelta := scaledAmount
			if spec.FlatValue != 0 {
				energyDelta = spec.FlatValue
			}
			_, _, appliedEnergy, _ := s.applyResourceChange(target, 0, 0, energyDelta, 0)
			s.addResourceOutcome(caster, target, 0, 0, appliedEnergy)
		}
	case "ApplyStatBuff", "ApplyControl", "ApplyDot":
		targets := []*unit{affected}
		if usePhase2Policy && len(enemyTargets) > 1 {
			targets = enemyTargets
		}
		cfgSpec := toConfigAtomicEffect(spec)
		for _, target := range targets {
			if s.ended || target == nil || !target.alive() {
				continue
			}
			dotSnapshot := 0.0
			if spec.EffectType == "ApplyDot" {
				//炼傀魔尊：最大生命派生DoT基础伤害倍率。
				dotMultiplier := 1 + caster.derived.Meta.DotDamageBps/BasisPointScale
				dotAmount := s.resolveScaleValueSpec(spec, caster, target) * float64(effectiveMultiplier) / BasisPointScale
				dotSnapshot = dotAmount * math.Max(MinimumMultiplier, dotMultiplier)
			}
			applied, ok := s.applyTurnEffect(caster, target, cfgSpec, dotSnapshot)
			if ok && applied != nil {
				s.addBuffOutcome(caster, target, *applied)
			}
		}
	case "GrantExtraAction":
		if spec.ExtraActionTag != "" && affected.findSkill(spec.ExtraActionTag) != nil && s.rng.rollBps(spec.ProcChanceBps) {
			if s.queueImmediate(affected, spec.ExtraActionTag) {
				s.addExtraActionOutcome(caster, affected, spec.ExtraActionTag)
			}
		}
	}
}

// checkConditionSpec检查原子效果的前置条件
func (s *sim) checkConditionSpec(spec AtomicEffectSpec, caster *unit, target *unit) bool {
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

// resolveScaleValueSpec按缩放来源换算效果基数
func (s *sim) resolveScaleValueSpec(spec AtomicEffectSpec, caster *unit, target *unit) float64 {
	switch spec.ScaleStat {
	case "Attack":
		return caster.stat(config.StatAttack)
	case "OwnerAttack":
		if owner := s.heroOf(caster.team); owner != nil {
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

// resolveTargets按寻靶策略返回敌方目标列表，支持FrontFirst/SweepAll/Pierce/LockHero/SnipeBack/LowestHp。
func (s *sim) resolveTargets(caster *unit, policy TargetPolicy) []*unit {
	if caster == nil {
		return nil
	}
	targetTeam := oppositeTeam(caster.team)
	if targetTeam == TeamInvalid {
		return nil
	}
	switch policy {
	case TargetSweepAll:
		return s.livingTargetable(targetTeam)
	case TargetLockHero:
		if hero := s.heroOf(targetTeam); hero != nil && hero.alive() && hero.canBeTargeted {
			return []*unit{hero}
		}
		return nil
	case TargetSnipeBack:
		candidates := s.livingTargetable(targetTeam)
		if len(candidates) == 0 {
			return nil
		}
		return []*unit{candidates[len(candidates)-1]}
	case TargetLowestHp:
		candidates := s.livingTargetable(targetTeam)
		var best *unit
		for _, candidate := range candidates {
			if best == nil || candidate.hp < best.hp {
				best = candidate
			}
		}
		if best == nil {
			return nil
		}
		return []*unit{best}
	case TargetPierce:
		candidates := s.livingTargetable(targetTeam)
		if len(candidates) == 0 {
			return nil
		}
		if len(candidates) >= 2 {
			return candidates[:2]
		}
		primary := candidates[0]
		if hero := s.heroOf(targetTeam); hero != nil && hero.alive() && hero.canBeTargeted && hero != primary {
			return []*unit{primary, hero}
		}
		return []*unit{primary}
	default:
		candidates := s.livingTargetable(targetTeam)
		if len(candidates) == 0 {
			return nil
		}
		return candidates[:1]
	}
}

// livingTargetable返回指定阵营按槽位顺序排列的可被选中存活单位。
func (s *sim) livingTargetable(team Team) []*unit {
	if s.rules.EnablePhase2Stack {
		stack := s.livingStack(team)
		ordered := make([]*unit, 0, len(stack))
		for _, candidate := range stack {
			if candidate.canBeTargeted {
				ordered = append(ordered, candidate)
			}
		}
		return ordered
	}
	ordered := make([]*unit, 0, len(s.units))
	for _, candidate := range s.units {
		if candidate.team != team || !candidate.alive() || !candidate.canBeTargeted {
			continue
		}
		ordered = append(ordered, candidate)
	}
	sort.SliceStable(ordered, func(left int, right int) bool {
		return ordered[left].slotID < ordered[right].slotID
	})
	return ordered
}

// heroOf返回指定阵营的主角单位。
func (s *sim) heroOf(team Team) *unit {
	for _, candidate := range s.units {
		if candidate.team == team && candidate.isHero {
			return candidate
		}
	}
	return nil
}

// resolveTarget按单位身份标签解析目标单位，等价于FrontFirst的单目标兼容入口。
func (s *sim) resolveTarget(caster *unit, affectEnemySide bool, preferPet bool) *unit {
	if caster == nil {
		return nil
	}
	if affectEnemySide {
		if targets := s.resolveTargets(caster, TargetFrontFirst); len(targets) > 0 {
			return targets[0]
		}
		return nil
	}
	if preferPet {
		if pet := s.findUnit(caster.team, petUnitTag(caster.team)); pet != nil && (!pet.canBeTargeted || pet.alive()) {
			return pet
		}
	}
	if !caster.alive() {
		if hero := s.heroOf(caster.team); hero != nil && hero.alive() {
			return hero
		}
	}
	if !caster.isPet || caster.canBeTargeted {
		return caster
	}
	if character := s.findUnit(caster.team, characterUnitTag(caster.team)); character != nil {
		return character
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
	if attacker == nil || !attacker.alive() || !attacker.hasEnergyBar || attacker.maxEnergy <= 0 {
		return
	}
	gain := math.Min(NormalAttackEnergyGain, math.Max(0, attacker.maxEnergy-attacker.energy))
	if gain > 0 {
		s.applyResourceChange(attacker, 0, 0, gain, 0)
	}
}

// chargeTargetEnergy结算受击方按扣血比例充能
func (s *sim) chargeTargetEnergy(target *unit, hpLoss float64) {
	if target == nil || !target.alive() || !target.hasEnergyBar || hpLoss <= 0 {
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
	if instance.spec != nil && instance.spec.EnergyCost > 0 {
		return float64(instance.spec.EnergyCost)
	}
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
	if caster == nil || !caster.alive() || !caster.hasEnergyBar || caster.maxEnergy <= 0 {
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
	if target == nil || !target.alive() || !target.canBeTargeted || !target.allowCounter {
		return false
	}
	chance := roundToInt(clampRateBps(target.stat(config.StatCounter) - attacker.stat(config.StatAntiCounter)))
	return s.rng.rollBps(chance)
}

// sendEvent向目标单位的全部匹配被动派发一次战斗事件
func (s *sim) sendEvent(target *unit, eventTag string) {
	if target == nil || eventTag == "" || s.ended {
		return
	}
	for _, instance := range target.skills {
		if s.ended {
			break
		}
		if instance.category != "PassiveTrigger" {
			continue
		}
		if instance.eventTag != eventTag {
			continue
		}
		s.triggerPassive(instance)
	}
}

// sendDeadUnitEvent向已阵亡单位的OnSelfDied被动派发事件（允许阵亡单位执行亡语）。
func (s *sim) sendDeadUnitEvent(dead *unit, eventTag string) {
	if dead == nil || eventTag == "" || s.ended {
		return
	}
	for _, instance := range dead.skills {
		if s.ended {
			break
		}
		if instance.category != "PassiveTrigger" {
			continue
		}
		if instance.eventTag != eventTag {
			continue
		}
		s.triggerDeadUnitPassive(instance)
	}
}

// triggerPassive触发一次被动技能并写入一条被动行动步骤
func (s *sim) triggerPassive(instance *skillInstance) {
	owner := instance.owner
	if owner == nil || !owner.alive() || instance.active || s.ended {
		return
	}
	if !s.enterChain() {
		return
	}
	defer s.leaveChain()

	instance.active = true
	step := s.beginActionStep(owner, instance, false, false, true, "")
	s.executeConfiguredAtomicEffects(owner, instance)
	s.finalizeActionStep(step, owner)
	instance.active = false
}

// triggerDeadUnitPassive触发已阵亡单位的亡语被动技能（受MaxChainDepth保护）。
func (s *sim) triggerDeadUnitPassive(instance *skillInstance) {
	owner := instance.owner
	if owner == nil || instance.active || s.ended {
		return
	}
	if !s.enterChain() {
		return
	}
	defer s.leaveChain()

	prev := s.allowDeadCaster
	s.allowDeadCaster = true
	defer func() { s.allowDeadCaster = prev }()

	instance.active = true
	step := s.beginActionStep(owner, instance, false, false, true, "")
	s.executeConfiguredAtomicEffects(owner, instance)
	s.finalizeActionStep(step, owner)
	instance.active = false
}

// executeConfiguredAtomicEffects带触发上限校验地执行技能配置的全部原子效果
func (s *sim) executeConfiguredAtomicEffects(caster *unit, instance *skillInstance) {
	maxTrigger := 0
	if instance.spec != nil {
		maxTrigger = instance.spec.MaxTriggerCount
	} else if instance.row != nil {
		maxTrigger = instance.row.MaxTriggerCount
	}
	if maxTrigger > 0 && instance.executed >= maxTrigger {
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
