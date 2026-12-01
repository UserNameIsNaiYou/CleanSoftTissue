#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Components/ActorComponent.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueBattleComponent.generated.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueAbilitySystemComponent;
class UCleanSoftTissueBattleFlowComponent;

//应用回合制GE的可选控制参数(周期时机, 持续回合, 续期策略与周期DoT结算配置)
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FTurnBasedEffectSpecOptions
{
	GENERATED_BODY()

	UPROPERTY()
	FGameplayTag TickPhaseTag;

	UPROPERTY()
	int32 DurationTurns = 0;

	UPROPERTY()
	bool bRefreshDuration = true;

	UPROPERTY()
	bool bExtendDurationIfPresent = false;

	UPROPERTY()
	bool bIgnoreIfPresent = false;

	UPROPERTY()
	FGameplayEffectSpecHandle PeriodicEffectSpecHandle;

	UPROPERTY()
	FGameplayTag PeriodicCueTag;

	UPROPERTY()
	FGameplayTagContainer PeriodicCueSourceTags;

	UPROPERTY()
	TArray<FGameplayAttribute> PeriodicCueDeltaAttributes;
};

//挂在BattleComponent上的回合制GE跟踪条目: GAS持有实际属性修改与Tag状态, 此结构只记剩余回合与周期执行Spec
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FTurnBasedEffectEntry
{
	GENERATED_BODY()

	FActiveGameplayEffectHandle ActiveHandle;

	UPROPERTY()
	TObjectPtr<const UGameplayEffect> EffectDefinition = nullptr;

	UPROPERTY()
	FGameplayTagContainer GrantedTags;

	UPROPERTY()
	FGameplayTag TickPhaseTag;

	UPROPERTY()
	int32 RemainingTurns = 0;

	UPROPERTY()
	FGameplayEffectSpecHandle PeriodicEffectSpecHandle;

	UPROPERTY()
	FGameplayTag PeriodicCueTag;

	UPROPERTY()
	FGameplayTagContainer PeriodicCueSourceTags;

	UPROPERTY()
	TArray<FGameplayAttribute> PeriodicCueDeltaAttributes;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FCleanSoftTissueBattleFeedbackSignature,
	FGameplayTag,
	FeedbackTag,
	float,
	Magnitude,
	const FGameplayTagContainer&,
	SourceFlags);

//战斗组件: 负责战中动态属性集, 战斗GA授予与清理, 回合制GE追踪及BattleFlowComponent队列交互
UCLASS(ClassGroup = (Battle))
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleComponent();

	//销毁前卸载本局战斗GA, 回合制GE与战中动态属性集
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//组件直接销毁(含未BeginPlay的无头场景)时执行同样的幂等清理
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

	//初始化战斗阵营, 单位身份标签, 双属性集数值并按BattleSkillTags统一授技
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

	//向宿主ASC应用受回合数控制的GE并按Options处理叠加, 续期或周期结算
	FActiveGameplayEffectHandle ApplyOrRefreshTurnGameplayEffect(
		const FGameplayEffectSpecHandle& EffectSpecHandle,
		const FTurnBasedEffectSpecOptions& Options);

	//推进指定TickPhaseTag下的全部回合制GE: 触发周期Effect并扣减剩余回合, 到期后从GAS移除
	void AdvanceTurnEffects(const FGameplayTag& TickPhaseTag);

	//按授予Tag消耗指定回合数(例如眩晕跳过出手后消耗1回合), 返回是否成功找到并消耗
	bool ConsumeTurnEffectByTag(const FGameplayTag& GrantedTag, int32 TurnsToConsume = 1);

	//查询持有指定GrantedTag的回合制GE剩余回合数(永久返回-1, 不存在返回0)
	int32 GetRemainingTurnsByTag(const FGameplayTag& GrantedTag) const;

	//清理全部受跟踪的回合制GE并从GAS移除对应ActiveEffect
	void ClearAllTurnEffects();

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

	//按单位Actor取其挂载的战斗组件, 供Lua与外部模块安全取用
	UFUNCTION(BlueprintPure, Category = "Battle|Feedback") static UCleanSoftTissueBattleComponent* FindBattleComponent(
		const AActor* UnitActor);

	//判断本次反馈的来源修饰标记中是否包含指定Tag
	UFUNCTION(BlueprintPure, Category = "Battle|Feedback") static bool DoesFeedbackHaveFlagByName(
		const FGameplayTagContainer& SourceFlags, FName FlagTagName);

	//派发一次战斗瞬态表现反馈(飘字, 战报), 由HUD绑定OnBattleFeedback消费
	void EmitBattleFeedback(const FGameplayTag& FeedbackTag, float Magnitude,
		const FGameplayTagContainer& SourceFlags = FGameplayTagContainer());

	//战斗瞬态表现输出委托: (FeedbackTag, Magnitude, SourceFlags)
	UPROPERTY(BlueprintAssignable, Category = "Battle|Feedback")
	FCleanSoftTissueBattleFeedbackSignature OnBattleFeedback;

