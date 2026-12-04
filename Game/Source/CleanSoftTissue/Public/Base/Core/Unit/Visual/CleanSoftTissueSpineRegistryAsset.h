#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "CleanSoftTissueSpineRegistryAsset.generated.h"

//全局唯一的GameplayTag到Spine骨骼总表，支持沿父级Tag自动回退查找
UCLASS(BlueprintType)
class CLEANSOFTTISSUE_API UCleanSoftTissueSpineRegistryAsset : public UDataAsset
{
	GENERATED_BODY()

public:

	//骨骼查找
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual") bool ResolveSpineAssetByTag(const FGameplayTag& InSpineTag, FUnitSpineAssetEntry& OutEntry, FGameplayTag& OutMatchedTag) const; //沿GameplayTag父级链逐级向上查找可用骨骼
	//骨骼查找

	//资源总表
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unit|Visual", meta = (Categories = "Unit.Spine")) TMap<FGameplayTag, FUnitSpineAssetEntry> SpineAssetMap = {}; //骨骼标签到Spine资源配对TMap
	//资源总表
};
