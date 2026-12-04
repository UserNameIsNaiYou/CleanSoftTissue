#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "UObject/UnrealType.h"

//*******************************************************************属性读取与监听*******************************************************************//
//按属性名读取当前数值，无效属性返回0
float UCleanSoftTissueAbilitySystemComponent::GetNumericAttributeByName(FName AttributeName) const
{
	FGameplayAttribute TargetAttribute;
	if (!FindAttributeByName(AttributeName, TargetAttribute))
	{
		return 0.0f;
	}
	return GetNumericAttribute(TargetAttribute);
}

//按属性名查找并注册属性变化监听
void UCleanSoftTissueAbilitySystemComponent::WatchAttributeByName(FName AttributeName)
{
	FGameplayAttribute TargetAttribute;
	if (!FindAttributeByName(AttributeName, TargetAttribute))
	{
		print_dev(Core, Warning, TEXT("UCleanSoftTissueAbilitySystemComponent::WatchAttributeByName unknown attr=%s"),
			*AttributeName.ToString());
		return;
	}
	WatchAttribute(TargetAttribute);
}
//*******************************************************************属性读取与监听*******************************************************************//


//*******************************************************************监听实现*******************************************************************//
//注册属性变化监听，重复传入同一属性保持幂等
void UCleanSoftTissueAbilitySystemComponent::WatchAttribute(const FGameplayAttribute& Attribute)
{
	if (!Attribute.IsValid() || WatchedAttributeHandles.Contains(Attribute))
	{
		return;
	}

	const FName AttributeFName(*Attribute.GetName());
	const FDelegateHandle DelegateHandle = GetGameplayAttributeValueChangeDelegate(Attribute).AddWeakLambda(
		this,
		[this, AttributeFName](const FOnAttributeChangeData& ChangeData)
		{
			OnAttributeValueChanged.Broadcast(AttributeFName, ChangeData.NewValue, ChangeData.OldValue);
		});
	WatchedAttributeHandles.Add(Attribute, DelegateHandle);
}

//解绑全部属性监听句柄
void UCleanSoftTissueAbilitySystemComponent::ClearWatchedAttributes()
{
	for (const TPair<FGameplayAttribute, FDelegateHandle>& Pair : WatchedAttributeHandles)
	{
		if (Pair.Key.IsValid() && Pair.Value.IsValid())
		{
			GetGameplayAttributeValueChangeDelegate(Pair.Key).Remove(Pair.Value);
		}
	}
	WatchedAttributeHandles.Empty();
}
//*******************************************************************监听实现*******************************************************************//


//*******************************************************************生命周期*******************************************************************//
//组件销毁前先清除GAS监听句柄
void UCleanSoftTissueAbilitySystemComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	ClearWatchedAttributes();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

//遍历SpawnedAttributes查找指定名称的FGameplayAttribute
bool UCleanSoftTissueAbilitySystemComponent::FindAttributeByName(
	FName AttributeName,
	FGameplayAttribute& OutAttribute) const
{
	OutAttribute = FGameplayAttribute();
	if (AttributeName.IsNone())
	{
		return false;
	}

	for (const UAttributeSet* AttributeSet : GetSpawnedAttributes())
	{
		if (!AttributeSet)
		{
			continue;
		}

		FProperty* Property = FindFProperty<FProperty>(AttributeSet->GetClass(), AttributeName);
		if (Property && FGameplayAttribute::IsSupportedProperty(Property))
		{
			OutAttribute.SetUProperty(Property);
			return OutAttribute.IsValid();
		}
	}
	return false;
}
//*******************************************************************生命周期*******************************************************************//
