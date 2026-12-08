#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Base/Support/Network/CleanSoftTissueNetworkTypes.h"
#include "Gameplay/Battle/CleanSoftTissueBattleReplayTypes.h"
#include "Gameplay/Match/CleanSoftTissueMatchTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CleanSoftTissueMatchSubsystem.generated.h"

class FJsonObject;

//游客鉴权更新通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueAuthUpdatedSig, bool, bSuccess, const FString&, ErrorMessage);

//对局与商店状态刷新通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueMatchStateUpdatedSig, const FCleanSoftTissueMatchModel&, MatchModel, const FCleanSoftTissueBuildModel&, BuildModel);

//战报剧本下载完成通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueMatchBattleReplayReadySig, const FString&, BattleId, const FBattleReplayPacket&, Packet);

//对局业务请求失败通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueMatchRequestFailedSig, const FString&, ActionName, const FString&, ErrorMessage);

//历史对局与战绩统计刷新通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueMatchHistoryUpdatedSig, const FCleanSoftTissuePlayerStats&, Stats, const TArray<FCleanSoftTissueMatchHistoryItem>&, HistoryMatches);

//双人好友房间状态刷新通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueRoomUpdatedSig, const FCleanSoftTissueRoomInfo&, RoomInfo);

//跨Scenario持久对局会话子系统：管理游客鉴权，商店构筑请求与战报拉取
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueMatchSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	//子系统获取
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match", meta = (WorldContext = "WorldContextObject")) static UCleanSoftTissueMatchSubsystem* Get(const UObject* WorldContextObject); //按世界上下文获取对局子系统
	//子系统获取

	//生命周期
	virtual void Initialize(FSubsystemCollectionBase& Collection) override; //初始化并读取或生成游客设备编号
	virtual void Deinitialize() override; //清理运行时状态
	//生命周期

	//鉴权与资料
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void LoginGuest(const FString& OptionalDisplayName = TEXT("")); //使用本机游客设备号登录服务端
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void UpdateDisplayName(const FString& NewDisplayName); //修改玩家昵称
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const FCleanSoftTissueUserProfile& GetUserProfile() const; //读取当前玩家档案
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") bool IsLoggedIn() const; //查询是否已登录
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") bool IsRequestInFlight() const; //查询是否存在进行中的请求
	//鉴权与资料

	//对局与商店请求
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void StartMatch(const FString& Mode = TEXT("solo")); //开启新对局
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void ResumeMatch(const FString& MatchId); //拉取并恢复指定对局
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void RefreshCurrentMatch(); //刷新当前对局权威状态
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void RollShop(); //刷新商店
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void ToggleFreezeSlot(int32 SlotIndex); //切换指定货架槽位冻结状态
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void BuyShopSlot(int32 SlotIndex); //购买指定商店槽位
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void SellOwnedItem(const FString& ItemKind, const FString& ItemTag); //卖出已持有灵宠，招式或秘术
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void ChooseOption(const FString& ChoiceId, const FString& OptionTag); //提交当前待确认的通用多选一事件（如开局道体三选一）
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void EndTurn(); //锁定阵容并触发本回合战斗
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void FetchBattleReplay(const FString& BattleId); //按战报编号下载权威战报
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void CompleteWatch(); //完成战报演出并推进下一回合或终局
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void AbandonMatch(); //中途放弃当前对局
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void FetchMatchHistory(); //拉取近期历史对局，战报列表与战绩统计
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void BeginHistoryReplay(const FString& BattleId); //设置待播放的历史战报编号并标记回放模式
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void ClearHistoryReplay(); //清除历史战报回放上下文
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void ClearLocalMatchState(); //清空本地缓存对局态
	//对局与商店请求

	//双人房间请求
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void CreateDuoRoom(int32 MaxLives = 6, int32 TurnDurationSec = 60); //创建4位房间码好友双人房
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void JoinDuoRoom(const FString& RoomCode); //按4位房间码加入好友双人房
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void StartDuoRoom(); //由房主正式开始双人1v1实时对局
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void LeaveDuoRoom(); //退出当前等待中的双人房间
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void FetchCurrentRoom(); //拉取当前所在等待房（轮询兜底）
	//双人房间请求

	//状态查询
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const FCleanSoftTissueMatchModel& GetCurrentMatch() const; //读取当前对局模型
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const FCleanSoftTissueBuildModel& GetCurrentBuild() const; //读取当前商店构筑模型
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") bool HasActiveMatch() const; //查询是否存在有效对局会话
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const FBattleReplayPacket& GetLastReplayPacket() const; //读取最近一次下载的战报剧本
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const FCleanSoftTissuePlayerStats& GetPlayerStats() const; //读取玩家随机匹配战绩统计
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const TArray<FCleanSoftTissueMatchHistoryItem>& GetMatchHistory() const; //读取最近拉取的历史对局列表
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") bool HasPendingHistoryReplay() const; //查询是否处于历史战报重播模式
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const FString& GetPendingHistoryReplayBattleId() const; //读取待重播的历史战报编号
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const FCleanSoftTissueRoomInfo& GetCurrentRoom() const; //读取当前双人房间状态
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") bool IsInWaitingRoom() const; //查询是否处于等待中的双人房间
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") float GetRemainingTurnSeconds() const; //计算当前回合剩余倒计时秒数（无倒计时返回-1）
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") bool IsWebSocketConnected() const; //查询WebSocket长连接当前是否在线
	//状态查询

	//事件总线
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Match") FCleanSoftTissueAuthUpdatedSig OnAuthUpdated; //鉴权更新广播
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Match") FCleanSoftTissueMatchStateUpdatedSig OnMatchStateUpdated; //对局与商店状态刷新广播
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Match") FCleanSoftTissueMatchBattleReplayReadySig OnBattleReplayReady; //战报剧本就绪广播
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Match") FCleanSoftTissueMatchRequestFailedSig OnMatchRequestFailed; //业务请求失败广播
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Match") FCleanSoftTissueMatchHistoryUpdatedSig OnMatchHistoryUpdated; //历史对局与战绩统计刷新广播
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Match") FCleanSoftTissueRoomUpdatedSig OnRoomUpdated; //双人好友房间刷新广播
	//事件总线

