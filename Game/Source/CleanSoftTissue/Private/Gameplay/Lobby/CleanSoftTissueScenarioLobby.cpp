#include "Gameplay/Lobby/CleanSoftTissueScenarioLobby.h"

#include "Base/Support/Library/CleanSoftTissueCommonLibrary.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioSubsystem.h"
#include "Base/Support/UI/CleanSoftTissueUISubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Gameplay/Lobby/CleanSoftTissueDuoRoomWidget.h"
#include "Gameplay/Lobby/CleanSoftTissueHistoryWidget.h"
#include "Gameplay/Lobby/CleanSoftTissueLobbySettingsHelper.h"
#include "Gameplay/Lobby/CleanSoftTissueLobbyWidget.h"
#include "Gameplay/Lobby/CleanSoftTissueModeHubWidget.h"
#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"
#include "GameplayTagContainer.h"

namespace CleanSoftTissueScenarioLobbyPrivate
{
	const FName LobbyUIKey(TEXT("Lobby")); //纯标题大厅原生UI主键
	const FName ModeHubUIKey(TEXT("ModeHub")); //独立玩法选择界面原生UI主键
	const FName DuoRoomUIKey(TEXT("DuoRoom")); //双人好友房间模态界面主键
	const FName HistoryUIKey(TEXT("MatchHistory")); //历史战报回放模态界面主键

	//按GameInstance弱引用隔离多PIE窗口的大厅落位与音频首启状态
	TMap<TWeakObjectPtr<UGameInstance>, ECleanSoftTissueLobbyLandingView>& GetLandingViewMap()
	{
		static TMap<TWeakObjectPtr<UGameInstance>, ECleanSoftTissueLobbyLandingView> Map;
		return Map;
	}

	TSet<TWeakObjectPtr<UGameInstance>>& GetAudioInitializedSet()
	{
		static TSet<TWeakObjectPtr<UGameInstance>> Set;
		return Set;
	}

	void PruneStaleGameInstances()
	{
		TMap<TWeakObjectPtr<UGameInstance>, ECleanSoftTissueLobbyLandingView>& LandingMap = GetLandingViewMap();
		for (auto It = LandingMap.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}

		TSet<TWeakObjectPtr<UGameInstance>>& AudioSet = GetAudioInitializedSet();
		for (auto It = AudioSet.CreateIterator(); It; ++It)
		{
			if (!It->IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}

	UGameInstance* ResolveGameInstance(const UObject* WorldContextObject)
	{
		if (!WorldContextObject || !GEngine)
		{
			return nullptr;
		}
		if (const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull))
		{
			return World->GetGameInstance();
		}
		return nullptr;
	}
}

//*******************************************************************生命周期*******************************************************************//
//进入大厅场景，加载音频设置，静默登录并按落位规则展示视图
void ACleanSoftTissueScenarioLobby::OnEnter()
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;

	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioLobby::OnEnter Begin"));
	Super::OnEnter();

	bPendingAbandonActiveMatch = false;
	bSwitchingToMatch = false;
	PruneStaleGameInstances();

	UCleanSoftTissueCommonLibrary::ShowMouse(this, true);

	//冷启动首次加载并应用持久化音频设置（按GameInstance仅执行一次）
	UGameInstance* GI = GetGameInstance();
	if (GI && !GetAudioInitializedSet().Contains(GI))
	{
		GetAudioInitializedSet().Add(GI);
		FCleanSoftTissueLobbySettingsHelper::LoadAndApplyAudioSettings(GetWorld());
	}

	//唯一监听位：在ScenarioLobby生命周期内统一承接对局状态切入与旧局放弃闭环
	if (UCleanSoftTissueMatchSubsystem* MatchSubsystem = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSubsystem->OnMatchStateUpdated.RemoveAll(this);
		MatchSubsystem->OnMatchRequestFailed.RemoveAll(this);
		MatchSubsystem->OnRoomUpdated.RemoveAll(this);

		MatchSubsystem->OnMatchStateUpdated.AddDynamic(this, &ACleanSoftTissueScenarioLobby::HandleMatchStateUpdated);
		MatchSubsystem->OnMatchRequestFailed.AddDynamic(this, &ACleanSoftTissueScenarioLobby::HandleMatchRequestFailed);
		MatchSubsystem->OnRoomUpdated.AddDynamic(this, &ACleanSoftTissueScenarioLobby::HandleRoomUpdated);

		if (!MatchSubsystem->IsLoggedIn())
		{
			MatchSubsystem->LoginGuest();
		}
	}

	//按落位意图决定进入纯标题大厅或独立玩法选择界面
	ECleanSoftTissueLobbyLandingView LandingView = ECleanSoftTissueLobbyLandingView::Title;
	if (GI)
	{
		if (const ECleanSoftTissueLobbyLandingView* Found = GetLandingViewMap().Find(GI))
		{
			LandingView = *Found;
		}
	}

