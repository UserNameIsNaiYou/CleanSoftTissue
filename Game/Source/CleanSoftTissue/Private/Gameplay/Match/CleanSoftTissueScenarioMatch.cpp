#include "Gameplay/Match/CleanSoftTissueScenarioMatch.h"

#include "Base/Support/Library/CleanSoftTissueCommonLibrary.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioSubsystem.h"
#include "Base/Support/UI/CleanSoftTissueUISubsystem.h"
#include "Gameplay/Battle/CleanSoftTissueBattlePlaybackComponent.h"
#include "Gameplay/Battle/CleanSoftTissueBattleStageComponent.h"
#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"
#include "Gameplay/Match/CleanSoftTissueShopWidget.h"
#include "GameplayTagContainer.h"

namespace CleanSoftTissueScenarioMatchPrivate
{
	const FName ShopUIKey(TEXT("MatchShop")); //商店与结算原生UI主键
	const FName BattleHudUIKey(TEXT("hud")); //复用现有战斗HUD主键
}

//*******************************************************************生命周期*******************************************************************//
//构造并挂载舞台组件与战报播放器
ACleanSoftTissueScenarioMatch::ACleanSoftTissueScenarioMatch()
{
	BattleStageComponent = CreateDefaultSubobject<UCleanSoftTissueBattleStageComponent>(TEXT("BattleStageComponent"));
	BattlePlaybackComponent = CreateDefaultSubobject<UCleanSoftTissueBattlePlaybackComponent>(TEXT("BattlePlaybackComponent"));
	if (BattlePlaybackComponent)
	{
		BattlePlaybackComponent->SetStageComponent(BattleStageComponent);
	}
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

//进入对局场景并按当前阶段展示商店或拉取战报
void ACleanSoftTissueScenarioMatch::OnEnter()
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioMatch::OnEnter Begin"));
	Super::OnEnter();

	RequestedBattleId.Empty();
	PlayingBattleId.Empty();
	bHasCachedReplay = false;
	bHistoryReplayMode = false;
	if (DeferredLobbyReturnTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(DeferredLobbyReturnTickerHandle);
		DeferredLobbyReturnTickerHandle.Reset();
	}
	UCleanSoftTissueCommonLibrary::ShowMouse(this, true);

	if (BattleStageComponent)
	{
		BattleStageComponent->InitializeStage();
	}

	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnMatchStateUpdated.RemoveAll(this);
		MatchSub->OnBattleReplayReady.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);

		MatchSub->OnMatchStateUpdated.AddDynamic(this, &ACleanSoftTissueScenarioMatch::HandleMatchStateUpdated);
		MatchSub->OnBattleReplayReady.AddDynamic(this, &ACleanSoftTissueScenarioMatch::HandleBattleReplayReady);
		MatchSub->OnMatchRequestFailed.AddDynamic(this, &ACleanSoftTissueScenarioMatch::HandleMatchRequestFailed);

		if (MatchSub->HasPendingHistoryReplay())
		{
			bHistoryReplayMode = true;
			EnterWatchPhase(MatchSub->GetPendingHistoryReplayBattleId());
			print(Scenario, Display, TEXT("ACleanSoftTissueScenarioMatch::OnEnter End historyReplay=true"));
			return;
		}

		if (!MatchSub->HasActiveMatch())
		{
			DeferredLobbyReturnTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
				FTickerDelegate::CreateUObject(this, &ACleanSoftTissueScenarioMatch::HandleDeferredReturnToLobby),
				0.0f);
			print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioMatch::OnEnter no active match, deferred switch to lobby"));
			return;
		}
		SyncPhaseView();
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioMatch::OnEnter End"));
}

//退出对局场景并清理舞台与界面
void ACleanSoftTissueScenarioMatch::OnExit(const FString& AbortedReason)
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioMatch::OnExit reason=%s"), *AbortedReason);
	if (DeferredLobbyReturnTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(DeferredLobbyReturnTickerHandle);
		DeferredLobbyReturnTickerHandle.Reset();
	}
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnMatchStateUpdated.RemoveAll(this);
		MatchSub->OnBattleReplayReady.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
		if (bHistoryReplayMode)
		{
			MatchSub->ClearHistoryReplay();
		}
	}
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(CleanSoftTissueScenarioMatchPrivate::ShopUIKey);
		UISub->HideUI(CleanSoftTissueScenarioMatchPrivate::BattleHudUIKey);
	}
	if (BattlePlaybackComponent)
	{
		BattlePlaybackComponent->StopPlayback();
	}
	if (BattleStageComponent)
	{
		BattleStageComponent->ClearStage();
	}
	RequestedBattleId.Empty();
	PlayingBattleId.Empty();
	bHasCachedReplay = false;
	bHistoryReplayMode = false;
	Super::OnExit(AbortedReason);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************演出与对局桥接*******************************************************************//
//向WBP_BattleHUD标识当前为正式对局场景
bool ACleanSoftTissueScenarioMatch::IsMatchScenario() const
{
	return true;
}

//向WBP_BattleHUD标识当前是否为历史战报回放
bool ACleanSoftTissueScenarioMatch::IsHistoryReplayMode() const
{
	return bHistoryReplayMode;
}

//获取舞台组件
UCleanSoftTissueBattleStageComponent* ACleanSoftTissueScenarioMatch::GetBattleStageComponent() const
{
	return BattleStageComponent;
}

//获取战报播放器
UCleanSoftTissueBattlePlaybackComponent* ACleanSoftTissueScenarioMatch::GetBattlePlaybackComponent() const
{
	return BattlePlaybackComponent;
}

