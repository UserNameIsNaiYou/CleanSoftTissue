#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "CleanSoftTissueAbilitySystemComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCleanSoftTissueAttributeChangedSignature, FName, AttributeName, float, NewValue, float, OldValue);

//跨玩法通用GAS插座：只承载基础属性读取与属性变更委托（零Gameplay依赖）
UCLASS(ClassGroup = (Unit))
class CLEANSOFTTISSUE_API UCleanSoftTissueAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:

	//属性读取与监听
	UFUNCTION(BlueprintCallable, Category = "GAS|Attributes") float GetNumericAttributeByName(FName AttributeName) const; //按属性名读取当前数值
	UFUNCTION(BlueprintCallable, Category = "GAS|Attributes") void WatchAttributeByName(FName AttributeName); //按属性名注册变化监听
	UFUNCTION(BlueprintCallable, Category = "GAS|Events") void ClearWatchedAttributes(); //清理已注册的属性监听句柄
	//属性读取与监听

	//属性变更通知
	UPROPERTY(BlueprintAssignable, Category = "GAS|Events") FOnCleanSoftTissueAttributeChangedSignature OnAttributeValueChanged; //核心属性变动，参数为属性名与新旧值
	//属性变更通知

protected:

	//生命周期
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override; //销毁前清理监听句柄
	//生命周期

private:

	//监听实现
	void WatchAttribute(const FGameplayAttribute& Attribute); //注册属性变化监听，重复传入同一属性保持幂等
	bool FindAttributeByName(FName AttributeName, FGameplayAttribute& OutAttribute) const; //在SpawnedAttributes中按属性名查找对应FGameplayAttribute
	//监听实现

	//监听句柄
	TMap<FGameplayAttribute, FDelegateHandle> WatchedAttributeHandles = {};
	//监听句柄
};
