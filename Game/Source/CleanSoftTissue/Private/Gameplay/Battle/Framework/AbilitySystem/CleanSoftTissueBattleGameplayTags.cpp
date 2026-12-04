#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"

namespace CleanSoftTissueBattleGameplayTags
{
//*******************************************************************单位身份标签*******************************************************************//
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitMyselfRoot, "Battle.Unit.Myself");
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitMyselfCharacter, "Battle.Unit.Myself.Character");
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitMyselfPet, "Battle.Unit.Myself.Pet");
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitEnemyRoot, "Battle.Unit.Enemy");
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitEnemyCharacter, "Battle.Unit.Enemy.Character");
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitEnemyPet, "Battle.Unit.Enemy.Pet");
//*******************************************************************单位身份标签*******************************************************************//


//*******************************************************************技能类型根标签*******************************************************************//
	UE_DEFINE_GAMEPLAY_TAG(BattleSkillNormalRoot, "Battle.Trick.Normal");
	UE_DEFINE_GAMEPLAY_TAG(BattleSkillActiveRoot, "Battle.Trick.Active");
	UE_DEFINE_GAMEPLAY_TAG(BattleSkillPassiveRoot, "Battle.Occultism");
	UE_DEFINE_GAMEPLAY_TAG(BattleSkillPetRoot, "Battle.Trick.Pet");
//*******************************************************************技能类型根标签*******************************************************************//


//*******************************************************************默认技能与行动标签*******************************************************************//
	UE_DEFINE_GAMEPLAY_TAG(CharacterBaseNormal, "Battle.Trick.Normal.Default");
	UE_DEFINE_GAMEPLAY_TAG(CharacterBaseSkill, "Battle.Trick.Active.Default");
	UE_DEFINE_GAMEPLAY_TAG(CharacterBaseCounter, "Battle.Trick.Counter.Default");
	UE_DEFINE_GAMEPLAY_TAG(CharacterBaseDead, "Battle.Trick.Death.Default");
	UE_DEFINE_GAMEPLAY_TAG(PetBaseActive, "Battle.Trick.Pet.Default");
//*******************************************************************默认技能与行动标签*******************************************************************//


//*******************************************************************战斗GAS事件标签*******************************************************************//
	UE_DEFINE_GAMEPLAY_TAG(EventBeforeAttack, "Battle.Event.BeforeAttack");
	UE_DEFINE_GAMEPLAY_TAG(EventOnHit, "Battle.Event.OnHit");
	UE_DEFINE_GAMEPLAY_TAG(EventOnCrit, "Battle.Event.OnCrit");
	UE_DEFINE_GAMEPLAY_TAG(EventOnDodge, "Battle.Event.OnDodge");
	UE_DEFINE_GAMEPLAY_TAG(EventOnDamaged, "Battle.Event.Damaged");
//*******************************************************************战斗GAS事件标签*******************************************************************//


//*******************************************************************状态与回合推进时机标签*******************************************************************//
	UE_DEFINE_GAMEPLAY_TAG(BattleStateStunned, "Battle.State.Stunned");
	UE_DEFINE_GAMEPLAY_TAG(BattleStateBurn, "Battle.State.Burn");
	UE_DEFINE_GAMEPLAY_TAG(BattleTickRoundStart, "Battle.Tick.RoundStart");
	UE_DEFINE_GAMEPLAY_TAG(BattleTickOwnerAction, "Battle.Tick.OwnerAction");
//*******************************************************************状态与回合推进时机标签*******************************************************************//


