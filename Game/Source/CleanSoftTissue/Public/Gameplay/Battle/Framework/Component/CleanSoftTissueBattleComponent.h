#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayTagContainer.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueBattleComponent.generated.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueAbilitySystemComponent;
class UCleanSoftTissueBattleFlowComponent;

//战斗组件: Unit通用ASC的战斗GA扩展与BattleFlowComponent队列交互桥
UCLASS(ClassGroup = (Battle))
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleComponent();

	//销毁前解绑宿主动作委托, 卸载本局战斗GA并移除战中动态属性集
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//组件直接销毁(含未BeginPlay的无头场景)时执行同样的幂等清理
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

	//初始化战斗阵营, 单位身份标签, 双属性集数值, 独立Buff组件并按BattleSkillTags统一授技
	bool InitializeBattleUnit(EBattleTeam InBattleTeam, const FGameplayTag& InUnitTag,
		const FBattleUnitData& InUnitData, UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent);

	//按SkillTag查单表DT_Skill并向宿主ASC授予对应GA, 授予后触发GA自主入队或事件订阅
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool GrantBattleAbility(const FGameplayTag& SkillTag);

	//按记录的句柄定向取消并清除本局授予的全部战斗GA, 不影响非战斗ASC状态
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") void ClearBattleAbilities();

	//判断本单位本局是否已授予指定SkillTag的战斗GA
	UFUNCTION(BlueprintPure, Category = "Battle|Ability") bool HasBattleAbility(const FGameplayTag& SkillTag) const;

	//按SkillTag以O(1)查找句柄并通过宿主ASC激活对应战斗GA
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool TryActivateBattleAbilityByTag(const FGameplayTag& ActionTag);

	//按宿主当前速度把指定ActionTag排入战斗流程行动队列
	UFUNCTION(BlueprintCallable, Category = "Battle|Queue") bool QueueActionBySpeed(const FGameplayTag& ActionTag);

	//以立即出手方式把指定ActionTag插入战斗流程行动队列
	UFUNCTION(BlueprintCallable, Category = "Battle|Queue") bool QueueImmediateAction(const FGameplayTag& ActionTag);

	//通知战斗流程组件本单位指定ActionTag已执行完毕
	UFUNCTION(BlueprintCallable, Category = "Battle|Queue") void NotifyActionFinished(const FGameplayTag& ActionTag);

	//获取宿主通用Unit实体
	UFUNCTION(BlueprintPure, Category = "Battle") ACleanSoftTissueUnit* GetOwnerUnit() const;

	//获取宿主通用ASC
	UFUNCTION(BlueprintPure, Category = "Battle") UCleanSoftTissueAbilitySystemComponent* GetAbilitySystemComponent() const;

	//获取所属战斗流程组件
	UFUNCTION(BlueprintPure, Category = "Battle") UCleanSoftTissueBattleFlowComponent* GetBattleFlowComponent() const;

	//获取所属战斗阵营
	UFUNCTION(BlueprintPure, Category = "Battle") EBattleTeam GetBattleTeam() const;

	//获取本单位在BattleFlowComponent中的身份标签
	UFUNCTION(BlueprintPure, Category = "Battle") FGameplayTag GetUnitTag() const;

private:

	//幂等回收宿主动作委托, 本局战斗GA与战中动态属性集
	void CleanupBattleState();

	//确保宿主ASC上的Unit面板属性集与Battle动态属性集就绪并写入初始数值
	bool InitializeUnitAndBattleAttributes(const FBattleAttributeValues& Attributes);

	UPROPERTY() TWeakObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent; //所属战斗流程弱引用
	TMap<FGameplayTag, FGameplayAbilitySpecHandle> BattleAbilityHandlesByTag; //SkillTag到GA句柄的O(1)索引
	FGameplayTag UnitTag; //本单位在Flow中的身份标签
	EBattleTeam BattleTeam = EBattleTeam::Invalid; //所属战斗阵营
};
