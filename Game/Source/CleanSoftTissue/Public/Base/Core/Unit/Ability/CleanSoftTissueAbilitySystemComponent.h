#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "CleanSoftTissueAbilitySystemComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCleanSoftTissueAttributeChangedSignature, FName, AttributeName, float, NewValue, float, OldValue);

//跨玩法通用GAS插座: 只承载基础属性读取与属性变更委托(零Gameplay依赖)
UCLASS(ClassGroup = (Unit))
class CLEANSOFTTISSUE_API UCleanSoftTissueAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:

	//按属性名读取当前数值(供Lua与UI读取属性而不暴露AttributeSet头文件)
	UFUNCTION(BlueprintCallable, Category = "GAS|Attributes")
	float GetNumericAttributeByName(FName AttributeName) const;

	//按属性名注册变化监听, 变动时通过OnAttributeValueChanged广播
	UFUNCTION(BlueprintCallable, Category = "GAS|Attributes")
	void WatchAttributeByName(FName AttributeName);

	//清理已注册的属性监听句柄
	UFUNCTION(BlueprintCallable, Category = "GAS|Events")
	void ClearWatchedAttributes();

	//UI数据输出委托: 核心属性变动(AttributeName, NewValue, OldValue)
	UPROPERTY(BlueprintAssignable, Category = "GAS|Events")
	FOnCleanSoftTissueAttributeChangedSignature OnAttributeValueChanged;

protected:

	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:

	//注册属性变化监听, 重复传入同一属性保持幂等
	void WatchAttribute(const FGameplayAttribute& Attribute);

	//在SpawnedAttributes中按属性名查找对应FGameplayAttribute
	bool FindAttributeByName(FName AttributeName, FGameplayAttribute& OutAttribute) const;

private:

	TMap<FGameplayAttribute, FDelegateHandle> WatchedAttributeHandles;
};
