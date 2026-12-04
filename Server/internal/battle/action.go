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
	target := s.resolveTarget(attacker, true, false)
	isCounter := isCounterTag(instance.tag)
	if attacker == nil || target == nil || !attacker.alive() || !target.alive() {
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
		if !attacker.alive() || !target.alive() {
			return
		}
		comboChance = clamp(attacker.stat(config.StatCombo)-target.stat(config.StatAntiCombo), 0, BasisPointScale)
	}

	hitIndex := 1
	lastResult := hitResult{}
	for {
		animSlot := ""
		if hitIndex > 1 {
			animSlot = "Attack"
		}
		step := s.beginActionStep(attacker, instance, isCounter, hitIndex > 1, false, animSlot)

		damageMultiplier := float64(BasisPointScale)
		if !isCounter && instance.row != nil && instance.row.DamageMultiplierBps > 0 {
			damageMultiplier = float64(instance.row.DamageMultiplierBps)
		}
		extraFlags := make([]string, 0, 1)
		if !isCounter && hitIndex > 1 {
			extraFlags = append(extraFlags, TagCueFlagCombo)
		}

		lastResult = s.resolveHit(attacker, target, instance.tag, damageMultiplier, true, false, false, 0, extraFlags)

		//充能按出手结算攻方，按扣血结算受击方；反击行动双向都不充能
		if !isCounter {
			if hitIndex == 1 {
				s.chargeAttackerEnergy(attacker)
			}
			if lastResult.hpLoss > 0 {
				s.chargeTargetEnergy(target, lastResult.hpLoss)
			}
		}
		s.finalizeActionStep(step, attacker)

		if isCounter {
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

	//反击插队：受击方存活，未被眩晕且持有反击技能时插入立即反击
	if target.alive() && !target.hasState(TagStateStunned) && s.rollCounter(attacker, target) {
		s.queueImmediateForUnit(target, TagCounterDefault)
	}

	if attacker.alive() {
		s.queueBySpeed(attacker, instance.tag)
	}
}

// executeActiveUlt执行一次满能量主动大招
func (s *sim) executeActiveUlt(entry *queueEntry, instance *skillInstance) {
	caster := entry.unit
	target := s.resolveTarget(caster, true, false)
	if caster == nil || target == nil || !caster.alive() || !target.alive() {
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
	s.executeConfiguredAtomicEffects(caster, instance)
	s.finalizeActionStep(step, caster)
}

// executePetAction执行一次灵宠主动技
func (s *sim) executePetAction(entry *queueEntry, instance *skillInstance) {
	pet := entry.unit
	target := s.resolveTarget(pet, true, false)
	if pet == nil || target == nil || !target.alive() {
		return
	}

	step := s.beginActionStep(pet, instance, false, false, false, "")
	if instance.row != nil {
		s.executeConfiguredAtomicEffects(pet, instance)
	} else {
		//未配置技能行时按主人实时攻击与兜底倍率打一段灵宠伤害
		ownerAttack := 0.0
		if owner := s.resolveTarget(pet, false, false); owner != nil {
			ownerAttack = owner.stat(config.StatAttack)
		}
		result := s.resolveHit(pet, target, "", DefaultPetAttackBps, true, false, true, ownerAttack, nil)
		if result.hpLoss > 0 {
			s.chargeTargetEnergy(target, result.hpLoss)
		}
	}
	s.finalizeActionStep(step, pet)
}

// executeDeath执行一次死亡行动并按阵营收口整场胜负
func (s *sim) executeDeath(entry *queueEntry, instance *skillInstance) {
	dead := entry.unit
	if dead == nil {
		return
	}
	if dead.alive() {
		s.finish(EndError, TeamInvalid)
		return
	}

	winner := oppositeTeam(dead.team)
	reason := EndFail
	if winner == TeamMyself {
		reason = EndSuccess
	}
	s.appendStep(&Step{
		Type:          StepUnitDied,
		Round:         s.currentRound,
		ActorTeam:     dead.team,
		ActorUnitTag:  dead.tag,
		SkillTag:      instance.tag,
		AnimSlot:      "Death",
		ActorSnapshot: dead.snapshot(),
	})
	s.finish(reason, winner)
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
