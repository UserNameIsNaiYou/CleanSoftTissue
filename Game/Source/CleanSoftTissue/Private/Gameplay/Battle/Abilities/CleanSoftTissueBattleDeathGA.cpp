#include "Gameplay/Battle/Abilities/CleanSoftTissueBattleDeathGA.h"

#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillSubsystem.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

//构造使用基础死亡标签的通用技能
UCleanSoftTissueBattleDeathGA::UCleanSoftTissueBattleDeathGA()
{
	BaseActionTag = CleanSoftTissueBattleGameplayTags::CharacterBaseDead;
}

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

//响应宿主死亡通知: 自主立即插队执行死亡结算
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
	UCleanSoftTissueBattleSkillSubsystem* SkillSubsystem = GetSkillSubsystem();
	if (!OwnerUnit || !UnitBattleComponent || !SkillSubsystem)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleDeathGA::ActivateAbility missing battle context"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (SkillSubsystem->IsUnitAlive(OwnerUnit))
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleDeathGA::ActivateAbility battle unit is not dead"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		StopBattleFromAbility(TEXT("UnitNotDead"), EBattleEndReason::Error, EBattleTeam::Invalid);
		return;
	}

	//死亡动作播完定格末帧, 单位保留在舞台上等待结算界面
	OwnerUnit->PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot::Death, false);

	//先算好胜负并结束自身, 再由Flow统一收口结算
	const EBattleTeam Winner = GetOppositeFaction(UnitBattleComponent->GetBattleTeam());
	const EBattleEndReason EndReason = Winner == EBattleTeam::Myself ? EBattleEndReason::Success : EBattleEndReason::Fail;
	print(Battle, Display, TEXT("UCleanSoftTissueBattleDeathGA::ActivateAbility death settled winner=%d"), static_cast<int32>(Winner));

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	StopBattleFromAbility(TEXT("UnitDied"), EndReason, Winner);
}
