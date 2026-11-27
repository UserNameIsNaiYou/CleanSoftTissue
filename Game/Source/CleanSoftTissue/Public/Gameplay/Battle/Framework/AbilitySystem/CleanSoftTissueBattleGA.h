#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueBattleGA.generated.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueBattleComponent;
class UCleanSoftTissueBattleFlowComponent;

//单次战斗技能基类, 提供技能身份, 宿主Unit访问, 战斗组件O(1)访问与统一结束出口
UCLASS(Abstract)
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleGA : public UGameplayAbility
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleGA();

	//初始化战斗技能实例的基础标签, 阵营实例标签, 流程弱引用与战斗组件弱引用
	void InitializeBattleAction(const FGameplayTag& InBaseActionTag, const FGameplayTag& InInstanceActionTag,
		UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent,
		UCleanSoftTissueBattleComponent* InBattleComponent);

	//获取不包含阵营的基础技能标签
	FGameplayTag GetBaseActionTag() const;

	//获取包含阵营的战斗单位技能实例标签
	FGameplayTag GetInstanceActionTag() const;

	//读取战斗单位当前属性速度作为技能排程速度
	float GetActionSpeed() const;

protected:

	//获取当前技能所属的通用Unit实体(用于触发Spine演出动画)
	ACleanSoftTissueUnit* GetOwnerUnit() const;

	//获取当前技能所属的战斗组件(O(1)缓存引用)
	UCleanSoftTissueBattleComponent* GetBattleComponent() const;

	//结束当前技能并通知流程组件继续排程
	void FinishBattleAction(bool bWasCancelled = false);

	UPROPERTY(EditDefaultsOnly, Category = "Battle") FGameplayTag BaseActionTag; //不含阵营的基础技能标签
	UPROPERTY(VisibleInstanceOnly, Category = "Battle") FGameplayTag InstanceActionTag; //当前单位实例的技能标签
	UPROPERTY() TWeakObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent; //所属战斗流程弱引用
	UPROPERTY() TWeakObjectPtr<UCleanSoftTissueBattleComponent> BattleComponent; //所属战斗组件弱引用
};
