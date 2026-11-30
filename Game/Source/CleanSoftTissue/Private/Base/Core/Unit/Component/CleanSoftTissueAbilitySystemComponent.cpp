#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"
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
		print_dev(Battle, Warning, TEXT("UCleanSoftTissueAbilitySystemComponent::WatchAttributeByName unknown attr=%s"),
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
		print_dev(Battle, Warning, TEXT("UCleanSoftTissueAbilitySystemComponent::WatchGameplayTagByName invalid tag=%s"),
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

	if (EffectRemovedDelegateHandle.IsValid())
	{
		OnAnyGameplayEffectRemovedDelegate().Remove(EffectRemovedDelegateHandle);
		EffectRemovedDelegateHandle.Reset();
	}
}

//应用或续期受回合控制的GE, 通过Native GAS承载属性叠加与Tag授予
FActiveGameplayEffectHandle UCleanSoftTissueAbilitySystemComponent::ApplyOrRefreshTurnGameplayEffect(
	const FGameplayEffectSpecHandle& EffectSpecHandle,
	const FTurnBasedEffectSpecOptions& Options)
{
	if (!EffectSpecHandle.IsValid() || !EffectSpecHandle.Data.IsValid() || !EffectSpecHandle.Data->Def)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueAbilitySystemComponent::ApplyOrRefreshTurnGameplayEffect invalid spec"));
		return FActiveGameplayEffectHandle();
	}

	EnsureRemovedDelegateBound();

	const FGameplayEffectSpec& EffectSpec = *EffectSpecHandle.Data;
	const int32 ExistingIndex = FindExistingTurnEntryIndex(EffectSpec);
	if (ExistingIndex != INDEX_NONE)
	{
		if (Options.bIgnoreIfPresent)
		{
			return TurnTrackedEffects[ExistingIndex].ActiveHandle;
		}

		//叠层由UGameplayEffect自身的Stacking配置决定, 这里先同步Apply让GAS递增层数(限1层时保持为1层)
		ApplyGameplayEffectSpecToSelf(EffectSpec);

		FTurnBasedEffectEntry& ExistingEntry = TurnTrackedEffects[ExistingIndex];
		if (Options.DurationTurns > 0)
		{
			if (Options.bExtendDurationIfPresent)
			{
				const int32 BaseRemaining = ExistingEntry.RemainingTurns > 0 ? ExistingEntry.RemainingTurns : 0;
				ExistingEntry.RemainingTurns = BaseRemaining + Options.DurationTurns;
			}
			else if (Options.bRefreshDuration)
			{
				ExistingEntry.RemainingTurns = Options.DurationTurns;
			}
		}
		if (Options.PeriodicEffectSpecHandle.IsValid())
		{
			ExistingEntry.PeriodicEffectSpecHandle = Options.PeriodicEffectSpecHandle;
			ExistingEntry.PeriodicCueTag = Options.PeriodicCueTag;
			ExistingEntry.PeriodicCueSourceTags = Options.PeriodicCueSourceTags;
			ExistingEntry.PeriodicCueDeltaAttributes = Options.PeriodicCueDeltaAttributes;
		}
		return ExistingEntry.ActiveHandle;
	}

	const FActiveGameplayEffectHandle AppliedHandle = ApplyGameplayEffectSpecToSelf(EffectSpec);
	if (!AppliedHandle.IsValid())
	{
		return FActiveGameplayEffectHandle();
	}

	//仅当Effect属于周期结算或带有限回合期限时进入TurnTrackedEffects, 永久光环GE只依赖GAS原生清理
	FTurnBasedEffectEntry NewEntry;
	NewEntry.ActiveHandle = AppliedHandle;
	NewEntry.EffectDefinition = EffectSpec.Def;
	NewEntry.GrantedTags = CollectGrantedTagsFromSpec(EffectSpec);
	NewEntry.TickPhaseTag = Options.TickPhaseTag;
	NewEntry.RemainingTurns = Options.DurationTurns > 0 ? Options.DurationTurns : 0;
	NewEntry.PeriodicEffectSpecHandle = Options.PeriodicEffectSpecHandle;
	NewEntry.PeriodicCueTag = Options.PeriodicCueTag;
	NewEntry.PeriodicCueSourceTags = Options.PeriodicCueSourceTags;
	NewEntry.PeriodicCueDeltaAttributes = Options.PeriodicCueDeltaAttributes;
	TurnTrackedEffects.Add(MoveTemp(NewEntry));
	return AppliedHandle;
}