	if (LandingView == ECleanSoftTissueLobbyLandingView::ModeHub)
	{
		ShowModeHub();
	}
	else if (LandingView == ECleanSoftTissueLobbyLandingView::DuoRoom)
	{
		ShowModeHub();
		OpenDuoRoom();
	}
	else
	{
		ShowTitleLobby();
	}

	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioLobby::OnEnter End landing=%d"), static_cast<int32>(LandingView));
}

//退出大厅场景，解绑委托并清理全部大厅侧视图
void ACleanSoftTissueScenarioLobby::OnExit(const FString& AbortedReason)
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;

	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioLobby::OnExit reason=%s"), *AbortedReason);
	bPendingAbandonActiveMatch = false;
	bSwitchingToMatch = false;

	if (UCleanSoftTissueMatchSubsystem* MatchSubsystem = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSubsystem->OnMatchStateUpdated.RemoveAll(this);
		MatchSubsystem->OnMatchRequestFailed.RemoveAll(this);
		MatchSubsystem->OnRoomUpdated.RemoveAll(this);
	}

	//离开大厅进入玩法后，下次切回大厅默认直接落位玩法选择界面
	if (UGameInstance* GI = GetGameInstance())
	{
		if (!GetLandingViewMap().Contains(GI))
		{
			GetLandingViewMap().Add(GI, ECleanSoftTissueLobbyLandingView::ModeHub);
		}
	}

	HideAllLobbyViews();
	Super::OnExit(AbortedReason);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************视图调度*******************************************************************//
//获取当前活跃的大厅场景实例
ACleanSoftTissueScenarioLobby* ACleanSoftTissueScenarioLobby::GetActive(const UObject* WorldContextObject)
{
	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(WorldContextObject))
	{
		return Cast<ACleanSoftTissueScenarioLobby>(ScenarioSub->GetActiveScenarioInstance());
	}
	return nullptr;
}

//预设下次进入大厅时的目标落位视图
void ACleanSoftTissueScenarioLobby::SetNextLandingView(const UObject* WorldContextObject, ECleanSoftTissueLobbyLandingView LandingView)
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;
	PruneStaleGameInstances();
	if (UGameInstance* GI = ResolveGameInstance(WorldContextObject))
	{
		GetLandingViewMap().Add(GI, LandingView);
	}
}

//切回纯标题大厅并关闭玩法侧模态窗
void ACleanSoftTissueScenarioLobby::ShowTitleLobby()
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(DuoRoomUIKey);
		UISub->HideUI(HistoryUIKey);
		UISub->HideUI(ModeHubUIKey);
		UISub->ShowNativeUI(LobbyUIKey, UCleanSoftTissueLobbyWidget::StaticClass(), 10);
	}
}

//切换至独立玩法选择界面
void ACleanSoftTissueScenarioLobby::ShowModeHub()
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(LobbyUIKey);
		UUserWidget* Widget = UISub->ShowNativeUI(ModeHubUIKey, UCleanSoftTissueModeHubWidget::StaticClass(), 10);
		if (UCleanSoftTissueModeHubWidget* ModeHub = Cast<UCleanSoftTissueModeHubWidget>(Widget))
		{
			ModeHub->RefreshView();
		}
	}
}

//在玩法选择界面之上打开双人好友房间模态界面
void ACleanSoftTissueScenarioLobby::OpenDuoRoom()
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(HistoryUIKey);
		UUserWidget* Widget = UISub->ShowNativeUI(DuoRoomUIKey, UCleanSoftTissueDuoRoomWidget::StaticClass(), 65);
		if (UCleanSoftTissueDuoRoomWidget* DuoWidget = Cast<UCleanSoftTissueDuoRoomWidget>(Widget))
		{
			DuoWidget->RefreshRoomView();
		}
	}
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		if (MatchSub->IsLoggedIn() && !MatchSub->IsRequestInFlight())
		{
			MatchSub->FetchCurrentRoom();
		}
	}
}

//关闭双人好友房间模态界面
void ACleanSoftTissueScenarioLobby::CloseDuoRoom()
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(DuoRoomUIKey);
	}
}

//在玩法选择界面之上打开战绩与历史战报模态界面
void ACleanSoftTissueScenarioLobby::OpenHistory()
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(DuoRoomUIKey);
		UUserWidget* Widget = UISub->ShowNativeUI(HistoryUIKey, UCleanSoftTissueHistoryWidget::StaticClass(), 60);
		if (UCleanSoftTissueHistoryWidget* HistoryWidget = Cast<UCleanSoftTissueHistoryWidget>(Widget))
		{
			HistoryWidget->ResetSelectionAndRefresh(true);
		}
	}
}

//关闭战绩与历史战报模态界面
void ACleanSoftTissueScenarioLobby::CloseHistory()
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(HistoryUIKey);
	}
}

