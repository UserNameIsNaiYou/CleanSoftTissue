#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"

#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

//构造本地逐单位实例化的单次战斗技能
UCleanSoftTissueBattleGA::UCleanSoftTissueBattleGA()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
}

//初始化战斗技能实例的基础标签, 阵营实例标签, 流程弱引用与战斗组件弱引用
void UCleanSoftTissueBattleGA::InitializeBattleAction(const FGameplayTag& InBaseActionTag,
	const FGameplayTag& InInstanceActionTag, UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent,
	UCleanSoftTissueBattleComponent* InBattleComponent)
{
	BaseActionTag = InBaseActionTag;
	InstanceActionTag = InInstanceActionTag;
	BattleFlowComponent = InBattleFlowComponent;
	BattleComponent = InBattleComponent;
}

//获取不包含阵营的基础技能标签
FGameplayTag UCleanSoftTissueBattleGA::GetBaseActionTag() const
{
	return BaseActionTag;
}

//获取包含阵营的战斗单位技能实例标签
FGameplayTag UCleanSoftTissueBattleGA::GetInstanceActionTag() const
{
	return InstanceActionTag;
}

//读取战斗单位当前属性速度作为技能排程速度
float UCleanSoftTissueBattleGA::GetActionSpeed() const
{
	const UCleanSoftTissueBattleComponent* UnitBattleComponent = GetBattleComponent();
	return UnitBattleComponent ? UnitBattleComponent->GetSpeed() : 0.0f;
}

//获取当前技能所属的通用Unit实体
ACleanSoftTissueUnit* UCleanSoftTissueBattleGA::GetOwnerUnit() const
{
	return Cast<ACleanSoftTissueUnit>(GetAvatarActorFromActorInfo());
}

//获取当前技能所属的战斗组件, 优先走O(1)缓存
UCleanSoftTissueBattleComponent* UCleanSoftTissueBattleGA::GetBattleComponent() const
{
	if (UCleanSoftTissueBattleComponent* CachedComponent = BattleComponent.Get())
	{
		return CachedComponent;
	}
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	return OwnerUnit ? OwnerUnit->FindComponentByClass<UCleanSoftTissueBattleComponent>() : nullptr;
}

//结束当前技能并把续排交给流程组件
void UCleanSoftTissueBattleGA::FinishBattleAction(bool bWasCancelled)
{
	//先取出流程组件, 战斗组件, 阵营, 单位与标签, EndAbility之后技能实例可能连同单位一起被销毁
	UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get();
	UCleanSoftTissueBattleComponent* UnitBattleComponent = GetBattleComponent();
	const EBattleTeam FinishedBattleTeam = UnitBattleComponent ? UnitBattleComponent->GetBattleFaction() : EBattleTeam::Invalid;
	ACleanSoftTissueUnit* FinishedUnit = GetOwnerUnit();
	const FGameplayTag FinishedActionTag = InstanceActionTag;
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bWasCancelled);
	if (FlowComponent && FinishedUnit)
	{
		FlowComponent->BattleActionFinished(FinishedBattleTeam, FinishedUnit, FinishedActionTag);
	}
}
