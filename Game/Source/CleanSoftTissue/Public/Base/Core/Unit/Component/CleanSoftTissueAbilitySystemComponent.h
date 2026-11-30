#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueAbilitySystemComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FOnCleanSoftTissueAttributeChangedSignature,
	FName,
	AttributeName,
	float,
	NewValue,
	float,
	OldValue);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnCleanSoftTissueGameplayTagChangedSignature,
	FGameplayTag,
	Tag,
	int32,
	NewCount);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnCleanSoftTissueGameplayCueSignature,
	FGameplayTag,
	CueTag,
	const FGameplayCueParameters&,
	Parameters);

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

//挂载在ASC上的回合制GE跟踪条目: GAS持有实际属性修改与Tag状态, 此结构只记剩余回合与周期执行Spec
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

//跨玩法通用GAS插座: 承载GE叠加, 回合制GE生命周期管理与三轨UI委托分发(零Gameplay依赖)
UCLASS(ClassGroup = (Unit))
class CLEANSOFTTISSUE_API UCleanSoftTissueAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:

	//读取包含Modifier影响的当前属性值, 无效属性返回0
	UFUNCTION(BlueprintCallable, Category = "GAS|Attributes")
	float GetAttributeValue(const FGameplayAttribute& Attribute) const;

	//按属性名读取当前数值(供Lua与UI读取HP, Shield, Energy等属性而不暴露AttributeSet头文件)
	UFUNCTION(BlueprintCallable, Category = "GAS|Attributes")
	float GetNumericAttributeByName(FName AttributeName) const;

	//注册属性变化监听, 变动时通过OnAttributeValueChanged广播
	UFUNCTION(BlueprintCallable, Category = "GAS|Attributes")
	void WatchAttribute(const FGameplayAttribute& Attribute);

	//按属性名注册变化监听, 避免Lua手动构造FGameplayAttribute
	UFUNCTION(BlueprintCallable, Category = "GAS|Attributes")
	void WatchAttributeByName(FName AttributeName);

	//注册Tag计数变化监听, 变动时通过OnGameplayTagChanged广播
	UFUNCTION(BlueprintCallable, Category = "GAS|Tags")
	void WatchGameplayTag(const FGameplayTag& Tag);

	//按Tag名注册计数变化监听
	UFUNCTION(BlueprintCallable, Category = "GAS|Tags")
	void WatchGameplayTagByName(FName TagName);

	//读取指定Tag当前引用计数
	UFUNCTION(BlueprintCallable, Category = "GAS|Tags")
	int32 GetTagCount(const FGameplayTag& Tag) const;

	//判断本机GameplayCue参数中是否包含指定修饰标记Tag
	UFUNCTION(BlueprintPure, Category = "GAS|Cue")
	static bool DoesCueHaveSourceTag(const FGameplayCueParameters& Parameters, const FGameplayTag& FlagTag);

	//按Tag名判断GameplayCue参数中是否包含指定修饰标记
	UFUNCTION(BlueprintPure, Category = "GAS|Cue")
	static bool DoesCueHaveSourceTagByName(const FGameplayCueParameters& Parameters, FName FlagTagName);

	//在单机本地派发一次瞬时表现Cue, 通知已绑定的HUD播放飘字或特效
	UFUNCTION(BlueprintCallable, Category = "GAS|Cue")
	void ExecuteLocalGameplayCue(const FGameplayTag& CueTag, const FGameplayCueParameters& Parameters);

	//清理已注册的GAS原生属性与Tag监听句柄
	UFUNCTION(BlueprintCallable, Category = "GAS|Events")
	void ClearWatchedSignals();

	//向自身应用受回合数控制的GE并按Options处理叠加, 续期或周期结算
	FActiveGameplayEffectHandle ApplyOrRefreshTurnGameplayEffect(
		const FGameplayEffectSpecHandle& EffectSpecHandle,
		const FTurnBasedEffectSpecOptions& Options);

	//推进指定TickPhaseTag下的全部回合制GE: 触发周期Effect并扣减剩余回合, 到期后从GAS移除
	void AdvanceTurnEffects(const FGameplayTag& TickPhaseTag);

	//按授予Tag消耗1回合持续时间(例如眩晕跳过出手后消耗1回合), 返回是否成功找到并消耗
	bool ConsumeTurnEffectByTag(const FGameplayTag& GrantedTag, int32 TurnsToConsume = 1);

	//查询持有指定GrantedTag的回合制GE剩余回合数(永久返回-1, 不存在返回0)
	int32 GetRemainingTurnsByTag(const FGameplayTag& GrantedTag) const;

	//清理全部受跟踪的回合制GE并从GAS移除对应ActiveEffect
	void ClearAllTurnEffects();

	//三轨UI数据输出委托Track 1: 核心属性变动(AttributeName, NewValue, OldValue)
	UPROPERTY(BlueprintAssignable, Category = "GAS|Events")
	FOnCleanSoftTissueAttributeChangedSignature OnAttributeValueChanged;

	//三轨UI数据输出委托Track 2: 状态与控制Tag计数变动(Tag, NewCount)
	UPROPERTY(BlueprintAssignable, Category = "GAS|Events")
	FOnCleanSoftTissueGameplayTagChangedSignature OnGameplayTagChanged;

	//三轨UI数据输出委托Track 3: 瞬时战斗表现Cue(CueTag, Parameters)
	UPROPERTY(BlueprintAssignable, Category = "GAS|Events")
	FOnCleanSoftTissueGameplayCueSignature OnGameplayCueExecuted;

protected:

	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:

	//确保已向GAS注册ActiveGameplayEffect移除监听, 用于驱散或外部移除时同步清理条目
	void EnsureRemovedDelegateBound();

	//当GAS移除任意ActiveGameplayEffect时回收对应的回合追踪条目
	void HandleActiveGameplayEffectRemoved(const FActiveGameplayEffect& RemovedEffect);

	//触发单个回合制GE的周期Effect并按需发射表现Cue
	void TriggerPeriodicEffectForEntry(const FTurnBasedEffectEntry& Entry);

	//在SpawnedAttributes中按属性名查找对应FGameplayAttribute
	bool FindAttributeByName(FName AttributeName, FGameplayAttribute& OutAttribute) const;

	//按EffectDefinition或GrantedTags查找已激活的回合追踪条目索引
	int32 FindExistingTurnEntryIndex(const FGameplayEffectSpec& EffectSpec) const;

	//按ActiveHandle查找回合追踪条目索引
	int32 FindTurnEntryIndexByHandle(const FActiveGameplayEffectHandle& ActiveHandle) const;

	//提取Spec授予的Tag集合(Definition授予与Spec动态授予合并)
	static FGameplayTagContainer CollectGrantedTagsFromSpec(const FGameplayEffectSpec& EffectSpec);

	//判断已跟踪条目与新Spec是否指向同一类状态或同一Buff定义
	static bool DoesEntryMatchSpec(const FTurnBasedEffectEntry& Entry, const FGameplayEffectSpec& EffectSpec,
		const FGameplayTagContainer& SpecGrantedTags);

private:

	UPROPERTY(Transient)
	TArray<FTurnBasedEffectEntry> TurnTrackedEffects;

	TMap<FGameplayAttribute, FDelegateHandle> WatchedAttributeHandles;
	TMap<FGameplayTag, FDelegateHandle> WatchedTagHandles;
	FDelegateHandle EffectRemovedDelegateHandle;
	bool bClearingTurnEffects = false;
};