//重播本回合权威战报
void ACleanSoftTissueScenarioMatch::ReplayCurrentBattle()
{
	if (!bHasCachedReplay)
	{
		print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioMatch::ReplayCurrentBattle no cached replay"));
		return;
	}
	StartReplayPlayback(CachedReplayPacket);
}

//通知服务端完成观看并推进下回合或终局
void ACleanSoftTissueScenarioMatch::CompleteCurrentWatch()
{
	if (BattlePlaybackComponent)
	{
		BattlePlaybackComponent->StopPlayback();
	}
	if (bHistoryReplayMode)
	{
		if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
		{
			MatchSub->ClearHistoryReplay();
		}
		if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
		{
			FString Err;
			ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Lobby")), false), Err);
		}
		return;
	}
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->CompleteWatch();
	}
}
//*******************************************************************演出与对局桥接*******************************************************************//


//*******************************************************************阶段切换*******************************************************************//
//按MatchSubsystem当前阶段切换商店或战报演出
void ACleanSoftTissueScenarioMatch::SyncPhaseView()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub || !MatchSub->HasActiveMatch())
	{
		return;
	}
	const FCleanSoftTissueMatchModel& Match = MatchSub->GetCurrentMatch();
	if (Match.Phase == ECleanSoftTissueMatchPhase::Watch && !Match.LastBattleId.IsEmpty())
	{
		EnterWatchPhase(Match.LastBattleId);
	}
	else
	{
		ShowShopPhase();
	}
}

//隐藏战斗舞台与HUD并显示商店或结算界面
void ACleanSoftTissueScenarioMatch::ShowShopPhase()
{
	RequestedBattleId.Empty();
	PlayingBattleId.Empty();
	bHasCachedReplay = false;
	if (BattlePlaybackComponent)
	{
		BattlePlaybackComponent->StopPlayback();
	}
	if (BattleStageComponent)
	{
		BattleStageComponent->ClearStage();
	}
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(CleanSoftTissueScenarioMatchPrivate::BattleHudUIKey);
		UISub->ShowNativeUI(CleanSoftTissueScenarioMatchPrivate::ShopUIKey, UCleanSoftTissueShopWidget::StaticClass(), 10);
	}
}

//隐藏商店界面并请求指定战报
void ACleanSoftTissueScenarioMatch::EnterWatchPhase(const FString& BattleId)
{
	if (BattleId.IsEmpty() || PlayingBattleId == BattleId || RequestedBattleId == BattleId)
	{
		return;
	}
	RequestedBattleId = BattleId;
	PlayingBattleId.Empty();
	bHasCachedReplay = false;
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(CleanSoftTissueScenarioMatchPrivate::ShopUIKey);
	}
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->FetchBattleReplay(BattleId);
	}
}

//搭建Spine舞台，展示HUD并开始演出
void ACleanSoftTissueScenarioMatch::StartReplayPlayback(const FBattleReplayPacket& Packet)
{
	if (!BattleStageComponent || !BattlePlaybackComponent)
	{
		return;
	}
	BattlePlaybackComponent->StopPlayback();
	BattleStageComponent->ClearStage();

	if (!BattleStageComponent->BuildStageFromPacket(Packet))
	{
		print(Scenario, Error, TEXT("ACleanSoftTissueScenarioMatch::StartReplayPlayback build stage failed battleId=%s"), *Packet.BattleID);
		ShowShopPhase();
		return;
	}

	//先ShowUI确保WBP_BattleHUD在Construct里绑好Playback委托，再开始PlayReplay
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(CleanSoftTissueScenarioMatchPrivate::ShopUIKey);
		UISub->ShowUI(CleanSoftTissueScenarioMatchPrivate::BattleHudUIKey);
	}
	BattlePlaybackComponent->PlayReplay(Packet);
}

//下一帧安全切回大厅场景
bool ACleanSoftTissueScenarioMatch::HandleDeferredReturnToLobby(float DeltaTime)
{
	DeferredLobbyReturnTickerHandle.Reset();
	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
	{
		FString Err;
		ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Lobby")), false), Err);
	}
	return false;
}
//*******************************************************************阶段切换*******************************************************************//


//*******************************************************************子系统回调*******************************************************************//
//响应阶段切换
void ACleanSoftTissueScenarioMatch::HandleMatchStateUpdated(const FCleanSoftTissueMatchModel& MatchModel, const FCleanSoftTissueBuildModel& BuildModel)
{
	if (bHistoryReplayMode)
	{
		return;
	}
	SyncPhaseView();
}

//收到战报剧本后驱动舞台演出
void ACleanSoftTissueScenarioMatch::HandleBattleReplayReady(const FString& BattleId, const FBattleReplayPacket& Packet)
{
	if (!RequestedBattleId.IsEmpty() && !BattleId.IsEmpty() && RequestedBattleId != BattleId)
	{
		print_dev(Scenario, Warning, TEXT("ACleanSoftTissueScenarioMatch::HandleBattleReplayReady ignored stale battle=%s expected=%s"),
			*BattleId, *RequestedBattleId);
		return;
	}
	RequestedBattleId.Empty();
	PlayingBattleId = BattleId;
	CachedReplayPacket = Packet;
	bHasCachedReplay = true;
	StartReplayPlayback(CachedReplayPacket);
}

//战报请求失败时回退提示
void ACleanSoftTissueScenarioMatch::HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage)
{
	if (ActionName == TEXT("FetchBattleReplay"))
	{
		RequestedBattleId.Empty();
		PlayingBattleId.Empty();
		bHasCachedReplay = false;
		print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioMatch::HandleMatchRequestFailed fetch replay failed err=%s"), *ErrorMessage);
		if (bHistoryReplayMode)
		{
			CompleteCurrentWatch();
			return;
		}
		ShowShopPhase();
	}
}
//*******************************************************************子系统回调*******************************************************************//
