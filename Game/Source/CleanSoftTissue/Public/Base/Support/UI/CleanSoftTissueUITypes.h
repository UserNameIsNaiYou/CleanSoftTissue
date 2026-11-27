#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "CleanSoftTissueUITypes.generated.h"

//UI系统公共数据结构

//UIList数据表结构体
USTRUCT(BlueprintType)
struct FUIListRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="UI")
	TSoftClassPtr<UUserWidget> Path;               //控件资产路径

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="UI")
	int32 ZOrder = 0;           //视口层级
};

//UIList运行实例
USTRUCT()
struct FCurrentEnabledUI
{
	GENERATED_BODY()

	UPROPERTY()
	TWeakObjectPtr<UUserWidget> Widget; //控件弱引用

	UPROPERTY()
	int32 ZOrder = 0; //视口层级
};
