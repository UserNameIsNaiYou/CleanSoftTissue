#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "CleanSoftTissueSpineRegistryAsset.generated.h"

//全局唯一的GameplayTag到Spine骨骼总表, 支持沿父级Tag自动回退查找
UCLASS(BlueprintType)
class CLEANSOFTTISSUE_API UCleanSoftTissueSpineRegistryAsset : public UDataAsset
{
	GENERATED_BODY()

public:

	//沿GameplayTag父级链逐级向上查找可用骨骼, 精确命中优先, 未配置时回退父级通用骨骼
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual")
	bool ResolveSpineAssetByTag(const FGameplayTag& InSpineTag, FUnitSpineAssetEntry& OutEntry, FGameplayTag& OutMatchedTag) const;

	//骨骼标签到Spine资源配对的哈希表, 编辑器限定在Unit.Spine层级下避免混入无关标签
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unit|Visual", meta = (Categories = "Unit.Spine"))
	TMap<FGameplayTag, FUnitSpineAssetEntry> SpineAssetMap;
};
