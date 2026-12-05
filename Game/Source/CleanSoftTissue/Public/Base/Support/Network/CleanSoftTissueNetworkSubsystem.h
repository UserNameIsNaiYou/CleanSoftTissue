#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Base/Support/Network/CleanSoftTissueNetworkTypes.h"
#include "CleanSoftTissueNetworkSubsystem.generated.h"

class IWebSocket;

//轻联网HTTP与WebSocket接入子系统：只做JSON请求收发与长连接推送，零Gameplay依赖
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueNetworkSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	//生命周期
	virtual void Deinitialize() override; //关闭WebSocket长连接并清理心跳与重连定时器
	//生命周期

	//配置
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Network") const FCleanSoftTissueNetworkConfig& GetConfig() const; //读取当前网络配置
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void SetBaseUrl(const FString& InBaseUrl); //设置服务端根地址
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void SetAuthToken(const FString& InAuthToken); //设置JWT鉴权令牌
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void ClearAuthToken(); //清除JWT鉴权令牌并断开WebSocket
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Network") FString GetAuthToken() const; //读取当前JWT鉴权令牌
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Network") bool HasAuthToken() const; //查询是否已持有鉴权令牌
	//配置

	//请求
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void PostJson(const FString& Path, const FString& JsonBody, FCleanSoftTissueNetworkJsonResponse OnResponse); //发起异步POST请求
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void GetJson(const FString& Path, FCleanSoftTissueNetworkJsonResponse OnResponse); //发起异步GET请求
	//请求

	//长连接
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void ConnectWebSocket(); //按当前JWT与根地址建立WebSocket长连接
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void DisconnectWebSocket(); //主动断开WebSocket长连接并停止重连
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Network") bool IsWebSocketConnected() const; //查询WebSocket当前是否已连通
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void SendWebSocketText(const FString& Message); //发送原始WebSocket文本帧
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Network") FCleanSoftTissueWebSocketEventSig OnWebSocketEvent; //服务端推送事件广播
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Network") FCleanSoftTissueWebSocketStateSig OnWebSocketStateChanged; //连接状态变化广播
	//长连接

private:

	//请求派发
	void SendRequest(const FString& Verb, const FString& Path, const FString& JsonBody, FCleanSoftTissueNetworkJsonResponse OnResponse); //按动词与路径构造并发送HTTP请求
	//请求派发

	//长连接维护
	void OpenWebSocketNow(); //创建并连接底层IWebSocket实例
	void CloseActiveSocket(); //解绑回调并关闭当前底层Socket
	void ScheduleReconnect(); //按指数退避计划下一次重连
	void StartHeartbeatTicker(); //启动15秒心跳定时器
	void StopAllTickers(); //停止心跳与重连定时器
	bool HandleHeartbeatTick(float DeltaTime); //周期发送ping帧保活
	bool HandleReconnectTick(float DeltaTime); //到达退避时刻后执行重连
	FString BuildWebSocketUrl() const; //把HTTP根地址转换为带token的WS地址
	//长连接维护

	//运行时状态
	UPROPERTY() FCleanSoftTissueNetworkConfig Config = FCleanSoftTissueNetworkConfig(); //当前网络配置
	FString AuthToken = FString(); //当前Bearer鉴权令牌
	TSharedPtr<IWebSocket> ActiveSocket; //当前活跃WebSocket连接
	FTSTicker::FDelegateHandle HeartbeatTickerHandle; //心跳定时器句柄
	FTSTicker::FDelegateHandle ReconnectTickerHandle; //重连定时器句柄
	bool bWantWebSocketConnected = false; //是否期望保持长连接在线
	bool bWebSocketConnected = false; //当前连接状态缓存
	int32 ReconnectAttemptCount = 0; //连续重连次数
	//运行时状态
};
