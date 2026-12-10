#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "GameplayTagContainer.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillTypes.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueBattleFlowComponent;
class UCleanSoftTissueBattleGA;
class UGameplayEffect;
struct FSkillConfigRow;

//单段命中的判定结论，供GA决定连击，反击与表现
struct FBattleHitResolution
{
	//判定结论
	bool bHit = false; //是否命中
	bool bCrit = false; //是否暴击
	bool bDodged = false; //是否被闪避
	bool bStunned = false; //是否成功眩晕
	//判定结论

	//结算数值
	double Damage = 0.0; //本次伤害
	double ShieldAbsorbed = 0.0; //护盾吸收量
	double HpLoss = 0.0; //实际扣血量
	double Heal = 0.0; //本次吸血或治疗量
	//结算数值
};

//将阵营转换为双方输入数组下标
inline int32 FactionToIndex(EBattleTeam Faction)
{
	if (Faction == EBattleTeam::Myself)
	{
		return 0;
	}
	if (Faction == EBattleTeam::Enemy)
	{
		return 1;
	}
	return INDEX_NONE;
}

//将双方输入数组下标转换为阵营
inline EBattleTeam IndexToFaction(int32 Index)
{
	if (Index == 0)
	{
		return EBattleTeam::Myself;
	}
	if (Index == 1)
	{
		return EBattleTeam::Enemy;
	}
	return EBattleTeam::Invalid;
}

//获取对立阵营
inline EBattleTeam GetOppositeFaction(EBattleTeam Faction)
{
	if (Faction == EBattleTeam::Myself)
	{
		return EBattleTeam::Enemy;
	}
	if (Faction == EBattleTeam::Enemy)
	{
		return EBattleTeam::Myself;
	}
	return EBattleTeam::Invalid;
}

//战斗纯无状态规则与技能结算工具库（替代原BattleSkillSubsystem，零WorldSubsystem生命周期负担）
namespace CleanSoftTissueBattleHelper
{
	//配置解析
	CLEANSOFTTISSUE_API const FSkillConfigRow* FindSkillRowByTag(
		const UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& SkillTag); //按SkillTag查找技能配置行
	CLEANSOFTTISSUE_API TSubclassOf<UCleanSoftTissueBattleGA> ResolveAbilityClassForSkill(
		const UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& SkillTag); //按技能表或默认GA继承树解析SkillTag对应的GA子类
	//配置解析

	//单位查询
	CLEANSOFTTISSUE_API double GetUnitAttributeMagnitude(
		const ACleanSoftTissueUnit* Unit, const FGameplayAttribute& Attribute); //通过宿主ASC读取指定属性的当前生效值
	CLEANSOFTTISSUE_API bool IsUnitAlive(const ACleanSoftTissueUnit* Unit); //判断战斗单位是否仍存活
	CLEANSOFTTISSUE_API bool IsUnitTargetable(const ACleanSoftTissueUnit* Unit); //判断战斗单位是否可被敌方单体技能选中
	CLEANSOFTTISSUE_API ACleanSoftTissueUnit* ResolveTargetUnit(
		const ACleanSoftTissueUnit* CasterUnit, const UCleanSoftTissueBattleFlowComponent* FlowComponent,
		bool bAffectEnemySide, bool bPreferPet = false); //按单位身份标签解析目标单位
	//单位查询

	//命中结算
	CLEANSOFTTISSUE_API FBattleHitResolution ResolveHitByTag(
		ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& SkillTag,
		double DamageMultiplierBps, bool bCanCrit, bool bIgnoreDodge, bool bIsPetDamage,
		double SourceAttackOverride = 0.0, TSubclassOf<UGameplayEffect> DamageEffectClass = nullptr,
		const FGameplayTagContainer& ExtraCueFlags = FGameplayTagContainer(), bool bIndirect = false,
		double SkillDamageScale = 1.0); //按SkillTag执行一次单段命中判定，落地伤害，吸血，击晕与战斗事件
	//命中结算

	//间接伤害
	CLEANSOFTTISSUE_API double ApplyIndirectDamage(ACleanSoftTissueUnit* SourceUnit, ACleanSoftTissueUnit* TargetUnit,
		double Damage); //施加带Indirect标记的间接伤害，不触发受击事件与吸血，供秘法反制使用
	//间接伤害

	//效果施加
	CLEANSOFTTISSUE_API void ExecuteSkillByTag(ACleanSoftTissueUnit* CasterUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& SkillTag); //按SkillTag执行一次主动或被动技能的全部原子效果
	CLEANSOFTTISSUE_API bool ApplyResourceChange(ACleanSoftTissueUnit* TargetUnit,
		double Heal, double ShieldGain, double EnergyDelta, double FlatDamage,
		TSubclassOf<UGameplayEffect> ResourceEffectClass = nullptr); //按治疗，护盾，能量与固定伤害一次性构造并施加资源GE
	CLEANSOFTTISSUE_API bool ApplyTurnDotByMultiplier(ACleanSoftTissueUnit* CasterUnit,
		ACleanSoftTissueUnit* TargetUnit, int32 BuffId, const FGameplayTag& StateTag,
		double AttackMultiplierBps, int32 DurationRounds, int32 MaxStacks = 1); //向目标单位施加按攻击万分比锁定的回合制持续伤害
	//效果施加

	//概率判定
	CLEANSOFTTISSUE_API bool RollCounter(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit); //反击判定
	CLEANSOFTTISSUE_API bool RollCombo(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit,
		double& InOutComboChanceBps); //连击判定，概率逐击减半
	//概率判定

	//充能与事件
	CLEANSOFTTISSUE_API void ChargeAttackerEnergy(ACleanSoftTissueUnit* AttackerUnit); //结算攻方普攻充能，每次出手只充一次
	CLEANSOFTTISSUE_API void ChargeTargetEnergy(ACleanSoftTissueUnit* TargetUnit, double HpLoss); //结算受击方按扣血比例充能
	CLEANSOFTTISSUE_API void SendBattleGameplayEvent(ACleanSoftTissueUnit* TargetUnit,
		const FGameplayTag& EventTag, ACleanSoftTissueUnit* InstigatorUnit = nullptr); //向目标单位的ASC发送GAS原生GameplayEvent
	//充能与事件
}
