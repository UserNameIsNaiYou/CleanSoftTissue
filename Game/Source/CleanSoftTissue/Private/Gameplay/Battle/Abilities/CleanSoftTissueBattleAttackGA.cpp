#include "Gameplay/Battle/Abilities/CleanSoftTissueBattleAttackGA.h"

#include "AbilitySystemComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Character/CleanSoftTissueCharacter.h"
#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageGE.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

namespace
{
	const FName AttackAnimationName(TEXT("attack")); //普攻动作约定名
}

//构造使用基础普攻标签的通用技能, 并在普攻结束后自行续排下一次普攻
UCleanSoftTissueBattleAttackGA::UCleanSoftTissueBattleAttackGA()
{
	BaseActionTag = CleanSoftTissueBattleGameplayTags::CharacterBaseNormal;
}

//校验对手并通过现有DamageGE执行一次普通攻击
void UCleanSoftTissueBattleAttackGA::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	UCleanSoftTissueBattleComponent* AttackerComponent = GetBattleComponent();

	//目标单位关系只从流程组件查询, 战斗组件不再缓存敌方引用
	UCleanSoftTissueBattleFlowComponent* OwningFlowComponent = BattleFlowComponent.Get();
	const EBattleTeam TargetTeam = AttackerComponent
		? GetOppositeFaction(AttackerComponent->GetBattleFaction()) : EBattleTeam::Invalid;
	ACleanSoftTissueUnit* TargetUnit = OwningFlowComponent ? OwningFlowComponent->GetTeamCharacter(TargetTeam) : nullptr;
	UCleanSoftTissueBattleComponent* TargetComponent = TargetUnit
		? TargetUnit->FindComponentByClass<UCleanSoftTissueBattleComponent>() : nullptr;
	UAbilitySystemComponent* SourceASC = AttackerComponent ? AttackerComponent->GetAbilitySystemComponent() : nullptr;
	UAbilitySystemComponent* TargetASC = TargetUnit ? TargetUnit->GetAbilitySystemComponent() : nullptr;
	if (!AttackerComponent || !AttackerComponent->IsAlive() || !TargetComponent || !TargetComponent->IsAlive()
		|| !SourceASC || !TargetASC)
	{
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleAttackGA::ActivateAbility skip attack for dead or invalid unit"));
		FinishBattleAction(true);
		return;
	}
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleAttackGA::ActivateAbility commit failed"));
		FinishBattleAction(true);
		return;
	}

	//若已装配Spine骨骼则触发普攻表现动画, 未装配时静默跳过以保证纯逻辑测试畅通
	if (ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
	{
		OwnerUnit->PlayAnimationByName(AttackAnimationName, false);
	}

	FGameplayEffectContextHandle EffectContext = SourceASC->MakeEffectContext();
	FGameplayEffectSpecHandle EffectSpec = SourceASC->MakeOutgoingSpec(
		UCleanSoftTissueBattleDamageGE::StaticClass(), 1.0f, EffectContext);
	if (!EffectSpec.Data.IsValid())
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleAttackGA::ActivateAbility effect spec creation failed"));
		FinishBattleAction(true);
		return;
	}

	EffectSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleEffectData::DamageMultiplier,
		FMath::Max(0.01f, DamageMultiplier));
	TargetASC->ApplyGameplayEffectSpecToSelf(*EffectSpec.Data.Get());
	const UCleanSoftTissueBattleAttributeSet* TargetAttributes = TargetComponent->GetAttributeSet();
	const double Damage = TargetAttributes ? TargetAttributes->GetIncomingDamage() : 0.0;
	print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleAttackGA::ActivateAbility damage=%.0f"), Damage);

	//攻击方仍存活时自行续排下一次普攻, 保持FlowComponent::BattleActionFinished纯粹驱动下一条队列
	if (UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get())
	{
		ACleanSoftTissueUnit* AttackerUnit = AttackerComponent->GetOwnerUnit();
		if (AttackerUnit && AttackerComponent->IsAlive())
		{
			FlowComponent->AddActionQueue(AttackerComponent->GetBattleFaction(), AttackerUnit,
				InstanceActionTag, false, AttackerComponent->GetSpeed());
		}
	}

	FinishBattleAction();
}
