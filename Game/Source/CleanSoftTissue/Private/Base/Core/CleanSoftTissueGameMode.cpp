#include "Base/Core/CleanSoftTissueGameMode.h"
#include "Base/Core/CleanSoftTissuePlayerController.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioSubsystem.h"

//*******************************************************************生命周期*******************************************************************//
ACleanSoftTissueGameMode::ACleanSoftTissueGameMode()
{
	PlayerControllerClass = ACleanSoftTissuePlayerController::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
	StartupScenarioTag = FGameplayTag::RequestGameplayTag("Scenario.Default");
}

void ACleanSoftTissueGameMode::BeginPlay()
{
	Super::BeginPlay();
	print(Core, Display, TEXT("ACleanSoftTissueGameMode::BeginPlay"));

	InitializeScenarios();
}

void ACleanSoftTissueGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UCleanSoftTissueScenarioSubsystem* ScenarioSubsystem = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this);
	if (!ScenarioSubsystem)
	{
		print(Core, Error, TEXT("ACleanSoftTissueGameMode::Tick scenario subsystem not found"));
		return;
	}
	ScenarioSubsystem->Tick(DeltaSeconds);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************初始化游戏玩法*******************************************************************//
void ACleanSoftTissueGameMode::InitializeScenarios()
{
	UCleanSoftTissueScenarioSubsystem* ScenarioSubsystem = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this);
	if (!ScenarioSubsystem)
	{
		print(Core, Error, TEXT("ACleanSoftTissueGameMode::InitializeScenarios scenario subsystem not found"));
		return;
	}

	for (const TPair<FGameplayTag, TSubclassOf<ACleanSoftTissueScenarioBase>>& Pair : ScenarioClassTable)
	{
		ScenarioSubsystem->RegisterScenario(Pair.Key, Pair.Value);
	}

	const FGameplayTag LobbyTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Lobby")), false);
	if (LobbyTag.IsValid() && !ScenarioSubsystem->IsRegistered(LobbyTag))
	{
		if (UClass* LobbyClass = StaticLoadClass(ACleanSoftTissueScenarioBase::StaticClass(), nullptr, TEXT("/Script/CleanSoftTissue.CleanSoftTissueScenarioLobby")))
		{
			ScenarioSubsystem->RegisterScenario(LobbyTag, LobbyClass);
		}
	}
	const FGameplayTag MatchTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Match")), false);
	if (MatchTag.IsValid() && !ScenarioSubsystem->IsRegistered(MatchTag))
	{
		if (UClass* MatchClass = StaticLoadClass(ACleanSoftTissueScenarioBase::StaticClass(), nullptr, TEXT("/Script/CleanSoftTissue.CleanSoftTissueScenarioMatch")))
		{
			ScenarioSubsystem->RegisterScenario(MatchTag, MatchClass);
		}
	}

	const FGameplayTag EffectiveStartupTag = (bPreferLobbyOnStartup && LobbyTag.IsValid() && ScenarioSubsystem->IsRegistered(LobbyTag))
		? LobbyTag
		: StartupScenarioTag;

	FString EnterError;
	if (!ScenarioSubsystem->EnterScenario(EffectiveStartupTag, EnterError))
	{
		print(Core, Error, TEXT("ACleanSoftTissueGameMode::InitializeScenarios enter startup scenario failed, tag=%s error=%s"), *EffectiveStartupTag.ToString(), *EnterError);
	}
}
//*******************************************************************初始化游戏玩法*******************************************************************//
