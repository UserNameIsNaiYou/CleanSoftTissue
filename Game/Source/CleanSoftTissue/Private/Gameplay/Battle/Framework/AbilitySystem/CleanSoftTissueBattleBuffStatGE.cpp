#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleBuffStatGE.h"

#include "UObject/StrongObjectPtr.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"

namespace
{
	//按属性缓存常驻GE模板, 避免每次施加Buff都构造新的修饰器列表
	TMap<uint64, TStrongObjectPtr<UCleanSoftTissueBattleBuffStatGE>>& GetStatBuffEffectCache()
	{
		static TMap<uint64, TStrongObjectPtr<UCleanSoftTissueBattleBuffStatGE>> Cache;
		return Cache;
	}

	//把属性指针压成缓存键
	uint64 MakeStatBuffCacheKey(const FGameplayAttribute& Attribute)
	{
		return static_cast<uint64>(reinterpret_cast<UPTRINT>(Attribute.GetUProperty()));
	}
}

//构造永不过期的属性增减益GE骨架, 具体属性由工厂函数填入
UCleanSoftTissueBattleBuffStatGE::UCleanSoftTissueBattleBuffStatGE()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	StackingType = EGameplayEffectStackingType::None;
	StackLimitCount = 1;
}

//获取或创建指定属性的常驻GE模板
UCleanSoftTissueBattleBuffStatGE* UCleanSoftTissueBattleBuffStatGE::GetOrCreateStatBuffEffect(
	const FGameplayAttribute& Attribute)
{
	if (!Attribute.IsValid())
	{
		return nullptr;
	}

	const uint64 CacheKey = MakeStatBuffCacheKey(Attribute);
	TMap<uint64, TStrongObjectPtr<UCleanSoftTissueBattleBuffStatGE>>& Cache = GetStatBuffEffectCache();
	if (const TStrongObjectPtr<UCleanSoftTissueBattleBuffStatGE>* CachedEffect = Cache.Find(CacheKey))
	{
		return CachedEffect->Get();
	}

	UCleanSoftTissueBattleBuffStatGE* StatBuffEffect = NewObject<UCleanSoftTissueBattleBuffStatGE>(
		GetTransientPackage(), NAME_None, RF_Transient);
	if (!StatBuffEffect)
	{
		return nullptr;
	}

	//施加方已把万分比换算成固定增量, 因此这里统一用加法修饰, 卸载时数值精确可逆
	FSetByCallerFloat SetByCallerFloat;
	SetByCallerFloat.DataTag = CleanSoftTissueBattleGameplayTags::DataBuffMagnitude;

	FGameplayModifierInfo ModifierInfo;
	ModifierInfo.Attribute = Attribute;
	ModifierInfo.ModifierOp = EGameplayModOp::AddBase;
	ModifierInfo.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCallerFloat);
	StatBuffEffect->Modifiers.Add(ModifierInfo);

	Cache.Add(CacheKey, TStrongObjectPtr<UCleanSoftTissueBattleBuffStatGE>(StatBuffEffect));
	return StatBuffEffect;
}
