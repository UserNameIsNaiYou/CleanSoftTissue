#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "GameplayTagContainer.h"
#include "UObject/UnrealType.h"

//读取包含Modifier影响的当前属性值, 无效属性返回0
float UCleanSoftTissueAbilitySystemComponent::GetAttributeValue(const FGameplayAttribute& Attribute) const
{
	return Attribute.IsValid() ? GetNumericAttribute(Attribute) : 0.0f;
}

//按属性名读取当前数值
float UCleanSoftTissueAbilitySystemComponent::GetNumericAttributeByName(FName AttributeName) const
{
	FGameplayAttribute TargetAttribute;
	if (!FindAttributeByName(AttributeName, TargetAttribute))
	{
		return 0.0f;
	}
	return GetNumericAttribute(TargetAttribute);
}

//注册属性变化监听, 重复传入同一属性保持幂等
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

//注册Tag计数变化监听, 重复传入保持幂等
void UCleanSoftTissueAbilitySystemComponent::WatchGameplayTag(const FGameplayTag& Tag)
{
	if (!Tag.IsValid() || WatchedTagHandles.Contains(Tag))
	{
		return;
	}

	const FDelegateHandle DelegateHandle = RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved).AddWeakLambda(
		this,
		[this](const FGameplayTag ChangedTag, int32 NewCount)
		{
			OnGameplayTagChanged.Broadcast(ChangedTag, NewCount);
		});
	WatchedTagHandles.Add(Tag, DelegateHandle);
}

//按Tag名注册计数变化监听
void UCleanSoftTissueAbilitySystemComponent::WatchGameplayTagByName(FName TagName)
{
	const FGameplayTag RequestedTag = FGameplayTag::RequestGameplayTag(TagName, false);
	if (!RequestedTag.IsValid())
	{
		print_dev(Core, Warning, TEXT("UCleanSoftTissueAbilitySystemComponent::WatchGameplayTagByName invalid tag=%s"),
			*TagName.ToString());
		return;
	}
	WatchGameplayTag(RequestedTag);
}

//读取指定Tag当前引用计数
int32 UCleanSoftTissueAbilitySystemComponent::GetTagCount(const FGameplayTag& Tag) const
{
	return Tag.IsValid() ? GetGameplayTagCount(Tag) : 0;
}

//判断Cue参数是否携带指定来源修饰Tag
bool UCleanSoftTissueAbilitySystemComponent::DoesCueHaveSourceTag(
	const FGameplayCueParameters& Parameters,
	const FGameplayTag& FlagTag)
{
	return FlagTag.IsValid() && Parameters.AggregatedSourceTags.HasTag(FlagTag);
}

//按Tag名判断Cue参数是否携带指定来源修饰Tag
bool UCleanSoftTissueAbilitySystemComponent::DoesCueHaveSourceTagByName(
	const FGameplayCueParameters& Parameters,
	FName FlagTagName)
{
	const FGameplayTag FlagTag = FGameplayTag::RequestGameplayTag(FlagTagName, false);
	return FlagTag.IsValid() && Parameters.AggregatedSourceTags.HasTag(FlagTag);
}

//在本地触发瞬时GameplayCue委托通知绑定UI
void UCleanSoftTissueAbilitySystemComponent::ExecuteLocalGameplayCue(
	const FGameplayTag& CueTag,
	const FGameplayCueParameters& Parameters)
{
	if (!CueTag.IsValid())
	{
		return;
	}
	OnGameplayCueExecuted.Broadcast(CueTag, Parameters);
}

//解绑全部GAS属性与Tag监听句柄
void UCleanSoftTissueAbilitySystemComponent::ClearWatchedSignals()
{
	for (const TPair<FGameplayAttribute, FDelegateHandle>& Pair : WatchedAttributeHandles)
	{
		if (Pair.Key.IsValid() && Pair.Value.IsValid())
		{
			GetGameplayAttributeValueChangeDelegate(Pair.Key).Remove(Pair.Value);
		}
	}
	WatchedAttributeHandles.Empty();

	for (const TPair<FGameplayTag, FDelegateHandle>& Pair : WatchedTagHandles)
	{
		if (Pair.Key.IsValid() && Pair.Value.IsValid())
		{
			RegisterGameplayTagEvent(Pair.Key, EGameplayTagEventType::NewOrRemoved).Remove(Pair.Value);
		}
	}
	WatchedTagHandles.Empty();
}

//组件销毁前先清除GAS监听句柄
void UCleanSoftTissueAbilitySystemComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	ClearWatchedSignals();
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
