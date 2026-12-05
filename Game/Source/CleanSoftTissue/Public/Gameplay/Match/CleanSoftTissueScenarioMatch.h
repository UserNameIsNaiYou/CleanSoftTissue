#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "Gameplay/Battle/CleanSoftTissueBattleReplayTypes.h"
#include "Gameplay/Match/CleanSoftTissueMatchTypes.h"
#include "CleanSoftTissueScenarioMatch.generated.h"

class UCleanSoftTissueBattlePlaybackComponent;
class UCleanSoftTissueBattleStageComponent;

//正式三玩法统一场景容器：协调商店备战，权威战报演出与终局结算
UCLASS(Blueprintable)
class CLEANSOFTTISSUE_API ACleanSoftTissueScenarioMatch : public ACleanSoftTissueScenarioBase
{
	GENERATED_BODY()

public:

	//生命周期
	ACleanSoftTissueScenarioMatch(); //构造并挂载舞台组件与战报播放器
	virtual void OnEnter() override; //进入对局场景并按当前阶段展示商店或拉取战报
	virtual void OnExit(const FString& AbortedReason) override; //退出对局场景并清理舞台与界面
	//生命周期

	//演出与对局桥接
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") bool IsMatchScenario() const; //向WBP_BattleHUD标识当前为正式对局场景
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") bool IsHistoryReplayMode() const; //向WBP_BattleHUD标识当前是否为历史战报回放
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") UCleanSoftTissueBattleStageComponent* GetBattleStageComponent() const; //获取舞台组件
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") UCleanSoftTissueBattlePlaybackComponent* GetBattlePlaybackComponent() const; //获取战报播放器
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void ReplayCurrentBattle(); //重播本回合权威战报
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void CompleteCurrentWatch(); //通知服务端完成观看并推进下回合或终局
	//演出与对局桥接

private:

	//阶段切换
	void SyncPhaseView(); //按MatchSubsystem当前阶段切换商店或战报演出
	void ShowShopPhase(); //隐藏战斗舞台与HUD并显示商店或结算界面
	void EnterWatchPhase(const FString& BattleId); //隐藏商店界面并请求指定战报
	void StartReplayPlayback(const FBattleReplayPacket& Packet); //搭建Spine舞台，展示HUD并开始演出
	bool HandleDeferredReturnToLobby(float DeltaTime); //下一帧安全切回大厅场景
	//阶段切换

	//子系统回调
	UFUNCTION() void HandleMatchStateUpdated(const FCleanSoftTissueMatchModel& MatchModel, const FCleanSoftTissueBuildModel& BuildModel); //响应阶段切换
	UFUNCTION() void HandleBattleReplayReady(const FString& BattleId, const FBattleReplayPacket& Packet); //收到战报剧本后驱动舞台演出
	UFUNCTION() void HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage); //战报请求失败时回退提示
	//子系统回调

	//组件与缓存
	UPROPERTY(VisibleAnywhere, Category = "CleanSoftTissue|Match") TObjectPtr<UCleanSoftTissueBattleStageComponent> BattleStageComponent = nullptr; //2D战斗舞台组件
	UPROPERTY(VisibleAnywhere, Category = "CleanSoftTissue|Match") TObjectPtr<UCleanSoftTissueBattlePlaybackComponent> BattlePlaybackComponent = nullptr; //纯战报演出播放器
	UPROPERTY() FBattleReplayPacket CachedReplayPacket; //当前回合缓存战报（支持重播）
	FTSTicker::FDelegateHandle DeferredLobbyReturnTickerHandle; //延后切回大厅的定时器句柄
	FString RequestedBattleId = FString(); //正在向服务端请求的战报编号
	FString PlayingBattleId = FString(); //已就绪并正在播放的战报编号
	bool bHasCachedReplay = false; //是否已缓存本回合战报
	bool bHistoryReplayMode = false; //当前是否处于历史战报回放模式
	//组件与缓存
};
