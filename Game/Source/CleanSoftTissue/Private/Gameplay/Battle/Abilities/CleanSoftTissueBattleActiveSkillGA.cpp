#include "Gameplay/Battle/Abilities/CleanSoftTissueBattleActiveSkillGA.h"

#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"

//*******************************************************************技能激活*******************************************************************//
//构造使用基础大招标签的通用技能
UCleanSoftTissueBattleActiveSkillGA::UCleanSoftTissueBattleActiveSkillGA()
{
	BaseActionTag = CleanSoftTissueBattleGameplayTags::CharacterBaseSkill;
}
//*******************************************************************技能激活*******************************************************************//


//*******************************************************************生命周期钩子*******************************************************************//
//授予后绑定Energy属性变化与回合推进监听，满能时自主立即插队
void UCleanSoftTissueBattleActiveSkillGA::OnDefaultBattleAbilityGranted()
{
	if (ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
	{
		if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = OwnerUnit->GetUnitAbilitySystemComponent())
		{
			EnergyChangedHandle = AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
				UCleanSoftTissueBattleAttributeSet::GetEnergyAttribute()).AddUObject(
				this, &UCleanSoftTissueBattleActiveSkillGA::HandleEnergyChanged);
		}
	}
	if (UCleanSoftTissueBattleFlowComponent* FlowComponent = GetBattleFlowComponent())
	{
		FlowComponent->OnBattleRoundChanged.AddDynamic(
			this, &UCleanSoftTissueBattleActiveSkillGA::HandleRoundChanged);
	}
	TryQueueUltIfReady();
}

//能力移除时解绑属性与回合监听
void UCleanSoftTissueBattleActiveSkillGA::OnBattleAbilityRemoved()
{
	if (EnergyChangedHandle.IsValid())
	{
		if (ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
		{
			if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = OwnerUnit->GetUnitAbilitySystemComponent())
			{
				AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
					UCleanSoftTissueBattleAttributeSet::GetEnergyAttribute()).Remove(EnergyChangedHandle);
			}
		}
		EnergyChangedHandle.Reset();
	}
	if (UCleanSoftTissueBattleFlowComponent* FlowComponent = GetBattleFlowComponent())
	{
		FlowComponent->OnBattleRoundChanged.RemoveDynamic(
			this, &UCleanSoftTissueBattleActiveSkillGA::HandleRoundChanged);
	}
}
//*******************************************************************生命周期钩子*******************************************************************//


//*******************************************************************能量监听*******************************************************************//
//响应Energy属性变化，满能时立即插队
void UCleanSoftTissueBattleActiveSkillGA::HandleEnergyChanged(const FOnAttributeChangeData& ChangeData)
{
	if (ChangeData.NewValue >= ChangeData.OldValue)
	{
		TryQueueUltIfReady();
	}
}

//响应回合推进：兜底处理曾被眩晕跳过但仍满能量的大招再次插队
void UCleanSoftTissueBattleActiveSkillGA::HandleRoundChanged(int32 NewRound, int32 MaxRound)
{
	TryQueueUltIfReady();
}

//读取大招释放所需能量门槛
double UCleanSoftTissueBattleActiveSkillGA::ResolveRequiredEnergy() const
{
	if (const FSkillConfigRow* SkillRow = CleanSoftTissueBattleHelper::FindSkillRowByTag(
		GetBattleFlowComponent(), InstanceActionTag))
	{
		if (SkillRow->EnergyCost > 0)
		{
			return static_cast<double>(SkillRow->EnergyCost);
		}
	}
	if (const ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
	{
		const double MaxEnergy = CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(
			OwnerUnit, UCleanSoftTissueBattleAttributeSet::GetMaxEnergyAttribute());
		if (MaxEnergy > 0.0)
		{
			return MaxEnergy;
		}
	}
	return static_cast<double>(CleanSoftTissueBattleRule::DefaultMaxEnergy);
}

//检查能量是否达到施法门槛并立即插队
void UCleanSoftTissueBattleActiveSkillGA::TryQueueUltIfReady()
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	if (!OwnerUnit || !CleanSoftTissueBattleHelper::IsUnitAlive(OwnerUnit))
	{
		return;
	}

	const double RequiredEnergy = ResolveRequiredEnergy();
	const double CurrentEnergy = CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(
		OwnerUnit, UCleanSoftTissueBattleAttributeSet::GetEnergyAttribute());
	if (RequiredEnergy > 0.0 && CurrentEnergy + 0.0001 >= RequiredEnergy)
	{
		QueueImmediateAction();
	}
}

//校验能量与存活后执行一次主动大招
void UCleanSoftTissueBattleActiveSkillGA::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (TryHandleActivateByLua())
	{
		return;
	}

	ACleanSoftTissueUnit* CasterUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();
	if (!CasterUnit || !TargetUnit
		|| !CleanSoftTissueBattleHelper::IsUnitAlive(CasterUnit)
		|| !CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit))
	{
		FinishBattleAction(true);
		return;
	}
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleActiveSkillGA::ActivateAbility commit failed"));
		FinishBattleAction(true);
		return;
	}

	//眩晕跳过：保留能量并不重排普攻（普攻独立在队列中），下一回合兜底再次插队
	if (TrySkipByStun(false))
	{
		return;
	}

	if (!TickOwnerActionBuffs())
	{
		FinishBattleAction(true);
		return;
	}

	//扣除能量：清零释放大招，本次行动不再充能
	if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = CasterUnit->GetUnitAbilitySystemComponent())
	{
		const double RequiredEnergy = ResolveRequiredEnergy();
		const double CurrentEnergy = CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(
			CasterUnit, UCleanSoftTissueBattleAttributeSet::GetEnergyAttribute());
		const double RemainingEnergy = FMath::Max(0.0, CurrentEnergy - RequiredEnergy);
		AbilitySystemComponent->SetNumericAttributeBase(
			UCleanSoftTissueBattleAttributeSet::GetEnergyAttribute(), static_cast<float>(RemainingEnergy));
	}

	ECleanSoftTissueUnitAnimSlot AnimationSlot = ECleanSoftTissueUnitAnimSlot::Skill;
	if (const FSkillConfigRow* SkillRow = CleanSoftTissueBattleHelper::FindSkillRowByTag(
		GetBattleFlowComponent(), InstanceActionTag))
	{
		AnimationSlot = SkillRow->AnimationSlot;
	}
	BeginActionAnimation(AnimationSlot);
}
//*******************************************************************能量监听*******************************************************************//


//*******************************************************************结算钩子*******************************************************************//
//打击帧到达：按SkillTag结算大招全部原子效果
void UCleanSoftTissueBattleActiveSkillGA::OnHitFrameReached()
{
	ACleanSoftTissueUnit* CasterUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();
	if (!CasterUnit || !TargetUnit
		|| !CleanSoftTissueBattleHelper::IsUnitAlive(CasterUnit)
		|| !CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit))
	{
		return;
	}
	ExecuteConfiguredAtomicEffects();
}

//动作播完：直接收口，普攻仍在速度队列中独立推进
void UCleanSoftTissueBattleActiveSkillGA::OnActionAnimationComplete()
{
	FinishBattleAction();
}
//*******************************************************************结算钩子*******************************************************************//