//推进指定TickPhaseTag下的所有回合制GE: 先按栈数执行周期Effect, 再统一扣减并移除到期GE
void UCleanSoftTissueAbilitySystemComponent::AdvanceTurnEffects(const FGameplayTag& TickPhaseTag)
{
	if (!TickPhaseTag.IsValid() || TurnTrackedEffects.Num() == 0)
	{
		return;
	}

	//按Handle快照迭代, 防止DoT致死或驱散在遍历期间直接改写TurnTrackedEffects数组
	TArray<FActiveGameplayEffectHandle> SnapshotHandles;
	SnapshotHandles.Reserve(TurnTrackedEffects.Num());
	for (const FTurnBasedEffectEntry& Entry : TurnTrackedEffects)
	{
		if (Entry.ActiveHandle.IsValid() && Entry.TickPhaseTag == TickPhaseTag)
		{
			SnapshotHandles.Add(Entry.ActiveHandle);
		}
	}

	TArray<FActiveGameplayEffectHandle> ExpiredHandles;
	for (const FActiveGameplayEffectHandle& SnapshotHandle : SnapshotHandles)
	{
		if (bClearingTurnEffects || !IsValid(GetOwner()))
		{
			break;
		}

		const int32 EntryIndex = FindTurnEntryIndexByHandle(SnapshotHandle);
		if (EntryIndex == INDEX_NONE)
		{
			continue;
		}

		//复制需要用于触发周期结算的数据, 防止回调重入导致引用失效
		const FTurnBasedEffectEntry EntryCopy = TurnTrackedEffects[EntryIndex];
		TriggerPeriodicEffectForEntry(EntryCopy);

		if (bClearingTurnEffects || !IsValid(GetOwner()))
		{
			break;
		}

		const int32 PostTriggerIndex = FindTurnEntryIndexByHandle(SnapshotHandle);
		if (PostTriggerIndex == INDEX_NONE)
		{
			continue;
		}

		FTurnBasedEffectEntry& MutableEntry = TurnTrackedEffects[PostTriggerIndex];
		if (MutableEntry.RemainingTurns > 0)
		{
			--MutableEntry.RemainingTurns;
			if (MutableEntry.RemainingTurns <= 0)
			{
				ExpiredHandles.Add(SnapshotHandle);
			}
		}
	}

	for (const FActiveGameplayEffectHandle& ExpiredHandle : ExpiredHandles)
	{
		RemoveActiveGameplayEffect(ExpiredHandle);
		const int32 ResidualIndex = FindTurnEntryIndexByHandle(ExpiredHandle);
		if (ResidualIndex != INDEX_NONE)
		{
			TurnTrackedEffects.RemoveAt(ResidualIndex);
		}
	}
}

//按GrantedTag消耗指定回合数, 到期则从GAS移除对应ActiveEffect
bool UCleanSoftTissueAbilitySystemComponent::ConsumeTurnEffectByTag(
	const FGameplayTag& GrantedTag,
	int32 TurnsToConsume)
{
	if (!GrantedTag.IsValid() || TurnsToConsume <= 0)
	{
		return false;
	}

	TArray<FActiveGameplayEffectHandle> ExpiredHandles;
	bool bConsumedAny = false;
	for (FTurnBasedEffectEntry& Entry : TurnTrackedEffects)
	{
		if (!Entry.GrantedTags.HasTag(GrantedTag))
		{
			continue;
		}

		bConsumedAny = true;
		if (Entry.RemainingTurns > 0)
		{
			Entry.RemainingTurns -= TurnsToConsume;
			if (Entry.RemainingTurns <= 0)
			{
				ExpiredHandles.Add(Entry.ActiveHandle);
			}
		}
	}

	for (const FActiveGameplayEffectHandle& ExpiredHandle : ExpiredHandles)
	{
		RemoveActiveGameplayEffect(ExpiredHandle);
		const int32 ResidualIndex = FindTurnEntryIndexByHandle(ExpiredHandle);
		if (ResidualIndex != INDEX_NONE)
		{
			TurnTrackedEffects.RemoveAt(ResidualIndex);
		}
	}
	return bConsumedAny;
}

