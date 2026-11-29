#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillTypes.h"
#include "CleanSoftTissueBattleBuffComponent.generated.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueAbilitySystemComponent;
class UCleanSoftTissueBattleAttributeSet;
class UCleanSoftTissueBattleFlowComponent;

//独立战斗回合制Buff组件: 承接Infinite GE属性增减益, 状态控制标签与回合/出手寿命推进
UCLASS(ClassGroup = (Battle))
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleBuffComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleBuffComponent();

	//销毁前解绑流程与死亡委托并卸载全部Buff GE
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//组件直接销毁(含未BeginPlay的无头场景)时执行同样的幂等清理
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

	//绑定战斗流程回合推进与宿主死亡通知
	void Initialize(UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent);

	//施加一条Buff, 同BuffID按刷新策略与叠层上限合并, 属性幅度由Infinite GE承载
	UFUNCTION(BlueprintCallable, Category = "Battle|Buff") bool ApplyBuff(const FBattleBuffInstance& BuffInstance);

	//按BuffID移除一条Buff并卸载其GE
	UFUNCTION(BlueprintCallable, Category = "Battle|Buff") bool RemoveBuff(int32 BuffId);

	//读取指定Buff的运行时实例, 不存在返回空
	const FBattleBuffInstance* FindBuff(int32 BuffId) const;

	//推进Buff寿命: 扣减到期条目并收集本次应当结算的持续效果
	void AdvanceBuffTimers(EBattleBuffTickTiming Timing, TArray<FBattleBuffInstance>& OutDueDots);

	//消耗一层指定状态Buff, 用于眩晕跳过出手后自动清控
	UFUNCTION(BlueprintCallable, Category = "Battle|Buff") bool ConsumeStateBuff(const FGameplayTag& StateTag);

	//判断宿主ASC是否持有指定状态标签
	UFUNCTION(BlueprintPure, Category = "Battle|Buff") bool HasStateTag(const FGameplayTag& StateTag) const;

	//清理本场战斗残留的全部Buff与GE
	UFUNCTION(BlueprintCallable, Category = "Battle|Buff") void ClearBattleBuffs();

private:

	//获取宿主通用Unit实体
	ACleanSoftTissueUnit* GetOwnerUnit() const;

	//获取宿主通用ASC
	UCleanSoftTissueAbilitySystemComponent* GetAbilitySystemComponent() const;

	//响应流程回合推进: 执行RoundStart阶段Buff递减与DoT结算
	UFUNCTION() void HandleRoundChanged(int32 NewRound, int32 MaxRound);

	//响应宿主死亡通知: 清理残留Buff
	void HandleUnitDied(UCleanSoftTissueBattleAttributeSet* DeadAttributeSet);

	//解绑流程与属性集委托
	void UnbindLifecycleDelegates();

	//把一条Infinite属性增减益GE挂到宿主ASC, 返回句柄
	FActiveGameplayEffectHandle ApplyStatBuffEffect(const FBattleBuffInstance& BuffInstance);

	//卸载Buff实例持有的GE句柄
	void RemoveBuffEffect(FBattleBuffInstance& BuffInstance);

	UPROPERTY() TWeakObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent; //所属战斗流程弱引用
	TMap<int32, FBattleBuffInstance> ActiveBuffs; //BuffID到运行时实例的O(1)索引
};