private:

	//幂等回收本局战斗GA, 回合制GE与战中动态属性集
	void CleanupBattleState();

	//确保宿主ASC上的Unit面板属性集与Battle动态属性集就绪并写入初始数值
	bool InitializeUnitAndBattleAttributes(const FBattleAttributeValues& Attributes);

	//确保已向宿主ASC注册ActiveGameplayEffect移除监听, 用于驱散或外部移除时同步清理条目
	void EnsureRemovedDelegateBound(UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent);

	//解绑ActiveGameplayEffect移除监听
	void UnbindRemovedDelegate();

	//当GAS移除任意ActiveGameplayEffect时回收对应的回合追踪条目
	void HandleActiveGameplayEffectRemoved(const FActiveGameplayEffect& RemovedEffect);

	//触发单个回合制GE的周期Effect并按需发射表现Cue
	void TriggerPeriodicEffectForEntry(const FTurnBasedEffectEntry& Entry);

	//按EffectDefinition或GrantedTags查找已激活的回合追踪条目索引
	int32 FindExistingTurnEntryIndex(const FGameplayEffectSpec& EffectSpec) const;

	//按ActiveHandle查找回合追踪条目索引
	int32 FindTurnEntryIndexByHandle(const FActiveGameplayEffectHandle& ActiveHandle) const;

	//提取Spec授予的Tag集合(Definition授予与Spec动态授予合并)
	static FGameplayTagContainer CollectGrantedTagsFromSpec(const FGameplayEffectSpec& EffectSpec);

	//判断已跟踪条目与新Spec是否指向同一类状态或同一Buff定义
	static bool DoesEntryMatchSpec(const FTurnBasedEffectEntry& Entry, const FGameplayEffectSpec& EffectSpec,
		const FGameplayTagContainer& SpecGrantedTags);

	UPROPERTY() TWeakObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent; //所属战斗流程弱引用
	TMap<FGameplayTag, FGameplayAbilitySpecHandle> BattleAbilityHandlesByTag; //SkillTag到GA句柄的O(1)索引
	UPROPERTY(Transient) TArray<FTurnBasedEffectEntry> TurnTrackedEffects; //战中受回合数控制的GE追踪表
	TWeakObjectPtr<UCleanSoftTissueAbilitySystemComponent> BoundRemovedAsc; //已绑定移除委托的ASC弱引用
	FDelegateHandle EffectRemovedDelegateHandle; //ActiveGameplayEffect移除委托句柄
	FGameplayTag UnitTag; //本单位在Flow中的身份标签
	EBattleTeam BattleTeam = EBattleTeam::Invalid; //所属战斗阵营
	bool bClearingTurnEffects = false; //防止批量清空时移除回调重入修改数组
};
