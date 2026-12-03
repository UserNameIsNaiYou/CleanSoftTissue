#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"

namespace CleanSoftTissueBattleGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitMyselfRoot, "Battle.Unit.Myself");
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitMyselfCharacter, "Battle.Unit.Myself.Character");
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitMyselfPet, "Battle.Unit.Myself.Pet");
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitEnemyRoot, "Battle.Unit.Enemy");
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitEnemyCharacter, "Battle.Unit.Enemy.Character");
	UE_DEFINE_GAMEPLAY_TAG(BattleUnitEnemyPet, "Battle.Unit.Enemy.Pet");

	UE_DEFINE_GAMEPLAY_TAG(BattleSkillNormalRoot, "Battle.Trick.Normal");
	UE_DEFINE_GAMEPLAY_TAG(BattleSkillActiveRoot, "Battle.Trick.Active");
	UE_DEFINE_GAMEPLAY_TAG(BattleSkillPassiveRoot, "Battle.Occultism");
	UE_DEFINE_GAMEPLAY_TAG(BattleSkillPetRoot, "Battle.Trick.Pet");

	UE_DEFINE_GAMEPLAY_TAG(CharacterBaseNormal, "Battle.Trick.Normal.Default");
	UE_DEFINE_GAMEPLAY_TAG(CharacterBaseSkill, "Battle.Trick.Active.Default");
	UE_DEFINE_GAMEPLAY_TAG(CharacterBaseCounter, "Battle.Trick.Counter.Default");
	UE_DEFINE_GAMEPLAY_TAG(CharacterBaseDead, "Battle.Trick.Death.Default");
	UE_DEFINE_GAMEPLAY_TAG(PetBaseActive, "Battle.Trick.Pet.Default");

	UE_DEFINE_GAMEPLAY_TAG(EventBeforeAttack, "Battle.Event.BeforeAttack");
	UE_DEFINE_GAMEPLAY_TAG(EventOnHit, "Battle.Event.OnHit");
	UE_DEFINE_GAMEPLAY_TAG(EventOnCrit, "Battle.Event.OnCrit");
	UE_DEFINE_GAMEPLAY_TAG(EventOnDodge, "Battle.Event.OnDodge");
	UE_DEFINE_GAMEPLAY_TAG(EventOnDamaged, "Battle.Event.Damaged");

	UE_DEFINE_GAMEPLAY_TAG(BattleStateStunned, "Battle.State.Stunned");
	UE_DEFINE_GAMEPLAY_TAG(BattleStateBurn, "Battle.State.Burn");
	UE_DEFINE_GAMEPLAY_TAG(BattleTickRoundStart, "Battle.Tick.RoundStart");
	UE_DEFINE_GAMEPLAY_TAG(BattleTickOwnerAction, "Battle.Tick.OwnerAction");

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

	UE_DEFINE_GAMEPLAY_TAG(DataDamageMultiplier, "Battle.Data.DamageMultiplier");
	UE_DEFINE_GAMEPLAY_TAG(DataCritFlag, "Battle.Data.CritFlag");
	UE_DEFINE_GAMEPLAY_TAG(DataPetFlag, "Battle.Data.PetFlag");
	UE_DEFINE_GAMEPLAY_TAG(DataHeal, "Battle.Data.Heal");
	UE_DEFINE_GAMEPLAY_TAG(DataShield, "Battle.Data.Shield");
	UE_DEFINE_GAMEPLAY_TAG(DataEnergy, "Battle.Data.Energy");
	UE_DEFINE_GAMEPLAY_TAG(DataFlatDamage, "Battle.Data.FlatDamage");
	UE_DEFINE_GAMEPLAY_TAG(DataBuffMagnitude, "Battle.Data.BuffMagnitude");
	UE_DEFINE_GAMEPLAY_TAG(DataAttackOverride, "Battle.Data.AttackOverride");

	//获取指定阵营主角单位标签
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

	//获取指定阵营灵宠单位标签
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

	//获取指定阵营单位根标签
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

	//判断单位标签是否属于灵宠
	bool IsPetUnitTag(const FGameplayTag& UnitTag)
	{
		return UnitTag.IsValid()
			&& (UnitTag.MatchesTag(BattleUnitMyselfPet) || UnitTag.MatchesTag(BattleUnitEnemyPet));
	}

	//按被动触发时机映射对应的GAS GameplayEvent标签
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

	//获取默认普通攻击标签
	FGameplayTag GetAttackTag()
	{
		return CharacterBaseNormal;
	}

	//获取默认主动大招标签
	FGameplayTag GetSkillTag()
	{
		return CharacterBaseSkill;
	}

	//获取默认反击行动标签
	FGameplayTag GetCounterTag()
	{
		return CharacterBaseCounter;
	}

	//获取默认死亡行动标签
	FGameplayTag GetDeathTag()
	{
		return CharacterBaseDead;
	}

	//获取默认灵宠主动标签
	FGameplayTag GetPetActiveTag()
	{
		return PetBaseActive;
	}

	//判断标签是否属于普通攻击族
	bool IsAttackTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(BattleSkillNormalRoot);
	}

	//判断标签是否属于主动大招族
	bool IsSkillTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(BattleSkillActiveRoot);
	}

	//判断标签是否属于反击行动
	bool IsCounterTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(CharacterBaseCounter);
	}

	//判断标签是否属于死亡行动
	bool IsDeathTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(CharacterBaseDead);
	}

	//判断标签是否属于灵宠主动族
	bool IsPetActiveTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(BattleSkillPetRoot);
	}

	//判断标签是否属于被动触发族
	bool IsPassiveTag(const FGameplayTag& ActionTag)
	{
		return ActionTag.IsValid() && ActionTag.MatchesTag(BattleSkillPassiveRoot);
	}
}