//*******************************************************************表现反馈GameplayCue与细分标记标签*******************************************************************//
	UE_DEFINE_GAMEPLAY_TAG(GameplayCueBattleDamage, "GameplayCue.Battle.Damage");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCueBattleDodge, "GameplayCue.Battle.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCueBattleHeal, "GameplayCue.Battle.Heal");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCueBattleShield, "GameplayCue.Battle.Shield");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCueBattleStun, "GameplayCue.Battle.Stun");
	UE_DEFINE_GAMEPLAY_TAG(CueFlagCrit, "Battle.CueFlag.Crit");
	UE_DEFINE_GAMEPLAY_TAG(CueFlagCombo, "Battle.CueFlag.Combo");
	UE_DEFINE_GAMEPLAY_TAG(CueFlagCounter, "Battle.CueFlag.Counter");
	UE_DEFINE_GAMEPLAY_TAG(CueFlagPet, "Battle.CueFlag.Pet");
	UE_DEFINE_GAMEPLAY_TAG(CueFlagDot, "Battle.CueFlag.Dot");
	UE_DEFINE_GAMEPLAY_TAG(CueFlagStunSkipped, "Battle.CueFlag.StunSkipped");
//*******************************************************************表现反馈GameplayCue与细分标记标签*******************************************************************//


