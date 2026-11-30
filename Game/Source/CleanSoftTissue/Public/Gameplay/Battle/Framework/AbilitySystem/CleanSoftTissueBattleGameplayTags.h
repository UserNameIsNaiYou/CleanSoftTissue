#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillTypes.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"

//技能, 单位身份, 事件与数据共用的原生GameplayTag(不含冗余前缀)
namespace CleanSoftTissueBattleGameplayTags
{
	//单位身份标签(与BattleFlowComponent::BattleUnits键对齐)
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleUnitMyselfRoot);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleUnitMyselfCharacter);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleUnitMyselfPet);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleUnitEnemyRoot);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleUnitEnemyCharacter);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleUnitEnemyPet);

	//技能类型根标签, 用于层级归类(如MatchesTag(BattleSkillNormalRoot))
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleSkillNormalRoot);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleSkillActiveRoot);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleSkillPassiveRoot);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleSkillPetRoot);

	//默认技能与行动标签, 不含阵营前缀
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CharacterBaseNormal);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CharacterBaseSkill);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CharacterBaseCounter);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CharacterBaseDead);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(PetBaseActive);

	//战斗GAS GameplayEvent事件标签, 用于被动GA自主响应
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(EventBeforeAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(EventOnHit);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(EventOnCrit);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(EventOnDodge);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(EventOnDamaged);

	//状态标签与回合推进时机标签
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleStateStunned);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleStateBurn);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleTickRoundStart);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BattleTickOwnerAction);

	//表现反馈GameplayCue与细分标记标签
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCueBattleDamage);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCueBattleDodge);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCueBattleHeal);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCueBattleShield);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCueBattleStun);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueFlagCrit);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueFlagCombo);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueFlagCounter);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueFlagPet);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueFlagDot);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueFlagStunSkipped);

	//属性标签, 供原子效果以数据驱动方式指定修正目标
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatDefense);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatMaxHP);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatSpeed);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatCrit);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatCombo);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatDodge);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatCounter);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatStun);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatLifeSteal);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatAntiCrit);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatAntiCombo);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatAntiDodge);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatAntiCounter);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatAntiStun);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatAntiLifeSteal);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatCritDamageBonus);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatCritDamageReduction);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatFinalDamageBonus);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatFinalDamageReduction);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatPetDamageBonus);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatPetDamageReduction);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(StatHealBonus);

	//GE的SetByCaller数据标签
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DataDamageMultiplier);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DataCritFlag);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DataPetFlag);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DataHeal);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DataShield);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DataEnergy);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DataFlatDamage);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DataBuffMagnitude);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(DataAttackOverride);

	//获取指定阵营主角单位标签
	CLEANSOFTTISSUE_API FGameplayTag GetCharacterUnitTag(EBattleTeam BattleTeam);

	//获取指定阵营灵宠单位标签
	CLEANSOFTTISSUE_API FGameplayTag GetPetUnitTag(EBattleTeam BattleTeam);

	//获取指定阵营单位根标签
	CLEANSOFTTISSUE_API FGameplayTag GetTeamUnitRootTag(EBattleTeam BattleTeam);

	//判断单位标签是否属于灵宠
	CLEANSOFTTISSUE_API bool IsPetUnitTag(const FGameplayTag& UnitTag);

	//按被动触发时机映射对应的GAS GameplayEvent标签, 非事件类时机返回空标签
	CLEANSOFTTISSUE_API FGameplayTag GetEventTagForTriggerTiming(EBattleTriggerTiming Timing);

	//获取默认普通攻击标签
	CLEANSOFTTISSUE_API FGameplayTag GetAttackTag();

	//获取默认主动大招标签
	CLEANSOFTTISSUE_API FGameplayTag GetSkillTag();

	//获取默认反击行动标签
	CLEANSOFTTISSUE_API FGameplayTag GetCounterTag();

	//获取默认死亡行动标签
	CLEANSOFTTISSUE_API FGameplayTag GetDeathTag();

	//获取默认灵宠主动标签
	CLEANSOFTTISSUE_API FGameplayTag GetPetActiveTag();

	//判断标签是否属于普通攻击族
	CLEANSOFTTISSUE_API bool IsAttackTag(const FGameplayTag& ActionTag);

	//判断标签是否属于主动大招族
	CLEANSOFTTISSUE_API bool IsSkillTag(const FGameplayTag& ActionTag);

	//判断标签是否属于反击行动
	CLEANSOFTTISSUE_API bool IsCounterTag(const FGameplayTag& ActionTag);

	//判断标签是否属于死亡行动
	CLEANSOFTTISSUE_API bool IsDeathTag(const FGameplayTag& ActionTag);

	//判断标签是否属于灵宠主动族
	CLEANSOFTTISSUE_API bool IsPetActiveTag(const FGameplayTag& ActionTag);

	//判断标签是否属于被动触发族
	CLEANSOFTTISSUE_API bool IsPassiveTag(const FGameplayTag& ActionTag);
}