private:

	//响应回调
	UFUNCTION() void HandleAuthResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody); //处理游客登录与改名响应
	UFUNCTION() void HandleMatchPayloadResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody); //处理对局与商店状态响应
	UFUNCTION() void HandleBattleReplayResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody); //处理战报剧本响应
	UFUNCTION() void HandleMatchHistoryResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody); //处理历史对局与战绩统计响应
	UFUNCTION() void HandleRoomResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody); //处理双人房间建房进房退房查询响应
	UFUNCTION() void HandleWebSocketEvent(const FString& EventType, const FString& RawJson); //处理服务端WebSocket推送的room_updated与match_changed事件
	UFUNCTION() void HandleWebSocketStateChanged(bool bConnected); //断线重连成功后主动校准当前对局或房间状态
	//响应回调

	//工具函数
	FString LoadOrCreateGuestDeviceId() const; //读取或生成持久化游客设备编号
	FString NextRequestId() const; //生成单次写操作幂等编号
	bool BeginRequest(const FString& ActionName); //加锁发起单次请求
	void EndRequest(); //释放进行中标记并排期下一帧消费排队同步任务
	void ScheduleDeferredSync(); //排期在下一帧消费排队的战报或状态同步请求
	bool HandleDeferredSyncTick(float DeltaTime); //下一帧消费排队中的战报或状态同步任务
	void RequestMatchSync(const FString& MatchId); //立即或排队向服务端拉取最新对局状态
	bool HandleFallbackPollTick(float DeltaTime); //等待房与双人等待阶段的低频轮询兜底
	bool ParseMatchPayload(const FString& JsonBody, FString& OutError); //解析对局与构筑联合JSON
	static FString ExtractErrorMessage(const FString& ResponseBody, int32 StatusCode, ECleanSoftTissueNetworkResult Result); //提取服务端错误摘要
	//工具函数

	//运行时状态
	UPROPERTY() FCleanSoftTissueUserProfile UserProfile = FCleanSoftTissueUserProfile(); //玩家档案
	UPROPERTY() FCleanSoftTissueMatchModel CurrentMatch = FCleanSoftTissueMatchModel(); //当前对局状态
	UPROPERTY() FCleanSoftTissueBuildModel CurrentBuild = FCleanSoftTissueBuildModel(); //当前商店构筑状态
	UPROPERTY() FCleanSoftTissueRoomInfo CurrentRoom = FCleanSoftTissueRoomInfo(); //当前双人好友房间状态
	UPROPERTY() FCleanSoftTissuePlayerStats PlayerStats = FCleanSoftTissuePlayerStats(); //玩家战绩统计缓存
	UPROPERTY() TArray<FCleanSoftTissueMatchHistoryItem> CachedMatchHistory; //最近拉取的历史对局列表
	UPROPERTY() FBattleReplayPacket LastReplayPacket; //最近下载的战报剧本
	FTSTicker::FDelegateHandle FallbackPollTickerHandle; //低频兜底轮询定时器句柄
	FTSTicker::FDelegateHandle DeferredSyncTickerHandle; //下一帧消费排队请求的定时器句柄
	double LastServerSyncPlatformSeconds = 0.0; //最近一次收到服务端时间戳时的本地单调时钟秒数
	FString GuestDeviceId = FString(); //本机游客设备号
	FString PendingActionName = FString(); //当前进行中的动作名
	FString PendingBattleId = FString(); //当前拉取中的战报编号
	FString PendingFetchReplayBattleId = FString(); //并发期间排队等待拉取的战报编号
	FString PendingHistoryReplayBattleId = FString(); //历史重播模式待播放战报编号
	FString PendingSyncMatchId = FString(); //并发期间排队等待同步的对局编号
	bool bPendingRoomSync = false; //并发期间排队等待同步的房间标记
	bool bRequestInFlight = false; //是否正在等待服务端响应
	//运行时状态
};
