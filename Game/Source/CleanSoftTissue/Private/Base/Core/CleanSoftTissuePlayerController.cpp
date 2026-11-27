#include "Base/Core/CleanSoftTissuePlayerController.h"
#include "Base/Support/GM/CleanSoftTissueGMCheatManager.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/UI/CleanSoftTissueUISubsystem.h"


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
	//兜底GM系统
	if (!CheatManager)
	{
		EnableCheats();
	}
#endif

	//鼠标模式
	this->bShowMouseCursor = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	//显示GM界面
	if (UCleanSoftTissueUISubsystem* UISubsystem = UCleanSoftTissueUISubsystem::Get(this))
	{
#if WITH_EDITOR
		//GM界面
		UISubsystem->ShowUI("GM");
		print_dev(GM, Display, TEXT("ACleanSoftTissuePlayerController::CreateInitializerUI GM panel created"));
#endif
	}
	else
	{
		print(UI, Error, TEXT("ACleanSoftTissuePlayerController::BeginPlay() UISubsystem not found"));
	}
}