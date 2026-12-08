package battle

import (
	"math"

	"cleansofttissue/server/internal/config"
)

// executeAction按技能类别执行一次队列行动
func (s *sim) executeAction(entry *queueEntry) {
	owner := entry.unit
	if owner == nil {
		return
	}
	instance := owner.findSkill(entry.actionTag)
	if instance == nil {
		return
	}
	switch instance.category {
	case "NormalAttack", "Counter":
		s.executeAttack(entry, instance)
	case "ActiveUlt":
		s.executeActiveUlt(entry, instance)
	case "PetActive":
		s.executePetAction(entry, instance)
	case "Death":
		s.executeDeath(entry, instance)
	}
	s.releaseSyntheticSteps()
}

// executeAttack执行一次普通攻击或反击，含连击，反击插队与自身续排
func (s *sim) executeAttack(entry *queueEntry, instance *skillInstance) {
	attacker := entry.unit
	isCounter := isCounterTag(instance.tag)
	policy := TargetFrontFirst
	hasExplicitPolicy := false
	if !isCounter {
		policy, hasExplicitPolicy = s.resolveEffectiveTargetPolicy(attacker, instance.tag, "")
	}
	targets := s.resolveTargets(attacker, policy)
	if attacker == nil || len(targets) == 0 || !attacker.alive() {
		return
	}
	target := targets[0]
	if target == nil || !target.alive() {
		return
	}

	//眩晕跳过：普攻重新排队等下一次出手，反击属于插队行动直接丢弃
	if s.trySkipByStun(attacker, instance, !isCounter) {
		return
	}

	comboChance := 0.0
	if !isCounter {
		if !s.tickOwnerActionBuffs(attacker) {
			return
		}
		s.sendEvent(attacker, TagEventBeforeAttack)
		if s.ended || !attacker.alive() {
			return
		}
		if !target.alive() {
			if s.rules.EnablePhase2Stack || hasExplicitPolicy {
				targets = s.resolveTargets(attacker, policy)
				if len(targets) == 0 || !targets[0].alive() {
					return
				}
				target = targets[0]
			} else {
				return
			}
		}
		comboChance = clampRateBps(attacker.stat(config.StatCombo) - target.stat(config.StatAntiCombo))
	}

	hitIndex := 1
	lastResult := hitResult{}
	for {
		animSlot := ""
		if hitIndex > 1 {
			animSlot = "Attack"
		}
		step := s.beginActionStep(attacker, instance, isCounter, hitIndex > 1, false, animSlot)
		if s.rules.EnablePhase2Stack || hasExplicitPolicy {
			step.TargetPolicy = policy
		}

		damageMultiplier := float64(BasisPointScale)
		if !isCounter {
			if instance.spec != nil && instance.spec.DamageMultiplierBps > 0 {
				damageMultiplier = float64(instance.spec.DamageMultiplierBps)
			} else if instance.row != nil && instance.row.DamageMultiplierBps > 0 {
				damageMultiplier = float64(instance.row.DamageMultiplierBps)
			}
		}
		extraFlags := make([]string, 0, 1)
		if !isCounter && hitIndex > 1 {
			extraFlags = append(extraFlags, TagCueFlagCombo)
		}

		useMultiPolicy := (s.rules.EnablePhase2Stack || hasExplicitPolicy) && (policy == TargetSweepAll || policy == TargetPierce)
		if useMultiPolicy {
			pierceRatio := s.resolveEffectivePierceRatioBps(attacker, instance.tag, 0)
			lastResult = s.resolveDirectDamageWithPolicy(attacker, instance.tag, policy, pierceRatio, damageMultiplier, true, false, false, 0, extraFlags, !isCounter)
		} else {
			lastResult = s.resolveHit(attacker, target, instance.tag, damageMultiplier, true, false, false, 0, extraFlags)
		}

		//无垢剑体：反击命中后额外造成按防御换算的直伤。
		if isCounter && lastResult.hit && target.alive() && !s.ended {
			if bps := attacker.derived.Meta.CounterDefenseDamageBps; bps > 0 {
				s.applyCounterTrueDamage(attacker, target, bps)
			}
		}

		//充能按出手结算攻方，按扣血结算受击方；反击行动双向都不充能
		if !isCounter && !s.ended {
			if hitIndex == 1 {
				s.chargeAttackerEnergy(attacker)
			}
			if !useMultiPolicy && lastResult.hpLoss > 0 {
				s.chargeTargetEnergy(target, lastResult.hpLoss)
			}
		}
		s.finalizeActionStep(step, attacker)

		if isCounter || s.ended {
			return
		}
		if hitIndex < MaxComboHitCount && attacker.alive() && target.alive() && lastResult.hit && !lastResult.dodged {
			triggered, nextChance := s.rollCombo(comboChance)
			comboChance = nextChance
			if triggered {
				hitIndex++
				continue
			}
		}
		break
	}

	//反击插队：受击方存活，允许反击，未被眩晕且持有反击技能时插入立即反击
	if !s.ended && target.allowCounter && target.alive() && !target.hasState(TagStateStunned) && s.rollCounter(attacker, target) {
		s.queueImmediateForUnit(target, TagCounterDefault)
	}

	if !s.ended && attacker.alive() {
		s.queueBySpeed(attacker, instance.tag)
	}
}

