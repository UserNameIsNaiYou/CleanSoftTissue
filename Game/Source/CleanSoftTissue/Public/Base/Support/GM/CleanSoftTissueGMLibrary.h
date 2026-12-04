#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTags.h"
#include "Base/Support/GM/CleanSoftTissueGMTypes.h"
#include "CleanSoftTissueGMLibrary.generated.h"

class UCleanSoftTissueGMCheatManager;

//GM注册入口
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueGMLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	//命令注册
	UFUNCTION(BlueprintCallable, Category = "GM", meta = (WorldContext = "WorldContext")) static bool RegisterGMCommand(const UObject* WorldContext, const FGMCommandDesc& Desc, UObject* Registrar, FName HandlerFunctionName); //注册一条GM命令
	UFUNCTION(BlueprintCallable, Category = "GM", meta = (WorldContext = "WorldContext")) static int32 UnregisterAllGMCommands(const UObject* WorldContext); //清空全部GM命令
	//命令注册

	//管理器获取
	UFUNCTION(BlueprintPure, Category = "GM", meta = (WorldContext = "WorldContext")) static UCleanSoftTissueGMCheatManager* GetGMCheatManager(const UObject* WorldContext); //获取GM管理器
	//管理器获取
};
