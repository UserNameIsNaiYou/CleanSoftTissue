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
	StartupScenarioTag = FGameplayTag::RequestGameplayTag("Scenario.XunDao");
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

	//寻道挂机主玩法按类路径兜底注册，GameMode保持对具体玩法零编译依赖
	const FGameplayTag XunDaoTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.XunDao")), false);
	if (XunDaoTag.IsValid() && !ScenarioSubsystem->IsRegistered(XunDaoTag))
	{
		if (UClass* XunDaoClass = StaticLoadClass(ACleanSoftTissueScenarioBase::StaticClass(), nullptr, TEXT("/Script/CleanSoftTissue.XunDaoScenario")))
		{
			ScenarioSubsystem->RegisterScenario(XunDaoTag, XunDaoClass);
		}
	}

	FGameplayTag EffectiveStartupTag = StartupScenarioTag;
	if (XunDaoTag.IsValid() && ScenarioSubsystem->IsRegistered(XunDaoTag))
	{
		//仓库主玩法即寻道挂机，蓝图里残留的旧启动标签不再生效
		EffectiveStartupTag = XunDaoTag;
	}

	FString EnterError;
	if (!ScenarioSubsystem->EnterScenario(EffectiveStartupTag, EnterError))
	{
		print(Core, Error, TEXT("ACleanSoftTissueGameMode::InitializeScenarios enter startup scenario failed, tag=%s error=%s"), *EffectiveStartupTag.ToString(), *EnterError);
	}
}
//*******************************************************************初始化游戏玩法*******************************************************************//
