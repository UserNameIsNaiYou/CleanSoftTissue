#include "Base/Support/Network/CleanSoftTissueNetworkSubsystem.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"

//*******************************************************************配置*******************************************************************//
//读取当前网络配置
const FCleanSoftTissueNetworkConfig& UCleanSoftTissueNetworkSubsystem::GetConfig() const
{
	return Config;
}

//设置服务端根地址
void UCleanSoftTissueNetworkSubsystem::SetBaseUrl(const FString& InBaseUrl)
{
	Config.BaseUrl = InBaseUrl;
}

//设置JWT鉴权令牌
void UCleanSoftTissueNetworkSubsystem::SetAuthToken(const FString& InAuthToken)
{
	AuthToken = InAuthToken;
}

//清除JWT鉴权令牌
void UCleanSoftTissueNetworkSubsystem::ClearAuthToken()
{
	AuthToken.Empty();
}

//读取当前JWT鉴权令牌
FString UCleanSoftTissueNetworkSubsystem::GetAuthToken() const
{
	return AuthToken;
}

//查询是否已持有鉴权令牌
bool UCleanSoftTissueNetworkSubsystem::HasAuthToken() const
{
	return !AuthToken.IsEmpty();
}
//*******************************************************************配置*******************************************************************//


//*******************************************************************请求*******************************************************************//
//发起异步POST请求
void UCleanSoftTissueNetworkSubsystem::PostJson(const FString& Path, const FString& JsonBody, FCleanSoftTissueNetworkJsonResponse OnResponse)
{
	SendRequest(TEXT("POST"), Path, JsonBody, OnResponse);
}

//发起异步GET请求
void UCleanSoftTissueNetworkSubsystem::GetJson(const FString& Path, FCleanSoftTissueNetworkJsonResponse OnResponse)
{
	SendRequest(TEXT("GET"), Path, FString(), OnResponse);
}
//*******************************************************************请求*******************************************************************//


//*******************************************************************请求派发*******************************************************************//
//按动词与路径构造并发送HTTP请求
void UCleanSoftTissueNetworkSubsystem::SendRequest(const FString& Verb, const FString& Path, const FString& JsonBody, FCleanSoftTissueNetworkJsonResponse OnResponse)
{
	if (Config.BaseUrl.IsEmpty() || Path.IsEmpty())
	{
		print(Core, Error, TEXT("UCleanSoftTissueNetworkSubsystem::SendRequest invalid base url or path"));
		OnResponse.ExecuteIfBound(ECleanSoftTissueNetworkResult::RequestFailed, 0, FString());
		return;
	}

	const FString RequestUrl = Config.BaseUrl + Path;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
	HttpRequest->SetURL(RequestUrl);
	HttpRequest->SetVerb(Verb);
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json; charset=utf-8"));
	HttpRequest->SetHeader(TEXT("Accept"), TEXT("application/json"));
	if (!AuthToken.IsEmpty())
	{
		HttpRequest->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *AuthToken));
	}
	HttpRequest->SetTimeout(FMath::Max(1.0f, Config.TimeoutSeconds));
	if (!JsonBody.IsEmpty())
	{
		HttpRequest->SetContentAsString(JsonBody);
	}

	HttpRequest->OnProcessRequestComplete().BindLambda(
		[OnResponse](FHttpRequestPtr CompletedRequest, FHttpResponsePtr HttpResponse, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !HttpResponse.IsValid())
			{
				print(Core, Warning, TEXT("UCleanSoftTissueNetworkSubsystem::SendRequest request not delivered"));
				OnResponse.ExecuteIfBound(ECleanSoftTissueNetworkResult::RequestFailed, 0, FString());
				return;
			}

			const int32 StatusCode = HttpResponse->GetResponseCode();
			const FString ResponseBody = HttpResponse->GetContentAsString();
			const ECleanSoftTissueNetworkResult Result = (StatusCode >= 200 && StatusCode < 300)
				? ECleanSoftTissueNetworkResult::Success
				: ECleanSoftTissueNetworkResult::BadStatusCode;
			OnResponse.ExecuteIfBound(Result, StatusCode, ResponseBody);
		});

	if (!HttpRequest->ProcessRequest())
	{
		print(Core, Error, TEXT("UCleanSoftTissueNetworkSubsystem::SendRequest process request failed url=%s"), *RequestUrl);
		OnResponse.ExecuteIfBound(ECleanSoftTissueNetworkResult::RequestFailed, 0, FString());
	}
}
//*******************************************************************请求派发*******************************************************************//