//发起历史战报重播并切入Scenario.Match
void ACleanSoftTissueScenarioLobby::StartHistoryReplay(const FString& BattleId)
{
	if (BattleId.IsEmpty())
	{
		return;
	}
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	MatchSub->BeginHistoryReplay(BattleId);
	CloseHistory();
	CloseDuoRoom();
	SetNextLandingView(this, ECleanSoftTissueLobbyLandingView::ModeHub);

	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
	{
		FString SwitchError;
		if (!ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Match")), false), SwitchError))
		{
			print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioLobby::StartHistoryReplay switch failed err=%s"), *SwitchError);
		}
	}
}

//直达演武测试沙盒Scenario.Default
void ACleanSoftTissueScenarioLobby::EnterBattleTest()
{
	CloseHistory();
	CloseDuoRoom();
	SetNextLandingView(this, ECleanSoftTissueLobbyLandingView::ModeHub);

	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
	{
		FString SwitchError;
		if (!ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Default")), false), SwitchError))
		{
			print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioLobby::EnterBattleTest switch failed err=%s"), *SwitchError);
		}
	}
}
//*******************************************************************视图调度*******************************************************************//


//*******************************************************************旧局放弃协调*******************************************************************//
//发起两段式放弃未完成旧局流程
void ACleanSoftTissueScenarioLobby::RequestAbandonActiveMatch(const FString& ActiveMatchId)
{
	if (ActiveMatchId.IsEmpty())
	{
		return;
	}
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		NotifyModeHubRefresh(TEXT("请求处理中，请稍候"), true);
		return;
	}
	bPendingAbandonActiveMatch = true;
	MatchSub->ResumeMatch(ActiveMatchId);
}

//取消未完成旧局放弃中间态
void ACleanSoftTissueScenarioLobby::CancelPendingAbandon()
{
	bPendingAbandonActiveMatch = false;
}
//*******************************************************************旧局放弃协调*******************************************************************//


//*******************************************************************子系统回调*******************************************************************//
//唯一监听位：处理放弃旧局闭环与切入Scenario.Match
void ACleanSoftTissueScenarioLobby::HandleMatchStateUpdated(const FCleanSoftTissueMatchModel& MatchModel, const FCleanSoftTissueBuildModel& BuildModel)
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (bPendingAbandonActiveMatch && MatchSub)
	{
		if (MatchModel.Phase == ECleanSoftTissueMatchPhase::Abandoned || MatchModel.Phase == ECleanSoftTissueMatchPhase::Finished)
		{
			bPendingAbandonActiveMatch = false;
			MatchSub->ClearLocalMatchState();
			NotifyModeHubRefresh(TEXT("旧对局已放弃，现在可以开启新对局。"), false);
			return;
		}
		MatchSub->AbandonMatch();
		return;
	}

	if (!MatchModel.bHasActiveMatch
		|| MatchModel.Phase == ECleanSoftTissueMatchPhase::Finished
		|| MatchModel.Phase == ECleanSoftTissueMatchPhase::Abandoned)
	{
		NotifyModeHubRefresh();
		return;
	}

	if (bSwitchingToMatch)
	{
		return;
	}
	bSwitchingToMatch = true;

	CloseDuoRoom();
	CloseHistory();
	SetNextLandingView(this, ECleanSoftTissueLobbyLandingView::ModeHub);

	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
	{
		FString SwitchError;
		if (!ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Match")), false), SwitchError))
		{
			bSwitchingToMatch = false;
			print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioLobby::HandleMatchStateUpdated switch failed err=%s"), *SwitchError);
		}
	}
}

//请求失败时强制复位放弃旧局中间态
void ACleanSoftTissueScenarioLobby::HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage)
{
	if (bPendingAbandonActiveMatch)
	{
		print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioLobby::HandleMatchRequestFailed reset pending abandon action=%s err=%s"),
			*ActionName, *ErrorMessage);
		bPendingAbandonActiveMatch = false;
	}
	bSwitchingToMatch = false;
}

//双人房进入对局时自动关闭等待室弹窗
void ACleanSoftTissueScenarioLobby::HandleRoomUpdated(const FCleanSoftTissueRoomInfo& RoomInfo)
{
	if (RoomInfo.Status == TEXT("in_match"))
	{
		CloseDuoRoom();
		NotifyModeHubRefresh(TEXT("房主已开局，正在同步进入双人对战..."), false);
	}
}
//*******************************************************************子系统回调*******************************************************************//


//*******************************************************************内部辅助*******************************************************************//
//隐藏大厅侧全部原生UI视图
void ACleanSoftTissueScenarioLobby::HideAllLobbyViews()
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(DuoRoomUIKey);
		UISub->HideUI(HistoryUIKey);
		UISub->HideUI(ModeHubUIKey);
		UISub->HideUI(LobbyUIKey);
	}
}

//刷新玩法选择界面并可选推送提示
void ACleanSoftTissueScenarioLobby::NotifyModeHubRefresh(const FString& OptionalToast, bool bIsError)
{
	using namespace CleanSoftTissueScenarioLobbyPrivate;
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		if (UCleanSoftTissueModeHubWidget* ModeHub = Cast<UCleanSoftTissueModeHubWidget>(UISub->GetWidget(ModeHubUIKey)))
		{
			ModeHub->RefreshView();
			if (!OptionalToast.IsEmpty())
			{
				ModeHub->SetToastMessage(OptionalToast, bIsError);
			}
		}
	}
}
//*******************************************************************内部辅助*******************************************************************//
