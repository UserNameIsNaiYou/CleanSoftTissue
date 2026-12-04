#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleBuffStatGE.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	//Buff原型GE缓存复合键，区分同属性的不同Buff定义与不同叠加/Tag配置
	struct FBattleBuffEffectCacheKey
	{
		int32 BuffId = 0;
		const FProperty* AttributeProperty = nullptr;
		FGameplayTag StateTag;
		int32 MaxStacks = 1;

		bool operator==(const FBattleBuffEffectCacheKey& Other) const
		{
			return BuffId == Other.BuffId
				&& AttributeProperty == Other.AttributeProperty
				&& StateTag == Other.StateTag
				&& MaxStacks == Other.MaxStacks;
		}

		friend uint32 GetTypeHash(const FBattleBuffEffectCacheKey& Key)
		{
			uint32 HashValue = GetTypeHash(Key.BuffId);
			HashValue = HashCombineFast(HashValue, PointerHash(Key.AttributeProperty));
			HashValue = HashCombineFast(HashValue, GetTypeHash(Key.StateTag));
			HashValue = HashCombineFast(HashValue, GetTypeHash(Key.MaxStacks));
			return HashValue;
		}
	};

	//全局缓存动态构建的Infinite Buff GE原型，保证进程生命周期内指针稳定
	TMap<FBattleBuffEffectCacheKey, TStrongObjectPtr<UCleanSoftTissueBattleBuffStatGE>>& GetBuffEffectCache()
	{
		static TMap<FBattleBuffEffectCacheKey, TStrongObjectPtr<UCleanSoftTissueBattleBuffStatGE>> Cache;
		return Cache;
	}
}

//*******************************************************************生命周期*******************************************************************//
UCleanSoftTissueBattleBuffStatGE::UCleanSoftTissueBattleBuffStatGE()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************GE定义获取*******************************************************************//
//按复合键构建或复用Native Infinite Stacking GE，寿命由ASC::TurnTrackedEffects接管
UCleanSoftTissueBattleBuffStatGE* UCleanSoftTissueBattleBuffStatGE::GetOrCreateBuffEffect(
	int32 BuffId,
	const FGameplayAttribute& Attribute,
	const FGameplayTag& StateTag,
	int32 MaxStacks)
{
	const int32 NormalizedMaxStacks = FMath::Max(1, MaxStacks);
	FBattleBuffEffectCacheKey CacheKey;
	CacheKey.BuffId = BuffId;
	CacheKey.AttributeProperty = Attribute.GetUProperty();
	CacheKey.StateTag = StateTag;
	CacheKey.MaxStacks = NormalizedMaxStacks;

	TMap<FBattleBuffEffectCacheKey, TStrongObjectPtr<UCleanSoftTissueBattleBuffStatGE>>& Cache = GetBuffEffectCache();
	if (const TStrongObjectPtr<UCleanSoftTissueBattleBuffStatGE>* CachedEffect = Cache.Find(CacheKey))
	{
		if (CachedEffect->IsValid())
		{
			return CachedEffect->Get();
		}
	}

	UCleanSoftTissueBattleBuffStatGE* BuffEffect = NewObject<UCleanSoftTissueBattleBuffStatGE>(
		GetTransientPackage(),
		NAME_None,
		RF_Transient);
	if (!BuffEffect)
	{
		return nullptr;
	}

	BuffEffect->DurationPolicy = EGameplayEffectDurationType::Infinite;

	//UE5.8将StackingType标记为Deprecation预警但提供SetStackingType仅限Editor，运行时仍需在此设置
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	BuffEffect->StackingType = EGameplayEffectStackingType::AggregateByTarget;
	BuffEffect->StackLimitCount = NormalizedMaxStacks;
	BuffEffect->StackDurationRefreshPolicy = EGameplayEffectStackingDurationPolicy::NeverRefresh;
	BuffEffect->StackPeriodResetPolicy = EGameplayEffectStackingPeriodPolicy::NeverReset;
	BuffEffect->bFactorInStackCount = true;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS

	if (Attribute.IsValid())
	{
		FSetByCallerFloat SetByCallerFloat;
		SetByCallerFloat.DataTag = CleanSoftTissueBattleGameplayTags::DataBuffMagnitude;

		FGameplayModifierInfo ModifierInfo;
		ModifierInfo.Attribute = Attribute;
		ModifierInfo.ModifierOp = EGameplayModOp::AddBase;
		ModifierInfo.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCallerFloat);
		BuffEffect->Modifiers.Add(ModifierInfo);
	}

	if (StateTag.IsValid())
	{
		UTargetTagsGameplayEffectComponent& TargetTagsComponent =
			BuffEffect->FindOrAddComponent<UTargetTagsGameplayEffectComponent>();
		FInheritedTagContainer TagContainerMods;
		TagContainerMods.Added.AddTag(StateTag);
		TargetTagsComponent.SetAndApplyTargetTagChanges(TagContainerMods);
	}

	Cache.Add(CacheKey, TStrongObjectPtr<UCleanSoftTissueBattleBuffStatGE>(BuffEffect));
	return BuffEffect;
}
//*******************************************************************GE定义获取*******************************************************************//
