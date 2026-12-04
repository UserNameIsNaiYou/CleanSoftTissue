#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Base/Support/Network/CleanSoftTissueNetworkTypes.h"
#include "CleanSoftTissueNetworkSubsystem.generated.h"

//轻联网HTTP接入子系统：只做JSON请求收发，零Gameplay依赖
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueNetworkSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	//配置
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Network") const FCleanSoftTissueNetworkConfig& GetConfig() const; //读取当前网络配置
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void SetBaseUrl(const FString& InBaseUrl); //设置服务端根地址
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void SetAuthToken(const FString& InAuthToken); //设置JWT鉴权令牌
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void ClearAuthToken(); //清除JWT鉴权令牌
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Network") FString GetAuthToken() const; //读取当前JWT鉴权令牌
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Network") bool HasAuthToken() const; //查询是否已持有鉴权令牌
	//配置

	//请求
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void PostJson(const FString& Path, const FString& JsonBody, FCleanSoftTissueNetworkJsonResponse OnResponse); //发起异步POST请求
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Network") void GetJson(const FString& Path, FCleanSoftTissueNetworkJsonResponse OnResponse); //发起异步GET请求
	//请求

private:

	//请求派发
	void SendRequest(const FString& Verb, const FString& Path, const FString& JsonBody, FCleanSoftTissueNetworkJsonResponse OnResponse); //按动词与路径构造并发送HTTP请求
	//请求派发

	//运行时状态
	UPROPERTY() FCleanSoftTissueNetworkConfig Config = FCleanSoftTissueNetworkConfig(); //当前网络配置
	FString AuthToken = FString(); //当前Bearer鉴权令牌
	//运行时状态
};
