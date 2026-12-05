#include "Base/Support/Network/CleanSoftTissueNetworkSubsystem.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Dom/JsonObject.h"
#include "HttpModule.h"
#include "IWebSocket.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WebSocketsModule.h"

namespace CleanSoftTissueNetworkSubsystemPrivate
{
	constexpr float HeartbeatIntervalSeconds = 15.0f; //WebSocket保活心跳间隔秒数
	constexpr float MaxReconnectBackoffSeconds = 15.0f; //断线重连最大退避秒数
}

//*******************************************************************生命周期*******************************************************************//
//关闭WebSocket长连接并清理心跳与重连定时器
void UCleanSoftTissueNetworkSubsystem::Deinitialize()
{
	DisconnectWebSocket();
	Super::Deinitialize();
}
//*******************************************************************生命周期*******************************************************************//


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

//清除JWT鉴权令牌并断开WebSocket
void UCleanSoftTissueNetworkSubsystem::ClearAuthToken()
{
	AuthToken.Empty();
	DisconnectWebSocket();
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


//*******************************************************************长连接*******************************************************************//
//按当前JWT与根地址建立WebSocket长连接
void UCleanSoftTissueNetworkSubsystem::ConnectWebSocket()
{
	if (AuthToken.IsEmpty() || Config.BaseUrl.IsEmpty())
	{
		print(Core, Warning, TEXT("UCleanSoftTissueNetworkSubsystem::ConnectWebSocket skipped empty token or base url"));
		return;
	}
	bWantWebSocketConnected = true;
	ReconnectAttemptCount = 0;
	OpenWebSocketNow();
}

//主动断开WebSocket长连接并停止重连
void UCleanSoftTissueNetworkSubsystem::DisconnectWebSocket()
{
	bWantWebSocketConnected = false;
	ReconnectAttemptCount = 0;
	StopAllTickers();
	CloseActiveSocket();
	if (bWebSocketConnected)
	{
		bWebSocketConnected = false;
		OnWebSocketStateChanged.Broadcast(false);
	}
}

//查询WebSocket当前是否已连通
bool UCleanSoftTissueNetworkSubsystem::IsWebSocketConnected() const
{
	return bWebSocketConnected && ActiveSocket.IsValid() && ActiveSocket->IsConnected();
}

//发送原始WebSocket文本帧
void UCleanSoftTissueNetworkSubsystem::SendWebSocketText(const FString& Message)
{
	if (ActiveSocket.IsValid() && ActiveSocket->IsConnected())
	{
		ActiveSocket->Send(Message);
	}
}
//*******************************************************************长连接*******************************************************************//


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


//*******************************************************************长连接维护*******************************************************************//
//创建并连接底层IWebSocket实例
void UCleanSoftTissueNetworkSubsystem::OpenWebSocketNow()
{
	StopAllTickers();
	CloseActiveSocket();

	const FString WsUrl = BuildWebSocketUrl();
	if (WsUrl.IsEmpty())
	{
		return;
	}

	FWebSocketsModule& WsModule = FModuleManager::LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets"));
	ActiveSocket = WsModule.CreateWebSocket(WsUrl, TEXT(""));
	if (!ActiveSocket.IsValid())
	{
		print(Core, Error, TEXT("UCleanSoftTissueNetworkSubsystem::OpenWebSocketNow create socket failed"));
		ScheduleReconnect();
		return;
	}

	TWeakObjectPtr<UCleanSoftTissueNetworkSubsystem> WeakSelf(this);

	ActiveSocket->OnConnected().AddLambda([WeakSelf]()
	{
		if (UCleanSoftTissueNetworkSubsystem* Self = WeakSelf.Get())
		{
			Self->bWebSocketConnected = true;
			Self->ReconnectAttemptCount = 0;
			Self->StartHeartbeatTicker();
			print(Core, Display, TEXT("UCleanSoftTissueNetworkSubsystem::OnConnected websocket online"));
			Self->OnWebSocketStateChanged.Broadcast(true);
		}
	});

	ActiveSocket->OnConnectionError().AddLambda([WeakSelf](const FString& Error)
	{
		if (UCleanSoftTissueNetworkSubsystem* Self = WeakSelf.Get())
		{
			const bool bWasConnected = Self->bWebSocketConnected;
			Self->bWebSocketConnected = false;
			Self->StopAllTickers();
			print(Core, Warning, TEXT("UCleanSoftTissueNetworkSubsystem::OnConnectionError err=%s"), *Error);
			if (bWasConnected)
			{
				Self->OnWebSocketStateChanged.Broadcast(false);
			}
			if (Self->bWantWebSocketConnected)
			{
				Self->ScheduleReconnect();
			}
		}
	});

	ActiveSocket->OnClosed().AddLambda([WeakSelf](int32 StatusCode, const FString& Reason, bool bWasClean)
	{
		if (UCleanSoftTissueNetworkSubsystem* Self = WeakSelf.Get())
		{
			const bool bWasConnected = Self->bWebSocketConnected;
			Self->bWebSocketConnected = false;
			Self->StopAllTickers();
			print(Core, Warning, TEXT("UCleanSoftTissueNetworkSubsystem::OnClosed code=%d clean=%d reason=%s"), StatusCode, bWasClean ? 1 : 0, *Reason);
			if (bWasConnected)
			{
				Self->OnWebSocketStateChanged.Broadcast(false);
			}
			if (Self->bWantWebSocketConnected)
			{
				Self->ScheduleReconnect();
			}
		}
	});

	ActiveSocket->OnMessage().AddLambda([WeakSelf](const FString& Message)
	{
		UCleanSoftTissueNetworkSubsystem* Self = WeakSelf.Get();
		if (!Self)
		{
			return;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Message);
		FString EventType;
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			Root->TryGetStringField(TEXT("type"), EventType);
		}
		if (EventType == TEXT("pong"))
		{
			return;
		}
		print_dev(Core, Display, TEXT("UCleanSoftTissueNetworkSubsystem::OnMessage type=%s"), *EventType);
		Self->OnWebSocketEvent.Broadcast(EventType, Message);
	});

	ActiveSocket->Connect();
}

