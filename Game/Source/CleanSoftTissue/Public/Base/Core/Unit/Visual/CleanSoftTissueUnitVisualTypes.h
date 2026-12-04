#pragma once

#include "CoreMinimal.h"
#include "CleanSoftTissueUnitVisualTypes.generated.h"

//语义动画槽位
UENUM(BlueprintType)
enum class ECleanSoftTissueUnitAnimSlot : uint8
{
	Idle UMETA(DisplayName = "待机"),
	Attack UMETA(DisplayName = "普攻"),
	Skill UMETA(DisplayName = "技能"),
	Hit UMETA(DisplayName = "受击"),
	Death UMETA(DisplayName = "死亡"),
	Run UMETA(DisplayName = "移动"),
};

//单条Spine骨骼配对资源
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FUnitSpineAssetEntry
{
	GENERATED_BODY()

	//骨骼资源
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit|Visual", meta = (AllowedClasses = "/Script/SpinePlugin.SpineSkeletonDataAsset")) TSoftObjectPtr<UObject> SkeletonDataAsset; //Spine骨骼数据资产
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit|Visual", meta = (AllowedClasses = "/Script/SpinePlugin.SpineAtlasAsset")) TSoftObjectPtr<UObject> AtlasDataAsset; //Spine图集资产
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit|Visual") float VisualScale = 1.0f; //视觉缩放
	//骨骼资源

	//状态查询
	bool IsConfigured() const //是否已同时配置骨骼与图集
	{
		return !SkeletonDataAsset.IsNull() && !AtlasDataAsset.IsNull();
	}
	//状态查询
};
