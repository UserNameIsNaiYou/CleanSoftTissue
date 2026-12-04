#include "Gameplay/Lobby/CleanSoftTissueScenarioLobby.h"

#include "Base/Support/Library/CleanSoftTissueCommonLibrary.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/UI/CleanSoftTissueUISubsystem.h"
#include "Gameplay/Lobby/CleanSoftTissueLobbyWidget.h"
#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"

namespace
{
	const FName LobbyUIKey(TEXT("Lobby")); //主大厅原生UI主键
}

//*******************************************************************生命周期*******************************************************************//
//进入主大厅并触发自动游客登录
void ACleanSoftTissueScenarioLobby::OnEnter()
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioLobby::OnEnter Begin"));
	Super::OnEnter();

	UCleanSoftTissueCommonLibrary::ShowMouse(this, true);
	if (UCleanSoftTissueUISubsystem* UISubsystem = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISubsystem->ShowNativeUI(LobbyUIKey, UCleanSoftTissueLobbyWidget::StaticClass(), 10);
	}

	if (UCleanSoftTissueMatchSubsystem* MatchSubsystem = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		if (!MatchSubsystem->IsLoggedIn())
		{
			MatchSubsystem->LoginGuest();
		}
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioLobby::OnEnter End"));
}

//退出主大厅并隐藏界面
void ACleanSoftTissueScenarioLobby::OnExit(const FString& AbortedReason)
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioLobby::OnExit reason=%s"), *AbortedReason);
	if (UCleanSoftTissueUISubsystem* UISubsystem = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISubsystem->HideUI(LobbyUIKey);
	}
	Super::OnExit(AbortedReason);
}
//*******************************************************************生命周期*******************************************************************//