//查询持有指定GrantedTag的回合制GE最大剩余回合数
int32 UCleanSoftTissueAbilitySystemComponent::GetRemainingTurnsByTag(const FGameplayTag& GrantedTag) const
{
	if (!GrantedTag.IsValid())
	{
		return 0;
	}

	int32 BestTurns = 0;
	for (const FTurnBasedEffectEntry& Entry : TurnTrackedEffects)
	{
		if (!Entry.GrantedTags.HasTag(GrantedTag))
		{
			continue;
		}
		if (Entry.RemainingTurns <= 0)
		{
			return -1;
		}
		BestTurns = FMath::Max(BestTurns, Entry.RemainingTurns);
	}
	return BestTurns;
}

//清空并移除全部受跟踪的回合制GE
void UCleanSoftTissueAbilitySystemComponent::ClearAllTurnEffects()
{
	bClearingTurnEffects = true;
	TArray<FTurnBasedEffectEntry> EntriesToRemove = MoveTemp(TurnTrackedEffects);
	TurnTrackedEffects.Reset();

	for (const FTurnBasedEffectEntry& Entry : EntriesToRemove)
	{
		if (Entry.ActiveHandle.IsValid())
		{
			RemoveActiveGameplayEffect(Entry.ActiveHandle);
		}
	}
	bClearingTurnEffects = false;
}

//组件销毁前先清除回合效果与GAS监听句柄
void UCleanSoftTissueAbilitySystemComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	ClearAllTurnEffects();
	ClearWatchedSignals();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

//保证ActiveGameplayEffect移除监听只注册一次
void UCleanSoftTissueAbilitySystemComponent::EnsureRemovedDelegateBound()
{
	if (!EffectRemovedDelegateHandle.IsValid())
	{
		EffectRemovedDelegateHandle = OnAnyGameplayEffectRemovedDelegate().AddUObject(
			this,
			&UCleanSoftTissueAbilitySystemComponent::HandleActiveGameplayEffectRemoved);
	}
}

//当GAS主动或被驱散移除GE时同步剔除本地回合追踪条目
void UCleanSoftTissueAbilitySystemComponent::HandleActiveGameplayEffectRemoved(
	const FActiveGameplayEffect& RemovedEffect)
{
	if (bClearingTurnEffects)
	{
		return;
	}

	const int32 EntryIndex = FindTurnEntryIndexByHandle(RemovedEffect.Handle);
	if (EntryIndex != INDEX_NONE)
	{
		TurnTrackedEffects.RemoveAt(EntryIndex);
	}
}

