#include "Gameplay/Battle/Abilities/CleanSoftTissueBattlePetActionGA.h"

#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"

namespace
{
	constexpr double DefaultPetAttackMultiplierBps = 3000.0; //灵宠未配置技能时的兜底倍率
	constexpr int32 DefaultPetIntervalRounds = 1; //未显式填CooldownRounds时的默认出手间隔回合数
}

//*******************************************************************技能激活*******************************************************************//
//构造使用基础灵宠主动标签的通用技能
UCleanSoftTissueBattlePetActionGA::UCleanSoftTissueBattlePetActionGA()
{
	BaseActionTag = CleanSoftTissueBattleGameplayTags::PetBaseActive;
}
//*******************************************************************技能激活*******************************************************************//


//*******************************************************************生命周期钩子*******************************************************************//
//授予后自主订阅Flow回合推进委托
void UCleanSoftTissueBattlePetActionGA::OnDefaultBattleAbilityGranted()
{
	if (UCleanSoftTissueBattleFlowComponent* FlowComponent = GetBattleFlowComponent())
	{
		FlowComponent->OnBattleRoundChanged.AddDynamic(
			this, &UCleanSoftTissueBattlePetActionGA::HandleRoundChanged);
	}
}

//能力移除时解绑回合推进委托
void UCleanSoftTissueBattlePetActionGA::OnBattleAbilityRemoved()
{
	if (UCleanSoftTissueBattleFlowComponent* FlowComponent = GetBattleFlowComponent())
	{
		FlowComponent->OnBattleRoundChanged.RemoveDynamic(
			this, &UCleanSoftTissueBattlePetActionGA::HandleRoundChanged);
	}
}
//*******************************************************************生命周期钩子*******************************************************************//


//*******************************************************************回合监听*******************************************************************//
//响应回合推进：满足CooldownRounds间隔时立即插队
void UCleanSoftTissueBattlePetActionGA::HandleRoundChanged(int32 NewRound, int32 MaxRound)
{
	if (NewRound <= 0)
	{
		return;
	}
	int32 IntervalRounds = DefaultPetIntervalRounds;
	if (const FSkillConfigRow* SkillRow = CleanSoftTissueBattleHelper::FindSkillRowByTag(
		GetBattleFlowComponent(), InstanceActionTag))
	{
		if (SkillRow->CooldownRounds > 0)
		{
			IntervalRounds = SkillRow->CooldownRounds;
		}
	}
	if (IntervalRounds > 0 && (NewRound % IntervalRounds == 0))
	{
		QueueImmediateAction();
	}
}

//校验目标后执行一次灵宠主动技
void UCleanSoftTissueBattlePetActionGA::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (TryHandleActivateByLua())
	{
		return;
	}

	ACleanSoftTissueUnit* PetUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();
	if (!PetUnit || !TargetUnit || !CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit))
	{
		FinishBattleAction(true);
		return;
	}
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattlePetActionGA::ActivateAbility commit failed"));
		FinishBattleAction(true);
		return;
	}

	ECleanSoftTissueUnitAnimSlot AnimationSlot = ECleanSoftTissueUnitAnimSlot::Skill;
	if (const FSkillConfigRow* SkillRow = CleanSoftTissueBattleHelper::FindSkillRowByTag(
		GetBattleFlowComponent(), InstanceActionTag))
	{
		AnimationSlot = SkillRow->AnimationSlot;
	}
	BeginActionAnimation(AnimationSlot);
}
//*******************************************************************回合监听*******************************************************************//


//*******************************************************************结算钩子*******************************************************************//
//打击帧到达：按SkillTag结算灵宠主动技全部原子效果
void UCleanSoftTissueBattlePetActionGA::OnHitFrameReached()
{
	ACleanSoftTissueUnit* PetUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();
	if (!PetUnit || !TargetUnit || !CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit))
	{
		return;
	}

	if (CleanSoftTissueBattleHelper::FindSkillRowByTag(GetBattleFlowComponent(), InstanceActionTag) != nullptr)
	{
		ExecuteConfiguredAtomicEffects();
		return;
	}

	//未配置技能行时按主人实时攻击与兜底倍率打一段灵宠伤害
	ACleanSoftTissueUnit* OwnerCharacter = CleanSoftTissueBattleHelper::ResolveTargetUnit(
		PetUnit, GetBattleFlowComponent(), false, false);
	const double OwnerAttack = CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(
		OwnerCharacter, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute());
	const FBattleHitResolution Resolution = CleanSoftTissueBattleHelper::ResolveHitByTag(PetUnit, TargetUnit,
		GetBattleFlowComponent(), FGameplayTag(), DefaultPetAttackMultiplierBps, true, false, true, OwnerAttack);
	CleanSoftTissueBattleHelper::ChargeTargetEnergy(TargetUnit, Resolution.HpLoss);
}

//动作播完：灵宠行动不重排，由回合边界再次插队
void UCleanSoftTissueBattlePetActionGA::OnActionAnimationComplete()
{
	FinishBattleAction();
}
//*******************************************************************结算钩子*******************************************************************//
