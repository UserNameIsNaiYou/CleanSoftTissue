#include "Gameplay/Battle/Abilities/CleanSoftTissueBattleDeathGA.h"

#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

//*******************************************************************技能激活*******************************************************************//
//构造使用基础死亡标签的通用技能
UCleanSoftTissueBattleDeathGA::UCleanSoftTissueBattleDeathGA()
{
	BaseActionTag = CleanSoftTissueBattleGameplayTags::CharacterBaseDead;
}
//*******************************************************************技能激活*******************************************************************//


//*******************************************************************生命周期钩子*******************************************************************//
//授予后绑定宿主BattleAttributeSet的死亡通知
void UCleanSoftTissueBattleDeathGA::OnDefaultBattleAbilityGranted()
{
	if (ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
	{
		if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = OwnerUnit->GetUnitAbilitySystemComponent())
		{
			if (const UCleanSoftTissueBattleAttributeSet* BattleAttributeSet =
				AbilitySystemComponent->GetSet<UCleanSoftTissueBattleAttributeSet>())
			{
				UnitDiedHandle = const_cast<UCleanSoftTissueBattleAttributeSet*>(BattleAttributeSet)->OnUnitDied.AddUObject(
					this, &UCleanSoftTissueBattleDeathGA::HandleUnitDied);
			}
		}
	}
}

//能力移除时解绑死亡通知
void UCleanSoftTissueBattleDeathGA::OnBattleAbilityRemoved()
{
	if (!UnitDiedHandle.IsValid())
	{
		return;
	}
	if (ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
	{
		if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = OwnerUnit->GetUnitAbilitySystemComponent())
		{
			if (const UCleanSoftTissueBattleAttributeSet* BattleAttributeSet =
				AbilitySystemComponent->GetSet<UCleanSoftTissueBattleAttributeSet>())
			{
				const_cast<UCleanSoftTissueBattleAttributeSet*>(BattleAttributeSet)->OnUnitDied.Remove(UnitDiedHandle);
			}
		}
	}
	UnitDiedHandle.Reset();
}
//*******************************************************************生命周期钩子*******************************************************************//


//*******************************************************************死亡监听*******************************************************************//
//响应宿主死亡通知：自主立即插队执行死亡结算
void UCleanSoftTissueBattleDeathGA::HandleUnitDied(UCleanSoftTissueBattleAttributeSet* DeadAttributeSet)
{
	if (!QueueImmediateAction())
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleDeathGA::HandleUnitDied enqueue death action failed"));
	}
}

//校验死亡后播死亡动作并按阵营结算整场胜负
void UCleanSoftTissueBattleDeathGA::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (TryHandleActivateByLua())
	{
		return;
	}

	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueBattleComponent* UnitBattleComponent = GetBattleComponent();
	if (!OwnerUnit || !UnitBattleComponent)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleDeathGA::ActivateAbility missing battle context"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (CleanSoftTissueBattleHelper::IsUnitAlive(OwnerUnit))
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleDeathGA::ActivateAbility battle unit is not dead"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		StopBattleFromAbility(TEXT("UnitNotDead"), EBattleEndReason::Error, EBattleTeam::Invalid);
		return;
	}

	//缓存胜负结论并等待死亡动画完整播完定格末帧，无骨骼环境由基类同步保底回调
	PendingWinner = GetOppositeFaction(UnitBattleComponent->GetBattleTeam());
	PendingEndReason = PendingWinner == EBattleTeam::Myself ? EBattleEndReason::Success : EBattleEndReason::Fail;
	BeginActionAnimation(ECleanSoftTissueUnitAnimSlot::Death);
}
//*******************************************************************死亡监听*******************************************************************//


//*******************************************************************结算钩子*******************************************************************//
//死亡动画播完后由Flow判定是斩首判负、全灭判胜还是继续排程
void UCleanSoftTissueBattleDeathGA::OnActionAnimationComplete()
{
	const EBattleTeam Winner = PendingWinner;
	const EBattleEndReason EndReason = PendingEndReason;
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueBattleFlowComponent* FlowComponent = GetBattleFlowComponent();
	print(Battle, Display, TEXT("UCleanSoftTissueBattleDeathGA::OnActionAnimationComplete death settled winner=%d"), static_cast<int32>(Winner));

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	if (FlowComponent && OwnerUnit)
	{
		FlowComponent->NotifyBattleUnitDied(OwnerUnit);
		return;
	}
	StopBattleFromAbility(TEXT("UnitDied"), EndReason, Winner);
}
//*******************************************************************结算钩子*******************************************************************//
