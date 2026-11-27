#include "Gameplay/Battle/Abilities/CleanSoftTissueBattleDeathGA.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

namespace
{
	const FName DeathAnimationName(TEXT("dead")); //死亡动作约定名
}

//构造使用基础死亡标签的通用技能
UCleanSoftTissueBattleDeathGA::UCleanSoftTissueBattleDeathGA()
{
	BaseActionTag = CleanSoftTissueBattleGameplayTags::CharacterBaseDead;
}

//校验死亡后按宿主类型决定是否触发整场胜负结算: 角色死亡通过TryStopBattle结算, 灵宠死亡仅退场继续流程
void UCleanSoftTissueBattleDeathGA::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	UCleanSoftTissueBattleComponent* UnitBattleComponent = GetBattleComponent();
	UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get();
	if (!UnitBattleComponent || !FlowComponent)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleDeathGA::ActivateAbility missing battle component or flow"));
		return;
	}

	if (UnitBattleComponent->IsAlive())
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleDeathGA::ActivateAbility battle unit is not dead"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		FlowComponent->TryStopBattle(TEXT("UnitNotDead"), EBattleEndReason::Error, EBattleTeam::Invalid);
		return;
	}

	if (ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
	{
		OwnerUnit->PlayAnimationByName(DeathAnimationName, false);
	}

	//灵宠死亡不触发整场战斗胜负结算, 仅正常结束本条行动让流程继续
	if (!UnitBattleComponent->ShouldTriggerBattleSettlementOnDeath())
	{
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleDeathGA::ActivateAbility non-character unit died without settlement"));
		FinishBattleAction();
		return;
	}

	//角色死亡则判定对面获胜, 胜负与原因必须在EndAbility之前算好
	const EBattleTeam Winner = UnitBattleComponent->GetBattleFaction() == EBattleTeam::Myself
		? EBattleTeam::Enemy : EBattleTeam::Myself;
	const EBattleEndReason EndReason = Winner == EBattleTeam::Myself ? EBattleEndReason::Success : EBattleEndReason::Fail;
	print(Battle, Display, TEXT("UCleanSoftTissueBattleDeathGA::ActivateAbility death settled winner=%d"), static_cast<int32>(Winner));

	//先结束自身再通过公开的TryStopBattle收口结算, 避免ReturnBattleResult暴露到public
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	FlowComponent->TryStopBattle(TEXT("UnitDied"), EndReason, Winner);
}
