#pragma once

#include "CoreMinimal.h"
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
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void EndTurn(); //锁定阵容并触发本回合战斗
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void FetchBattleReplay(const FString& BattleId); //按战报编号下载权威战报
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void CompleteWatch(); //完成战报演出并推进下一回合或终局
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void AbandonMatch(); //中途放弃当前对局
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Match") void ClearLocalMatchState(); //清空本地缓存对局态
	//对局与商店请求

	//状态查询
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const FCleanSoftTissueMatchModel& GetCurrentMatch() const; //读取当前对局模型
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const FCleanSoftTissueBuildModel& GetCurrentBuild() const; //读取当前商店构筑模型
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") bool HasActiveMatch() const; //查询是否存在有效对局会话
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Match") const FBattleReplayPacket& GetLastReplayPacket() const; //读取最近一次下载的战报剧本
	//状态查询

	//事件总线
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Match") FCleanSoftTissueAuthUpdatedSig OnAuthUpdated; //鉴权更新广播
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Match") FCleanSoftTissueMatchStateUpdatedSig OnMatchStateUpdated; //对局与商店状态刷新广播
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Match") FCleanSoftTissueMatchBattleReplayReadySig OnBattleReplayReady; //战报剧本就绪广播
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Match") FCleanSoftTissueMatchRequestFailedSig OnMatchRequestFailed; //业务请求失败广播
	//事件总线

private:

	//响应回调
	UFUNCTION() void HandleAuthResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody); //处理游客登录与改名响应
	UFUNCTION() void HandleMatchPayloadResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody); //处理对局与商店状态响应
	UFUNCTION() void HandleBattleReplayResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody); //处理战报剧本响应
	//响应回调

	//工具函数
	FString LoadOrCreateGuestDeviceId() const; //读取或生成持久化游客设备编号
	FString NextRequestId() const; //生成单次写操作幂等编号
	bool BeginRequest(const FString& ActionName); //加锁发起单次请求
	void EndRequest(); //释放进行中标记
	bool ParseMatchPayload(const FString& JsonBody, FString& OutError); //解析对局与构筑联合JSON
	static FString ExtractErrorMessage(const FString& ResponseBody, int32 StatusCode, ECleanSoftTissueNetworkResult Result); //提取服务端错误摘要
	//工具函数

	//运行时状态
	UPROPERTY() FCleanSoftTissueUserProfile UserProfile = FCleanSoftTissueUserProfile(); //玩家档案
	UPROPERTY() FCleanSoftTissueMatchModel CurrentMatch = FCleanSoftTissueMatchModel(); //当前对局状态
	UPROPERTY() FCleanSoftTissueBuildModel CurrentBuild = FCleanSoftTissueBuildModel(); //当前商店构筑状态
	UPROPERTY() FBattleReplayPacket LastReplayPacket; //最近下载的战报剧本
	FString GuestDeviceId = FString(); //本机游客设备号
	FString PendingActionName = FString(); //当前进行中的动作名
	FString PendingBattleId = FString(); //当前拉取中的战报编号
	bool bRequestInFlight = false; //是否正在等待服务端响应
	//运行时状态
};