// executeActiveUlt执行一次满能量主动大招
func (s *sim) executeActiveUlt(entry *queueEntry, instance *skillInstance) {
	caster := entry.unit
	policy, hasExplicitPolicy := s.resolveEffectiveTargetPolicy(caster, instance.tag, "")
	targets := s.resolveTargets(caster, policy)
	if caster == nil || len(targets) == 0 || !caster.alive() {
		return
	}

	//眩晕跳过：保留能量并不重排普攻，下一回合兜底再次插队
	if s.trySkipByStun(caster, instance, false) {
		return
	}
	if !s.tickOwnerActionBuffs(caster) {
		return
	}

	required := s.resolveRequiredEnergy(caster, instance)
	caster.energy = math.Max(0, caster.energy-required)

	step := s.beginActionStep(caster, instance, false, false, false, "")
	if s.rules.EnablePhase2Stack || hasExplicitPolicy {
		step.TargetPolicy = policy
	}
	s.executeConfiguredAtomicEffects(caster, instance)
	s.finalizeActionStep(step, caster)
}

// executePetAction执行一次灵宠主动技
func (s *sim) executePetAction(entry *queueEntry, instance *skillInstance) {
	pet := entry.unit
	if pet == nil || !pet.alive() {
		return
	}
	policy, hasExplicitPolicy := s.resolveEffectiveTargetPolicy(pet, instance.tag, "")
	targets := s.resolveTargets(pet, policy)
	if len(targets) == 0 {
		return
	}
	if pet.canBeTargeted && s.trySkipByStun(pet, instance, false) {
		return
	}

	step := s.beginActionStep(pet, instance, false, false, false, "")
	if s.rules.EnablePhase2Stack || hasExplicitPolicy {
		step.TargetPolicy = policy
	}
	if instance.row != nil || instance.spec != nil {
		s.executeConfiguredAtomicEffects(pet, instance)
	} else {
		//未配置技能行时按灵宠独立攻击（Phase 2）或主人实时攻击（Phase 1兼容）打一段灵宠伤害
		attackOverride := 0.0
		if !pet.canBeTargeted || pet.stat(config.StatAttack) <= 0 {
			if owner := s.heroOf(pet.team); owner != nil {
				attackOverride = owner.stat(config.StatAttack)
			}
		}
		pierceRatio := s.resolveEffectivePierceRatioBps(pet, instance.tag, 0)
		s.resolveDirectDamageWithPolicy(pet, "", policy, pierceRatio, DefaultPetAttackBps, true, false, true, attackOverride, nil, true)
	}
	s.finalizeActionStep(step, pet)
}

// executeDeath执行一次死亡行动，主角按阵亡结算终局，从属仅作非致命退场标记
func (s *sim) executeDeath(entry *queueEntry, instance *skillInstance) {
	dead := entry.unit
	if dead == nil {
		return
	}
	if dead.alive() {
		s.finish(EndError, TeamInvalid)
		return
	}

	if !dead.deathStepEmitted {
		dead.deathStepEmitted = true
		s.appendStep(&Step{
			Type:          StepUnitDied,
			Round:         s.currentRound,
			ActorTeam:     dead.team,
			ActorUnitTag:  dead.tag,
			SkillTag:      instance.tag,
			AnimSlot:      "Death",
			ActorSnapshot: dead.snapshot(),
			NonFatal:      !dead.isHero,
		})
	}
	if dead.isHero {
		if opposite := s.heroOf(oppositeTeam(dead.team)); opposite != nil && opposite.hp <= 0 && !opposite.deathStepEmitted {
			opposite.deathStepEmitted = true
			oppDeathTag := TagDeathDefault
			if ds := opposite.deathSkill(); ds != nil {
				oppDeathTag = ds.tag
			}
			s.appendStep(&Step{
				Type:          StepUnitDied,
				Round:         s.currentRound,
				ActorTeam:     opposite.team,
				ActorUnitTag:  opposite.tag,
				SkillTag:      oppDeathTag,
				AnimSlot:      "Death",
				ActorSnapshot: opposite.snapshot(),
				NonFatal:      false,
			})
		}
		s.checkBattleEnd(dead)
	}
}

// applyCounterTrueDamage把反击附加的防御真伤写入当前行动步骤。
func (s *sim) applyCounterTrueDamage(attacker *unit, target *unit, bps float64) {
	damage := math.Max(1, math.Floor(attacker.stat(config.StatDefense)*bps/BasisPointScale))
	hpLoss, absorbed := s.applyIncomingDamage(target, damage)
	outcome := s.buildBaseOutcome(attacker, target, 0, 0, 0)
	outcome.Hit = true
	outcome.Damage = hpLoss + absorbed
	outcome.ShieldAbsorbed = absorbed
	outcome.HPLoss = hpLoss
	outcome.SourceFlags = []string{TagCueFlagCounter}
	s.addOutcome(outcome)
}

// trySkipByStun消耗一层眩晕并按需重新排队
func (s *sim) trySkipByStun(owner *unit, instance *skillInstance, requeue bool) bool {
	if !owner.hasState(TagStateStunned) {
		return false
	}
	s.consumeTurnEffectByTag(owner, TagStateStunned, 1)
	s.appendStep(&Step{
		Type:          StepStunSkipped,
		Round:         s.currentRound,
		ActorTeam:     owner.team,
		ActorUnitTag:  owner.tag,
		SkillTag:      instance.tag,
		ActorSnapshot: owner.snapshot(),
	})
	if requeue {
		s.queueBySpeed(owner, instance.tag)
	}
	return true
}

// tickOwnerActionBuffs结算持有者出手时机的Buff与持续效果，返回结算后是否仍然存活
func (s *sim) tickOwnerActionBuffs(owner *unit) bool {
	if owner == nil || !owner.alive() {
		return false
	}
	s.advanceTurnEffects(owner, phaseOwnerAction)
	s.releaseSyntheticSteps()
	return owner.alive()
}
