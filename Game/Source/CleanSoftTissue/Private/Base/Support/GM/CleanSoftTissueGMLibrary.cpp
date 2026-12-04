#include "Base/Support/GM/CleanSoftTissueGMLibrary.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Base/Support/GM/CleanSoftTissueGMCheatManager.h"

//*******************************************************************管理器获取*******************************************************************//
UCleanSoftTissueGMCheatManager* UCleanSoftTissueGMLibrary::GetGMCheatManager(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	if (!World)
	{
		return nullptr;
	}
	const APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return nullptr;
	}
	return Cast<UCleanSoftTissueGMCheatManager>(PC->CheatManager);
}
//*******************************************************************管理器获取*******************************************************************//


//*******************************************************************命令注册*******************************************************************//
bool UCleanSoftTissueGMLibrary::RegisterGMCommand(const UObject* WorldContext, const FGMCommandDesc& Desc, UObject* Registrar, FName HandlerFunctionName)
{
	UCleanSoftTissueGMCheatManager* GM = GetGMCheatManager(WorldContext);
	if (!GM)
	{
		print(GM, Error, TEXT("UCleanSoftTissueGMLibrary::RegisterGMCommand gm cheat manager unavailable (editor only, PlayerControllerClass must be ACleanSoftTissuePlayerController)"));
		return false;
	}
	if (!Registrar)
	{
		print(GM, Error, TEXT("UCleanSoftTissueGMLibrary::RegisterGMCommand empty registrar, command=%s"), *Desc.GMGamePlayTag.ToString());
		return false;
	}
	if (HandlerFunctionName.IsNone())
	{
		print(GM, Error, TEXT("UCleanSoftTissueGMLibrary::RegisterGMCommand empty handler function name, command=%s"), *Desc.GMGamePlayTag.ToString());
		return false;
	}

	FGMCommandHandlerSig Handler;
	Handler.BindUFunction(Registrar, HandlerFunctionName);
	if (!Handler.IsBound())
	{
		print(GM, Error, TEXT("UCleanSoftTissueGMLibrary::RegisterGMCommand bind failed (function missing or not a UFUNCTION/Lua function), command=%s func=%s"), *Desc.GMGamePlayTag.ToString(), *HandlerFunctionName.ToString());
		return false;
	}

	return GM->RegisterCommand(Desc, Handler, Registrar);
}

int32 UCleanSoftTissueGMLibrary::UnregisterAllGMCommands(const UObject* WorldContext)
{
	UCleanSoftTissueGMCheatManager* GM = GetGMCheatManager(WorldContext);
	if (GM)
	{
		GM->UnregisterAllCommand();
		return 1;
	}
	return 0;
}
//*******************************************************************命令注册*******************************************************************//
