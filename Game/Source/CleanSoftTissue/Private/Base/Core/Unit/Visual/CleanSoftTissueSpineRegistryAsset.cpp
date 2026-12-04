#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"

//*******************************************************************骨骼查找*******************************************************************//
//沿GameplayTag父级链逐级向上查找可用Spine骨骼，时间复杂度O（层级深度）
bool UCleanSoftTissueSpineRegistryAsset::ResolveSpineAssetByTag(
	const FGameplayTag& InSpineTag, FUnitSpineAssetEntry& OutEntry, FGameplayTag& OutMatchedTag) const
{
	OutMatchedTag = FGameplayTag();
	FGameplayTag CurrentTag = InSpineTag;
	while (CurrentTag.IsValid())
	{
		if (const FUnitSpineAssetEntry* FoundEntry = SpineAssetMap.Find(CurrentTag))
		{
			//仅当骨骼与图集均已填好才视为命中，允许在表中留空占位行而不遮蔽父级通用骨骼
			if (FoundEntry->IsConfigured())
			{
				OutEntry = *FoundEntry;
				OutMatchedTag = CurrentTag;
				return true;
			}
		}
		CurrentTag = CurrentTag.RequestDirectParent();
	}
	return false;
}
//*******************************************************************骨骼查找*******************************************************************//
