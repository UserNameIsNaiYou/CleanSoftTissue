#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioSubsystem.h"
#include "Base/Support/UI/CleanSoftTissueUISubsystem.h"
#include "Engine/GameInstance.h"

//Tick由子系统调用
ACleanSoftTissueScenarioBase::ACleanSoftTissueScenarioBase()
{
	PrimaryActorTick.bCanEverTick = false;
}

UCleanSoftTissueScenarioSubsystem* ACleanSoftTissueScenarioBase::GetScenarioSubsystem() const
{
	return UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this);
}

bool ACleanSoftTissueScenarioBase::CanEnter(FString& OutBlockReason)
{
	return true;
}

void ACleanSoftTissueScenarioBase::OnEnter()
{
}

void ACleanSoftTissueScenarioBase::OnTick(float DeltaSeconds)
{
	
}

void ACleanSoftTissueScenarioBase::OnExit(const FString& Reason)
{
}

void ACleanSoftTissueScenarioBase::ShowUI(FName KeyName)
{
	if (KeyName.IsNone())
	{
		return;
	}

	if (UCleanSoftTissueUISubsystem* UISubsystem = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISubsystem->ShowUI(KeyName);
	}
	else
	{
		print(Scenario, Error, TEXT("ACleanSoftTissueScenarioBase::ShowUI UI subsystem not found, key=%s"), *KeyName.ToString());
	}
}

void ACleanSoftTissueScenarioBase::HideUI(FName KeyName)
{
	if (UCleanSoftTissueUISubsystem* UISubsystem = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISubsystem->HideUI(KeyName);
	}
}

void ACleanSoftTissueScenarioBase::SetupGMCommands()
{
	
}
