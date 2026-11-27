#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTags.h"
#include "Base/Support/GM/CleanSoftTissueGMTypes.h"
#include "CleanSoftTissueGMLibrary.generated.h"

class UCleanSoftTissueGMCheatManager;

//GM 注册入口
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueGMLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	
	UFUNCTION(BlueprintCallable, Category = "GM", meta = (WorldContext = "WorldContext"))
	static bool RegisterGMCommand(const UObject* WorldContext, const FGMCommandDesc& Desc, UObject* Registrar, FName HandlerFunctionName);

	UFUNCTION(BlueprintCallable, Category = "GM", meta = (WorldContext = "WorldContext"))
	static int32 UnregisterAllGMCommands(const UObject* WorldContext);

	UFUNCTION(BlueprintPure, Category = "GM", meta = (WorldContext = "WorldContext"))
	static UCleanSoftTissueGMCheatManager* GetGMCheatManager(const UObject* WorldContext);
};