//解绑回调并关闭当前底层Socket
void UCleanSoftTissueNetworkSubsystem::CloseActiveSocket()
{
	if (!ActiveSocket.IsValid())
	{
		return;
	}
	ActiveSocket->OnConnected().Clear();
	ActiveSocket->OnConnectionError().Clear();
	ActiveSocket->OnClosed().Clear();
	ActiveSocket->OnMessage().Clear();
	if (ActiveSocket->IsConnected())
	{
		ActiveSocket->Close();
	}
	ActiveSocket.Reset();
}

//按指数退避计划下一次重连
void UCleanSoftTissueNetworkSubsystem::ScheduleReconnect()
{
	if (!bWantWebSocketConnected || AuthToken.IsEmpty())
	{
		return;
	}
	if (ReconnectTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(ReconnectTickerHandle);
		ReconnectTickerHandle.Reset();
	}
	const float DelaySeconds = FMath::Min(
		CleanSoftTissueNetworkSubsystemPrivate::MaxReconnectBackoffSeconds,
		FMath::Pow(2.0f, static_cast<float>(FMath::Min(ReconnectAttemptCount, 4))));
	++ReconnectAttemptCount;
	print_dev(Core, Display, TEXT("UCleanSoftTissueNetworkSubsystem::ScheduleReconnect delay=%.1fs attempt=%d"), DelaySeconds, ReconnectAttemptCount);
	ReconnectTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UCleanSoftTissueNetworkSubsystem::HandleReconnectTick),
		DelaySeconds);
}

//启动15秒心跳定时器
void UCleanSoftTissueNetworkSubsystem::StartHeartbeatTicker()
{
	if (HeartbeatTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(HeartbeatTickerHandle);
		HeartbeatTickerHandle.Reset();
	}
	HeartbeatTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UCleanSoftTissueNetworkSubsystem::HandleHeartbeatTick),
		CleanSoftTissueNetworkSubsystemPrivate::HeartbeatIntervalSeconds);
}

//停止心跳与重连定时器
void UCleanSoftTissueNetworkSubsystem::StopAllTickers()
{
	if (HeartbeatTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(HeartbeatTickerHandle);
		HeartbeatTickerHandle.Reset();
	}
	if (ReconnectTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(ReconnectTickerHandle);
		ReconnectTickerHandle.Reset();
	}
}

//周期发送ping帧保活
bool UCleanSoftTissueNetworkSubsystem::HandleHeartbeatTick(float DeltaTime)
{
	if (!IsWebSocketConnected())
	{
		return false;
	}
	SendWebSocketText(TEXT("ping"));
	return true;
}

//到达退避时刻后执行重连
bool UCleanSoftTissueNetworkSubsystem::HandleReconnectTick(float DeltaTime)
{
	ReconnectTickerHandle.Reset();
	if (bWantWebSocketConnected && !AuthToken.IsEmpty())
	{
		OpenWebSocketNow();
	}
	return false;
}

//把HTTP根地址转换为带token的WS地址
FString UCleanSoftTissueNetworkSubsystem::BuildWebSocketUrl() const
{
	FString Base = Config.BaseUrl;
	Base.TrimStartAndEndInline();
	if (Base.StartsWith(TEXT("https://")))
	{
		Base = TEXT("wss://") + Base.Mid(8);
	}
	else if (Base.StartsWith(TEXT("http://")))
	{
		Base = TEXT("ws://") + Base.Mid(7);
	}
	if (Base.EndsWith(TEXT("/")))
	{
		Base.LeftChopInline(1);
	}
	return FString::Printf(TEXT("%s/ws?token=%s"), *Base, *AuthToken);
}
//*******************************************************************长连接维护*******************************************************************//
