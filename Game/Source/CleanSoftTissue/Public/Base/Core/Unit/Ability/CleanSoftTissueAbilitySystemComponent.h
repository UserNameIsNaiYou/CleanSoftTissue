#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueAbilitySystemComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCleanSoftTissueAttributeChangedSignature,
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

//跨玩法通用GAS插座: 承载基础属性读取与三轨UI委托分发(零Gameplay依赖)
UCLASS(ClassGroup = (Unit))
class CLEANSOFTTISSUE_API UCleanSoftTissueAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:

	//读取包含Modifier影响的当前属性值, 无效属性返回0
	UFUNCTION(BlueprintCallable, Category = "GAS|Attributes")
	float GetAttributeValue(const FGameplayAttribute& Attribute) const;

	//按属性名读取当前数值(供Lua与UI读取属性而不暴露AttributeSet头文件)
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

	//在SpawnedAttributes中按属性名查找对应FGameplayAttribute
	bool FindAttributeByName(FName AttributeName, FGameplayAttribute& OutAttribute) const;

private:

	TMap<FGameplayAttribute, FDelegateHandle> WatchedAttributeHandles;
	TMap<FGameplayTag, FDelegateHandle> WatchedTagHandles;
};