//*******************************************************************属性标签*******************************************************************//
	UE_DEFINE_GAMEPLAY_TAG(StatAttack, "Battle.Stat.Attack");
	UE_DEFINE_GAMEPLAY_TAG(StatDefense, "Battle.Stat.Defense");
	UE_DEFINE_GAMEPLAY_TAG(StatMaxHP, "Battle.Stat.MaxHP");
	UE_DEFINE_GAMEPLAY_TAG(StatSpeed, "Battle.Stat.Speed");
	UE_DEFINE_GAMEPLAY_TAG(StatCrit, "Battle.Stat.Crit");
	UE_DEFINE_GAMEPLAY_TAG(StatCombo, "Battle.Stat.Combo");
	UE_DEFINE_GAMEPLAY_TAG(StatDodge, "Battle.Stat.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(StatCounter, "Battle.Stat.Counter");
	UE_DEFINE_GAMEPLAY_TAG(StatStun, "Battle.Stat.Stun");
	UE_DEFINE_GAMEPLAY_TAG(StatLifeSteal, "Battle.Stat.LifeSteal");
	UE_DEFINE_GAMEPLAY_TAG(StatAntiCrit, "Battle.Stat.AntiCrit");
	UE_DEFINE_GAMEPLAY_TAG(StatAntiCombo, "Battle.Stat.AntiCombo");
	UE_DEFINE_GAMEPLAY_TAG(StatAntiDodge, "Battle.Stat.AntiDodge");
	UE_DEFINE_GAMEPLAY_TAG(StatAntiCounter, "Battle.Stat.AntiCounter");
	UE_DEFINE_GAMEPLAY_TAG(StatAntiStun, "Battle.Stat.AntiStun");
	UE_DEFINE_GAMEPLAY_TAG(StatAntiLifeSteal, "Battle.Stat.AntiLifeSteal");
	UE_DEFINE_GAMEPLAY_TAG(StatCritDamageBonus, "Battle.Stat.CritDamageBonus");
	UE_DEFINE_GAMEPLAY_TAG(StatCritDamageReduction, "Battle.Stat.CritDamageReduction");
	UE_DEFINE_GAMEPLAY_TAG(StatFinalDamageBonus, "Battle.Stat.FinalDamageBonus");
	UE_DEFINE_GAMEPLAY_TAG(StatFinalDamageReduction, "Battle.Stat.FinalDamageReduction");
	UE_DEFINE_GAMEPLAY_TAG(StatPetDamageBonus, "Battle.Stat.PetDamageBonus");
	UE_DEFINE_GAMEPLAY_TAG(StatPetDamageReduction, "Battle.Stat.PetDamageReduction");
	UE_DEFINE_GAMEPLAY_TAG(StatHealBonus, "Battle.Stat.HealBonus");
//*******************************************************************属性标签*******************************************************************//


//*******************************************************************SetByCaller数据标签*******************************************************************//
	UE_DEFINE_GAMEPLAY_TAG(DataDamageMultiplier, "Battle.Data.DamageMultiplier");
	UE_DEFINE_GAMEPLAY_TAG(DataCritFlag, "Battle.Data.CritFlag");
	UE_DEFINE_GAMEPLAY_TAG(DataPetFlag, "Battle.Data.PetFlag");
	UE_DEFINE_GAMEPLAY_TAG(DataHeal, "Battle.Data.Heal");
	UE_DEFINE_GAMEPLAY_TAG(DataShield, "Battle.Data.Shield");
	UE_DEFINE_GAMEPLAY_TAG(DataEnergy, "Battle.Data.Energy");
	UE_DEFINE_GAMEPLAY_TAG(DataFlatDamage, "Battle.Data.FlatDamage");
	UE_DEFINE_GAMEPLAY_TAG(DataBuffMagnitude, "Battle.Data.BuffMagnitude");
	UE_DEFINE_GAMEPLAY_TAG(DataAttackOverride, "Battle.Data.AttackOverride");
//*******************************************************************SetByCaller数据标签*******************************************************************//


//*******************************************************************单位标签获取*******************************************************************//
	FGameplayTag GetCharacterUnitTag(EBattleTeam BattleTeam)
	{
		if (BattleTeam == EBattleTeam::Myself)
		{
			return BattleUnitMyselfCharacter;
		}
		if (BattleTeam == EBattleTeam::Enemy)
		{
			return BattleUnitEnemyCharacter;
		}
		return FGameplayTag();
	}

	FGameplayTag GetPetUnitTag(EBattleTeam BattleTeam)
	{
		if (BattleTeam == EBattleTeam::Myself)
		{
			return BattleUnitMyselfPet;
		}
		if (BattleTeam == EBattleTeam::Enemy)
		{
			return BattleUnitEnemyPet;
		}
		return FGameplayTag();
	}

	FGameplayTag GetTeamUnitRootTag(EBattleTeam BattleTeam)
	{
		if (BattleTeam == EBattleTeam::Myself)
		{
			return BattleUnitMyselfRoot;
		}
		if (BattleTeam == EBattleTeam::Enemy)
		{
			return BattleUnitEnemyRoot;
		}
		return FGameplayTag();
	}

	bool IsPetUnitTag(const FGameplayTag& UnitTag)
	{
		return UnitTag.IsValid()
			&& (UnitTag.MatchesTag(BattleUnitMyselfPet) || UnitTag.MatchesTag(BattleUnitEnemyPet));
	}
//*******************************************************************单位标签获取*******************************************************************//


//*******************************************************************时机映射*******************************************************************//
	FGameplayTag GetEventTagForTriggerTiming(EBattleTriggerTiming Timing)
	{
		switch (Timing)
		{
		case EBattleTriggerTiming::OnBeforeAttack:
			return EventBeforeAttack;
		case EBattleTriggerTiming::OnHit:
			return EventOnHit;
		case EBattleTriggerTiming::OnCrit:
			return EventOnCrit;
		case EBattleTriggerTiming::OnDodge:
			return EventOnDodge;
		case EBattleTriggerTiming::OnDamaged:
			return EventOnDamaged;
		default:
			return FGameplayTag();
		}
	}
//*******************************************************************时机映射*******************************************************************//


//*******************************************************************默认行动标签获取*******************************************************************//
	FGameplayTag GetAttackTag()
	{
		return CharacterBaseNormal;
	}

	FGameplayTag GetSkillTag()
	{
		return CharacterBaseSkill;
	}

	FGameplayTag GetCounterTag()
	{
		return CharacterBaseCounter;
	}

	FGameplayTag GetDeathTag()
	{
		return CharacterBaseDead;
	}

	FGameplayTag GetPetActiveTag()
	{
		return PetBaseActive;
	}
//*******************************************************************默认行动标签获取*******************************************************************//


//*******************************************************************行动标签归类*******************************************************************//
	bool IsAttackTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(BattleSkillNormalRoot);
	}

	bool IsSkillTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(BattleSkillActiveRoot);
	}

	bool IsCounterTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(CharacterBaseCounter);
	}

	bool IsDeathTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(CharacterBaseDead);
	}

	bool IsPetActiveTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(BattleSkillPetRoot);
	}

	bool IsPassiveTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(BattleSkillPassiveRoot);
	}
//*******************************************************************行动标签归类*******************************************************************//
}
