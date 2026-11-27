#pragma once

#include "CoreMinimal.h"
#include "CleanSoftTissueUnitVisualTypes.generated.h"

//单条Spine骨骼资源配对, 仅保留骨骼, 图集与基础缩放
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FUnitSpineAssetEntry
{
	GENERATED_BODY()

	//Spine骨骼数据资产, 使用UObject软引用隔离SpinePlugin头文件并在编辑器限定资产类型
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit|Visual", meta = (AllowedClasses = "/Script/SpinePlugin.SpineSkeletonDataAsset"))
	TSoftObjectPtr<UObject> SkeletonDataAsset;

	//Spine图集资产, 使用UObject软引用隔离SpinePlugin头文件并在编辑器限定资产类型
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit|Visual", meta = (AllowedClasses = "/Script/SpinePlugin.SpineAtlasAsset"))
	TSoftObjectPtr<UObject> AtlasDataAsset;

	//基础视觉缩放, 用于统一舞台上不同体型的显示大小
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit|Visual")
	float VisualScale = 1.0f;

	//判断该条目是否已同时配置骨骼与图集
	bool IsConfigured() const
	{
		return !SkeletonDataAsset.IsNull() && !AtlasDataAsset.IsNull();
	}
};
