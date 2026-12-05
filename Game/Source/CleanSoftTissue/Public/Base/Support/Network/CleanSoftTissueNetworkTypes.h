#pragma once

#include "CoreMinimal.h"
#include "CleanSoftTissueNetworkTypes.generated.h"

//网络请求结果
UENUM(BlueprintType)
enum class ECleanSoftTissueNetworkResult : uint8
{
	Success UMETA(DisplayName = "请求成功"),
	RequestFailed UMETA(DisplayName = "请求未送达"),
	BadStatusCode UMETA(DisplayName = "状态码异常"),
};

//网络子系统配置
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueNetworkConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network") FString BaseUrl = TEXT("http://127.0.0.1:18080"); //服务端根地址
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network") float TimeoutSeconds = 10.0f; //单次请求超时秒数
};

//JSON请求完成通知
DECLARE_DYNAMIC_DELEGATE_ThreeParams(FCleanSoftTissueNetworkJsonResponse, ECleanSoftTissueNetworkResult, Result, int32, StatusCode, const FString&, ResponseBody);

//WebSocket推送事件通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueWebSocketEventSig, const FString&, EventType, const FString&, RawJson);

//WebSocket连接状态变更通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueWebSocketStateSig, bool, bConnected);
