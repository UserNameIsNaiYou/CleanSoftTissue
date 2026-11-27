#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CleanSoftTissueBattleBlueprintBuilder.generated.h"

//战斗蓝图校验器, 仅检查玩法资产配置, 不在蓝图中生成或修改逻辑
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleBlueprintBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	//校验战斗玩法蓝图是否存在且父类正确
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Editor")
	static bool ValidateBattleBlueprints();

	//兼容历史构建入口, 当前仅转发到只读校验
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Editor")
	static bool BuildBattleBlueprints();
};