//按当前堆叠层数执行周期性GE, 并通过属性前后台阶变化量触发本地GameplayCue
void UCleanSoftTissueAbilitySystemComponent::TriggerPeriodicEffectForEntry(const FTurnBasedEffectEntry& Entry)
{
	if (!Entry.PeriodicEffectSpecHandle.IsValid() || !Entry.PeriodicEffectSpecHandle.Data.IsValid())
	{
		return;
	}

	const int32 StackCount = FMath::Max(1, GetCurrentStackCount(Entry.ActiveHandle));

	float BeforeAttributeSum = 0.0f;
	const bool bMeasureCueDelta = Entry.PeriodicCueTag.IsValid() && Entry.PeriodicCueDeltaAttributes.Num() > 0;
	if (bMeasureCueDelta)
	{
		for (const FGameplayAttribute& MeasuredAttribute : Entry.PeriodicCueDeltaAttributes)
		{
			BeforeAttributeSum += GetAttributeValue(MeasuredAttribute);
		}
	}

	for (int32 StackIndex = 0; StackIndex < StackCount; ++StackIndex)
	{
		if (bClearingTurnEffects || !IsValid(GetOwner()))
		{
			break;
		}
		ApplyGameplayEffectSpecToSelf(*Entry.PeriodicEffectSpecHandle.Data);
	}

	if (bMeasureCueDelta && !bClearingTurnEffects)
	{
		float AfterAttributeSum = 0.0f;
		for (const FGameplayAttribute& MeasuredAttribute : Entry.PeriodicCueDeltaAttributes)
		{
			AfterAttributeSum += GetAttributeValue(MeasuredAttribute);
		}

		const float ResolvedDelta = FMath::Abs(BeforeAttributeSum - AfterAttributeSum);
		if (ResolvedDelta > 0.0f)
		{
			FGameplayCueParameters CueParameters;
			CueParameters.RawMagnitude = ResolvedDelta;
			CueParameters.NormalizedMagnitude = static_cast<float>(StackCount);
			CueParameters.AggregatedSourceTags.AppendTags(Entry.PeriodicCueSourceTags);
			CueParameters.Instigator = GetOwner();
			ExecuteLocalGameplayCue(Entry.PeriodicCueTag, CueParameters);
		}
	}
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

//查找匹配同一Buff定义或同GrantedTag的活动条目索引
int32 UCleanSoftTissueAbilitySystemComponent::FindExistingTurnEntryIndex(const FGameplayEffectSpec& EffectSpec) const
{
	const FGameplayTagContainer SpecGrantedTags = CollectGrantedTagsFromSpec(EffectSpec);
	for (int32 EntryIndex = 0; EntryIndex < TurnTrackedEffects.Num(); ++EntryIndex)
	{
		if (DoesEntryMatchSpec(TurnTrackedEffects[EntryIndex], EffectSpec, SpecGrantedTags))
		{
			return EntryIndex;
		}
	}
	return INDEX_NONE;
}

//按ActiveHandle检索条目索引
int32 UCleanSoftTissueAbilitySystemComponent::FindTurnEntryIndexByHandle(
	const FActiveGameplayEffectHandle& ActiveHandle) const
{
	if (!ActiveHandle.IsValid())
	{
		return INDEX_NONE;
	}

	for (int32 EntryIndex = 0; EntryIndex < TurnTrackedEffects.Num(); ++EntryIndex)
	{
		if (TurnTrackedEffects[EntryIndex].ActiveHandle == ActiveHandle)
		{
			return EntryIndex;
		}
	}
	return INDEX_NONE;
}

//收集Spec及其Definition授予的全部Tag
FGameplayTagContainer UCleanSoftTissueAbilitySystemComponent::CollectGrantedTagsFromSpec(
	const FGameplayEffectSpec& EffectSpec)
{
	FGameplayTagContainer CollectedTags;
	if (EffectSpec.Def)
	{
		CollectedTags.AppendTags(EffectSpec.Def->GetGrantedTags());
	}
	CollectedTags.AppendTags(EffectSpec.DynamicGrantedTags);
	return CollectedTags;
}

//先匹配同GrantedTag(用于不同技能续期同一个Stun状态), 再回退匹配相同UGameplayEffect定义
bool UCleanSoftTissueAbilitySystemComponent::DoesEntryMatchSpec(
	const FTurnBasedEffectEntry& Entry,
	const FGameplayEffectSpec& EffectSpec,
	const FGameplayTagContainer& SpecGrantedTags)
{
	if (!SpecGrantedTags.IsEmpty() && Entry.GrantedTags.HasAny(SpecGrantedTags))
	{
		return true;
	}
	return EffectSpec.Def && Entry.EffectDefinition == EffectSpec.Def;
}
