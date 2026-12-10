#include "Gameplay/Battle/Abilities/CleanSoftTissueBattlePassiveGA.h"

#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"

//*******************************************************************技能激活*******************************************************************//
//构造承载全部被动触发技能的通用GA
UCleanSoftTissueBattlePassiveGA::UCleanSoftTissueBattlePassiveGA()
{
	BaseActionTag = CleanSoftTissueBattleGameplayTags::BattleSkillPassiveRoot;
}
//*******************************************************************技能激活*******************************************************************//


//*******************************************************************生命周期钩子*******************************************************************//
//按DT_Skill.TriggerTiming自主订阅开场，回合，GAS事件或血线委托
void UCleanSoftTissueBattlePassiveGA::OnDefaultBattleAbilityGranted()
{
	UCleanSoftTissueBattleFlowComponent* FlowComponent = GetBattleFlowComponent();
	const FSkillConfigRow* SkillRow = CleanSoftTissueBattleHelper::FindSkillRowByTag(FlowComponent, InstanceActionTag);
	if (!SkillRow)
	{
		return;
	}

	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent =
		OwnerUnit ? OwnerUnit->GetUnitAbilitySystemComponent() : nullptr;

	switch (SkillRow->TriggerTiming)
	{
	case EBattleTriggerTiming::OnBattleStart:
		if (FlowComponent)
		{
			FlowComponent->OnBattleStarted.AddDynamic(this, &UCleanSoftTissueBattlePassiveGA::HandleBattleStarted);
			bSubscribedBattleStarted = true;
		}
		break;
	case EBattleTriggerTiming::OnRoundStart:
		if (FlowComponent)
		{
			FlowComponent->OnBattleRoundChanged.AddDynamic(this, &UCleanSoftTissueBattlePassiveGA::HandleRoundChanged);
			bSubscribedRoundChanged = true;
		}
		break;
	case EBattleTriggerTiming::OnBeforeAttack:
	case EBattleTriggerTiming::OnHit:
	case EBattleTriggerTiming::OnCrit:
	case EBattleTriggerTiming::OnDodge:
	case EBattleTriggerTiming::OnDamaged:
	case EBattleTriggerTiming::OnKill:
		if (AbilitySystemComponent)
		{
			SubscribedEventTag = CleanSoftTissueBattleGameplayTags::GetEventTagForTriggerTiming(SkillRow->TriggerTiming);
			if (SubscribedEventTag.IsValid())
			{
				GameplayEventHandle = AbilitySystemComponent->AddGameplayEventTagContainerDelegate(
					FGameplayTagContainer(SubscribedEventTag),
					FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(
						this, &UCleanSoftTissueBattlePassiveGA::HandleBattleGameplayEvent));
			}
		}
		break;
	case EBattleTriggerTiming::OnHpBelowThreshold:
		if (AbilitySystemComponent)
		{
			HpThresholdPercent = 0.5;
			for (const FBattleAtomicEffectSpec& Spec : SkillRow->AtomicEffects)
			{
				if (Spec.ConditionThresholdPercent > 0.0)
				{
					HpThresholdPercent = Spec.ConditionThresholdPercent;
					break;
				}
			}
			HpChangedHandle = AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
				UCleanSoftTissueBattleAttributeSet::GetHPAttribute()).AddUObject(
				this, &UCleanSoftTissueBattlePassiveGA::HandleHpChanged);
		}
		break;
	default:
		break;
	}
}

//能力移除时解绑所有已注册的监听句柄
void UCleanSoftTissueBattlePassiveGA::OnBattleAbilityRemoved()
{
	if (UCleanSoftTissueBattleFlowComponent* FlowComponent = GetBattleFlowComponent())
	{
		if (bSubscribedBattleStarted)
		{
			FlowComponent->OnBattleStarted.RemoveDynamic(this, &UCleanSoftTissueBattlePassiveGA::HandleBattleStarted);
		}
		if (bSubscribedRoundChanged)
		{
			FlowComponent->OnBattleRoundChanged.RemoveDynamic(this, &UCleanSoftTissueBattlePassiveGA::HandleRoundChanged);
		}
	}
	bSubscribedBattleStarted = false;
	bSubscribedRoundChanged = false;

	if (ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
	{
		if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = OwnerUnit->GetUnitAbilitySystemComponent())
		{
			if (GameplayEventHandle.IsValid() && SubscribedEventTag.IsValid())
			{
				AbilitySystemComponent->RemoveGameplayEventTagContainerDelegate(
					FGameplayTagContainer(SubscribedEventTag), GameplayEventHandle);
			}
			if (HpChangedHandle.IsValid())
			{
				AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
					UCleanSoftTissueBattleAttributeSet::GetHPAttribute()).Remove(HpChangedHandle);
			}
		}
	}
	GameplayEventHandle.Reset();
	HpChangedHandle.Reset();
	SubscribedEventTag = FGameplayTag();
}
//*******************************************************************生命周期钩子*******************************************************************//


//*******************************************************************触发*******************************************************************//
//通过宿主ASC激活本被动GA实例
void UCleanSoftTissueBattlePassiveGA::TriggerPassiveAbility()
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent =
		OwnerUnit ? OwnerUnit->GetUnitAbilitySystemComponent() : nullptr;
	if (!OwnerUnit || !AbilitySystemComponent || !CleanSoftTissueBattleHelper::IsUnitAlive(OwnerUnit))
	{
		return;
	}
	if (CurrentSpecHandle.IsValid())
	{
		AbilitySystemComponent->TryActivateAbility(CurrentSpecHandle, false);
	}
}
//*******************************************************************触发*******************************************************************//


//*******************************************************************时机监听*******************************************************************//
//响应开场广播
void UCleanSoftTissueBattlePassiveGA::HandleBattleStarted()
{
	TriggerPassiveAbility();
}

//响应回合开始广播
void UCleanSoftTissueBattlePassiveGA::HandleRoundChanged(int32 NewRound, int32 MaxRound)
{
	TriggerPassiveAbility();
}

//响应GAS原生战斗事件
void UCleanSoftTissueBattlePassiveGA::HandleBattleGameplayEvent(FGameplayTag EventTag,
	const FGameplayEventData* Payload)
{
	TriggerPassiveAbility();
}

//响应生命值变化，跌破阈值时激活被动
void UCleanSoftTissueBattlePassiveGA::HandleHpChanged(const FOnAttributeChangeData& ChangeData)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	if (!OwnerUnit || ChangeData.NewValue <= 0.0f)
	{
		return;
	}
	const double MaxHp = CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(
		OwnerUnit, UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute());
	if (MaxHp <= 0.0)
	{
		return;
	}
	const double HpRatio = static_cast<double>(ChangeData.NewValue) / MaxHp;
	if (HpRatio >= HpThresholdPercent)
	{
		//回到阈值以上重新武装，保证只在下穿边沿触发一次
		bHpThresholdArmed = true;
		return;
	}
	if (bHpThresholdArmed)
	{
		bHpThresholdArmed = false;
		TriggerPassiveAbility();
	}
}

//被事件触发激活后立即执行配置的原子效果或Lua钩子并结束自身
void UCleanSoftTissueBattlePassiveGA::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (TryHandleActivateByLua())
	{
		if (IsActive())
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		}
		return;
	}

	if (CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		ExecuteConfiguredAtomicEffects();
	}
	//被动GA不占用BattleFlow行动队列，直接结束自身即可
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
//*******************************************************************时机监听*******************************************************************//
