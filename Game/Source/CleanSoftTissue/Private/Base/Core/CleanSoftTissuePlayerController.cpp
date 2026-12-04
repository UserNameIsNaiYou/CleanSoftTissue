#include "Base/Core/CleanSoftTissuePlayerController.h"
#include "Base/Support/GM/CleanSoftTissueGMCheatManager.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/UI/CleanSoftTissueUISubsystem.h"


//*******************************************************************生命周期*******************************************************************//
ACleanSoftTissuePlayerController::ACleanSoftTissuePlayerController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	CheatClass = UCleanSoftTissueGMCheatManager::StaticClass();
#endif
}

void ACleanSoftTissuePlayerController::BeginPlay()
{
	Super::BeginPlay();
	print(Core, Display, TEXT("ACleanSoftTissuePlayerController::BeginPlay"));

#if WITH_EDITOR
	if (!CheatManager)
	{
		EnableCheats();
	}
#endif

	bShowMouseCursor = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	if (UCleanSoftTissueUISubsystem* UISubsystem = UCleanSoftTissueUISubsystem::Get(this))
	{
#if WITH_EDITOR
		UISubsystem->ShowUI("GM");
		print_dev(GM, Display, TEXT("ACleanSoftTissuePlayerController::CreateInitializerUI GM panel created"));
#endif
	}
	else
	{
		print(UI, Error, TEXT("ACleanSoftTissuePlayerController::BeginPlay() UISubsystem not found"));
	}
}
//*******************************************************************生命周期*******************************************************************//