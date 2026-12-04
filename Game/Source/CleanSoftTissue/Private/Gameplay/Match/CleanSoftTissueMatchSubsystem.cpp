#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Network/CleanSoftTissueNetworkSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	const TCHAR* GuestDeviceIdFileName = TEXT("guest_device_id.txt"); //持久化游客设备号文件名

	FString SerializeJson(const TSharedRef<FJsonObject>& JsonObject)
	{
		FString Output;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
		FJsonSerializer::Serialize(JsonObject, Writer);
		return Output;
	}

	ECleanSoftTissueMatchPhase ParseMatchPhase(const FString& StateText)
	{
		if (StateText == TEXT("build")) return ECleanSoftTissueMatchPhase::Build;
		if (StateText == TEXT("waiting")) return ECleanSoftTissueMatchPhase::WaitingOpponent;
		if (StateText == TEXT("watch")) return ECleanSoftTissueMatchPhase::Watch;
		if (StateText == TEXT("finished")) return ECleanSoftTissueMatchPhase::Finished;
		if (StateText == TEXT("abandoned")) return ECleanSoftTissueMatchPhase::Abandoned;
		return ECleanSoftTissueMatchPhase::None;
	}

	FCleanSoftTissueOwnedItem ParseOwnedItem(const TSharedPtr<FJsonObject>& ItemJson)
	{
		FCleanSoftTissueOwnedItem Item;
		if (!ItemJson.IsValid())
		{
			return Item;
		}
		ItemJson->TryGetStringField(TEXT("item_kind"), Item.ItemKind);
		ItemJson->TryGetStringField(TEXT("item_tag"), Item.ItemTag);
		ItemJson->TryGetStringField(TEXT("display_name"), Item.DisplayName);
		ItemJson->TryGetStringField(TEXT("description"), Item.Description);
		ItemJson->TryGetStringField(TEXT("icon_path"), Item.IconPath);
		ItemJson->TryGetNumberField(TEXT("shop_tier"), Item.ShopTier);
		ItemJson->TryGetNumberField(TEXT("star"), Item.Star);
		ItemJson->TryGetNumberField(TEXT("sell_price"), Item.SellPrice);
		ItemJson->TryGetNumberField(TEXT("bonus_attack"), Item.BonusAttack);
		ItemJson->TryGetNumberField(TEXT("bonus_defense"), Item.BonusDefense);
		ItemJson->TryGetNumberField(TEXT("bonus_max_hp"), Item.BonusMaxHP);
		return Item;
	}

	FCleanSoftTissueShopSlot ParseShopSlot(const TSharedPtr<FJsonObject>& SlotJson)
	{
		FCleanSoftTissueShopSlot Slot;
		if (!SlotJson.IsValid())
		{
			return Slot;
		}
		SlotJson->TryGetNumberField(TEXT("slot_index"), Slot.SlotIndex);
		SlotJson->TryGetStringField(TEXT("item_kind"), Slot.ItemKind);
		SlotJson->TryGetStringField(TEXT("item_tag"), Slot.ItemTag);
		SlotJson->TryGetStringField(TEXT("display_name"), Slot.DisplayName);
		SlotJson->TryGetStringField(TEXT("description"), Slot.Description);
		SlotJson->TryGetStringField(TEXT("icon_path"), Slot.IconPath);
		SlotJson->TryGetNumberField(TEXT("shop_tier"), Slot.ShopTier);
		SlotJson->TryGetNumberField(TEXT("price"), Slot.Price);
		SlotJson->TryGetBoolField(TEXT("frozen"), Slot.bFrozen);
		SlotJson->TryGetBoolField(TEXT("sold"), Slot.bSold);
		SlotJson->TryGetBoolField(TEXT("can_upgrade"), Slot.bCanUpgrade);
		SlotJson->TryGetNumberField(TEXT("current_star"), Slot.CurrentStar);
		SlotJson->TryGetStringField(TEXT("stat_tag"), Slot.StatTag);
		SlotJson->TryGetNumberField(TEXT("add_flat_value"), Slot.AddFlatValue);
		return Slot;
	}

	FCleanSoftTissueNextOpponentInfo ParseNextOpponent(const TSharedPtr<FJsonObject>& OppJson)
	{
		FCleanSoftTissueNextOpponentInfo Info;
		if (!OppJson.IsValid())
		{
			return Info;
		}
		Info.bValid = true;
		OppJson->TryGetStringField(TEXT("display_name"), Info.DisplayName);
		OppJson->TryGetStringField(TEXT("character_tag"), Info.CharacterTag);
		OppJson->TryGetStringField(TEXT("icon_path"), Info.IconPath);
		OppJson->TryGetBoolField(TEXT("is_boss"), Info.bIsBoss);
		OppJson->TryGetNumberField(TEXT("attack"), Info.Attack);
		OppJson->TryGetNumberField(TEXT("defense"), Info.Defense);
		OppJson->TryGetNumberField(TEXT("max_hp"), Info.MaxHP);
		OppJson->TryGetNumberField(TEXT("speed"), Info.Speed);
		OppJson->TryGetStringField(TEXT("pet_name"), Info.PetName);
		OppJson->TryGetStringField(TEXT("active_trick_name"), Info.ActiveTrickName);
		OppJson->TryGetNumberField(TEXT("occultism_count"), Info.OccultismCount);
		return Info;
	}
}

//*******************************************************************子系统获取*******************************************************************//
//按世界上下文获取对局子系统
UCleanSoftTissueMatchSubsystem* UCleanSoftTissueMatchSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine)
	{
		return nullptr;
	}
	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UCleanSoftTissueMatchSubsystem>() : nullptr;
}
//*******************************************************************子系统获取*******************************************************************//


//*******************************************************************生命周期*******************************************************************//
//初始化并读取或生成游客设备编号
void UCleanSoftTissueMatchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UCleanSoftTissueNetworkSubsystem>();
	GuestDeviceId = LoadOrCreateGuestDeviceId();
	print(Core, Display, TEXT("UCleanSoftTissueMatchSubsystem::Initialize deviceId=%s"), *GuestDeviceId);
}

//清理运行时状态
void UCleanSoftTissueMatchSubsystem::Deinitialize()
{
	bRequestInFlight = false;
	PendingActionName.Empty();
	PendingBattleId.Empty();
	Super::Deinitialize();
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************鉴权与资料*******************************************************************//
//使用本机游客设备号登录服务端
void UCleanSoftTissueMatchSubsystem::LoginGuest(const FString& OptionalDisplayName)
{
	if (!BeginRequest(TEXT("LoginGuest")))
	{
		return;
	}

	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		OnAuthUpdated.Broadcast(false, TEXT("Network subsystem unavailable"));
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("device_id"), GuestDeviceId);
	if (!OptionalDisplayName.IsEmpty())
	{
		Body->SetStringField(TEXT("display_name"), OptionalDisplayName);
	}

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleAuthResponse")));
	Network->PostJson(TEXT("/api/auth/guest"), SerializeJson(Body), Callback);
}

//修改玩家昵称
void UCleanSoftTissueMatchSubsystem::UpdateDisplayName(const FString& NewDisplayName)
{
	if (!UserProfile.bLoggedIn)
	{
		OnMatchRequestFailed.Broadcast(TEXT("UpdateDisplayName"), TEXT("Not logged in"));
		return;
	}
	if (!BeginRequest(TEXT("UpdateDisplayName")))
	{
		return;
	}

	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("display_name"), NewDisplayName);

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleAuthResponse")));
	Network->PostJson(TEXT("/api/user/profile"), SerializeJson(Body), Callback);
}

//读取当前玩家档案
const FCleanSoftTissueUserProfile& UCleanSoftTissueMatchSubsystem::GetUserProfile() const
{
	return UserProfile;
}

//查询是否已登录
bool UCleanSoftTissueMatchSubsystem::IsLoggedIn() const
{
	return UserProfile.bLoggedIn;
}

//查询是否存在进行中的请求
bool UCleanSoftTissueMatchSubsystem::IsRequestInFlight() const
{
	return bRequestInFlight;
}
//*******************************************************************鉴权与资料*******************************************************************//


//*******************************************************************对局与商店请求*******************************************************************//
//开启新对局
void UCleanSoftTissueMatchSubsystem::StartMatch(const FString& Mode)
{
	if (!UserProfile.bLoggedIn)
	{
		OnMatchRequestFailed.Broadcast(TEXT("StartMatch"), TEXT("Please login first"));
		return;
	}
	if (!BeginRequest(TEXT("StartMatch")))
	{
		return;
	}

	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("mode"), Mode.IsEmpty() ? TEXT("solo") : Mode);

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->PostJson(TEXT("/api/match/start"), SerializeJson(Body), Callback);
}

//拉取并恢复指定对局
void UCleanSoftTissueMatchSubsystem::ResumeMatch(const FString& MatchId)
{
	if (!UserProfile.bLoggedIn || MatchId.IsEmpty())
	{
		OnMatchRequestFailed.Broadcast(TEXT("ResumeMatch"), TEXT("Invalid match id or not logged in"));
		return;
	}
	if (!BeginRequest(TEXT("ResumeMatch")))
	{
		return;
	}

	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->GetJson(FString::Printf(TEXT("/api/match/%s"), *MatchId), Callback);
}

//刷新当前对局权威状态
void UCleanSoftTissueMatchSubsystem::RefreshCurrentMatch()
{
	if (!CurrentMatch.MatchId.IsEmpty())
	{
		ResumeMatch(CurrentMatch.MatchId);
	}
}

//刷新商店
void UCleanSoftTissueMatchSubsystem::RollShop()
{
	if (!CurrentMatch.bHasActiveMatch || !BeginRequest(TEXT("RollShop")))
	{
		return;
	}
	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("match_id"), CurrentMatch.MatchId);
	Body->SetNumberField(TEXT("version"), CurrentMatch.Version);
	Body->SetStringField(TEXT("request_id"), NextRequestId());

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->PostJson(TEXT("/api/build/roll"), SerializeJson(Body), Callback);
}

//切换指定货架槽位冻结状态
void UCleanSoftTissueMatchSubsystem::ToggleFreezeSlot(int32 SlotIndex)
{
	if (!CurrentMatch.bHasActiveMatch || !BeginRequest(TEXT("ToggleFreezeSlot")))
	{
		return;
	}
	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("match_id"), CurrentMatch.MatchId);
	Body->SetNumberField(TEXT("version"), CurrentMatch.Version);
	Body->SetNumberField(TEXT("slot_index"), SlotIndex);
	Body->SetStringField(TEXT("request_id"), NextRequestId());

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->PostJson(TEXT("/api/build/freeze"), SerializeJson(Body), Callback);
}

//购买指定商店槽位
void UCleanSoftTissueMatchSubsystem::BuyShopSlot(int32 SlotIndex)
{
	if (!CurrentMatch.bHasActiveMatch || !BeginRequest(TEXT("BuyShopSlot")))
	{
		return;
	}
	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("match_id"), CurrentMatch.MatchId);
	Body->SetNumberField(TEXT("version"), CurrentMatch.Version);
	Body->SetNumberField(TEXT("slot_index"), SlotIndex);
	Body->SetStringField(TEXT("request_id"), NextRequestId());

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->PostJson(TEXT("/api/build/buy"), SerializeJson(Body), Callback);
}

//卖出已持有灵宠，招式或秘术
void UCleanSoftTissueMatchSubsystem::SellOwnedItem(const FString& ItemKind, const FString& ItemTag)
{
	if (!CurrentMatch.bHasActiveMatch || !BeginRequest(TEXT("SellOwnedItem")))
	{
		return;
	}
	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("match_id"), CurrentMatch.MatchId);
	Body->SetNumberField(TEXT("version"), CurrentMatch.Version);
	Body->SetStringField(TEXT("item_kind"), ItemKind);
	Body->SetStringField(TEXT("item_tag"), ItemTag);
	Body->SetStringField(TEXT("request_id"), NextRequestId());

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->PostJson(TEXT("/api/build/sell"), SerializeJson(Body), Callback);
}

//锁定阵容并触发本回合战斗
void UCleanSoftTissueMatchSubsystem::EndTurn()
{
	if (!CurrentMatch.bHasActiveMatch || !BeginRequest(TEXT("EndTurn")))
	{
		return;
	}
	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("match_id"), CurrentMatch.MatchId);
	Body->SetNumberField(TEXT("version"), CurrentMatch.Version);
	Body->SetStringField(TEXT("request_id"), NextRequestId());

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->PostJson(TEXT("/api/build/end_turn"), SerializeJson(Body), Callback);
}

//按战报编号下载权威战报
void UCleanSoftTissueMatchSubsystem::FetchBattleReplay(const FString& BattleId)
{
	if (BattleId.IsEmpty() || !BeginRequest(TEXT("FetchBattleReplay")))
	{
		return;
	}
	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	PendingBattleId = BattleId;
	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleBattleReplayResponse")));
	Network->GetJson(FString::Printf(TEXT("/api/battle/%s"), *BattleId), Callback);
}

//完成战报演出并推进下一回合或终局
void UCleanSoftTissueMatchSubsystem::CompleteWatch()
{
	if (!CurrentMatch.bHasActiveMatch || !BeginRequest(TEXT("CompleteWatch")))
	{
		return;
	}
	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("match_id"), CurrentMatch.MatchId);
	Body->SetNumberField(TEXT("turn"), CurrentMatch.CurrentTurn);

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->PostJson(TEXT("/api/match/watch_done"), SerializeJson(Body), Callback);
}

//中途放弃当前对局
void UCleanSoftTissueMatchSubsystem::AbandonMatch()
{
	if (!CurrentMatch.bHasActiveMatch || !BeginRequest(TEXT("AbandonMatch")))
	{
		return;
	}
	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("match_id"), CurrentMatch.MatchId);

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->PostJson(TEXT("/api/match/abandon"), SerializeJson(Body), Callback);
}

//清空本地缓存对局态
void UCleanSoftTissueMatchSubsystem::ClearLocalMatchState()
{
	CurrentMatch = FCleanSoftTissueMatchModel();
	CurrentBuild = FCleanSoftTissueBuildModel();
	LastReplayPacket = FBattleReplayPacket();
}
//*******************************************************************对局与商店请求*******************************************************************//


//*******************************************************************状态查询*******************************************************************//
//读取当前对局模型
const FCleanSoftTissueMatchModel& UCleanSoftTissueMatchSubsystem::GetCurrentMatch() const
{
	return CurrentMatch;
}

//读取当前商店构筑模型
const FCleanSoftTissueBuildModel& UCleanSoftTissueMatchSubsystem::GetCurrentBuild() const
{
	return CurrentBuild;
}

//查询是否存在有效对局会话
bool UCleanSoftTissueMatchSubsystem::HasActiveMatch() const
{
	return CurrentMatch.bHasActiveMatch;
}

//读取最近一次下载的战报剧本
const FBattleReplayPacket& UCleanSoftTissueMatchSubsystem::GetLastReplayPacket() const
{
	return LastReplayPacket;
}
//*******************************************************************状态查询*******************************************************************//


//*******************************************************************响应回调*******************************************************************//
//处理游客登录与改名响应
void UCleanSoftTissueMatchSubsystem::HandleAuthResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody)
{
	const FString ActionName = PendingActionName;
	EndRequest();

	if (Result != ECleanSoftTissueNetworkResult::Success)
	{
		const FString ErrorMsg = ExtractErrorMessage(ResponseBody, StatusCode, Result);
		print(Core, Warning, TEXT("UCleanSoftTissueMatchSubsystem::HandleAuthResponse action=%s failed err=%s"), *ActionName, *ErrorMsg);
		OnAuthUpdated.Broadcast(false, ErrorMsg);
		return;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseBody);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OnAuthUpdated.Broadcast(false, TEXT("Invalid auth json response"));
		return;
	}

	FString Token;
	Root->TryGetStringField(TEXT("user_id"), UserProfile.UserId);
	Root->TryGetStringField(TEXT("display_name"), UserProfile.DisplayName);
	Root->TryGetStringField(TEXT("token"), Token);
	Root->TryGetStringField(TEXT("active_match_id"), UserProfile.ActiveMatchId);
	UserProfile.bLoggedIn = !UserProfile.UserId.IsEmpty() && !Token.IsEmpty();

	if (UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr)
	{
		Network->SetAuthToken(Token);
	}

	print(Core, Display, TEXT("UCleanSoftTissueMatchSubsystem::HandleAuthResponse ok user=%s activeMatch=%s"),
		*UserProfile.UserId, *UserProfile.ActiveMatchId);
	OnAuthUpdated.Broadcast(UserProfile.bLoggedIn, UserProfile.bLoggedIn ? FString() : TEXT("Empty token"));
}

//处理对局与商店状态响应
void UCleanSoftTissueMatchSubsystem::HandleMatchPayloadResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody)
{
	const FString ActionName = PendingActionName;
	EndRequest();

	if (Result != ECleanSoftTissueNetworkResult::Success)
	{
		//若服务端在409冲突里带回了active_match_id或最新match，顺带同步本地状态
		TSharedPtr<FJsonObject> ErrRoot;
		const TSharedRef<TJsonReader<>> ErrReader = TJsonReaderFactory<>::Create(ResponseBody);
		if (FJsonSerializer::Deserialize(ErrReader, ErrRoot) && ErrRoot.IsValid())
		{
			FString ExistingActiveId;
			if (ErrRoot->TryGetStringField(TEXT("active_match_id"), ExistingActiveId) && !ExistingActiveId.IsEmpty())
			{
				UserProfile.ActiveMatchId = ExistingActiveId;
			}
			FString ParseErr;
			if (ErrRoot->HasField(TEXT("match")) && ParseMatchPayload(ResponseBody, ParseErr))
			{
				OnMatchStateUpdated.Broadcast(CurrentMatch, CurrentBuild);
			}
		}

		const FString ErrorMsg = ExtractErrorMessage(ResponseBody, StatusCode, Result);
		print(Core, Warning, TEXT("UCleanSoftTissueMatchSubsystem::HandleMatchPayloadResponse action=%s failed status=%d err=%s"),
			*ActionName, StatusCode, *ErrorMsg);
		OnMatchRequestFailed.Broadcast(ActionName, ErrorMsg);
		return;
	}

	FString ParseError;
	if (!ParseMatchPayload(ResponseBody, ParseError))
	{
		print(Core, Error, TEXT("UCleanSoftTissueMatchSubsystem::HandleMatchPayloadResponse action=%s parse failed err=%s"),
			*ActionName, *ParseError);
		OnMatchRequestFailed.Broadcast(ActionName, ParseError);
		return;
	}

	//维护玩家档案中的未完成对局索引
	if (CurrentMatch.Phase == ECleanSoftTissueMatchPhase::Finished || CurrentMatch.Phase == ECleanSoftTissueMatchPhase::Abandoned)
	{
		if (UserProfile.ActiveMatchId == CurrentMatch.MatchId)
		{
			UserProfile.ActiveMatchId.Empty();
		}
	}
	else if (!CurrentMatch.MatchId.IsEmpty())
	{
		UserProfile.ActiveMatchId = CurrentMatch.MatchId;
	}

	print_dev(Core, Display, TEXT("UCleanSoftTissueMatchSubsystem::HandleMatchPayloadResponse action=%s match=%s phase=%d turn=%d ver=%d"),
		*ActionName, *CurrentMatch.MatchId, static_cast<int32>(CurrentMatch.Phase), CurrentMatch.CurrentTurn, CurrentMatch.Version);
	OnMatchStateUpdated.Broadcast(CurrentMatch, CurrentBuild);
}

//处理战报剧本响应
void UCleanSoftTissueMatchSubsystem::HandleBattleReplayResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody)
{
	const FString ActionName = PendingActionName;
	const FString RequestedBattleId = PendingBattleId;
	PendingBattleId.Empty();
	EndRequest();

	if (Result != ECleanSoftTissueNetworkResult::Success)
	{
		const FString ErrorMsg = ExtractErrorMessage(ResponseBody, StatusCode, Result);
		print(Core, Warning, TEXT("UCleanSoftTissueMatchSubsystem::HandleBattleReplayResponse battle=%s failed err=%s"),
			*RequestedBattleId, *ErrorMsg);
		OnMatchRequestFailed.Broadcast(ActionName, ErrorMsg);
		return;
	}

	FBattleReplayPacket Packet;
	FString ParseError;
	if (!CleanSoftTissueBattleReplayParser::ParsePacket(ResponseBody, Packet, ParseError))
	{
		print(Core, Error, TEXT("UCleanSoftTissueMatchSubsystem::HandleBattleReplayResponse parse failed err=%s"), *ParseError);
		OnMatchRequestFailed.Broadcast(ActionName, ParseError);
		return;
	}

	LastReplayPacket = Packet;
	OnBattleReplayReady.Broadcast(Packet.BattleID.IsEmpty() ? RequestedBattleId : Packet.BattleID, LastReplayPacket);
}
//*******************************************************************响应回调*******************************************************************//


//*******************************************************************工具函数*******************************************************************//
//读取或生成持久化游客设备编号，支持-GuestDeviceId命令行覆写
FString UCleanSoftTissueMatchSubsystem::LoadOrCreateGuestDeviceId() const
{
	FString OverrideId;
	if (FParse::Value(FCommandLine::Get(), TEXT("GuestDeviceId="), OverrideId))
	{
		OverrideId.TrimStartAndEndInline();
		if (!OverrideId.IsEmpty())
		{
			return OverrideId;
		}
	}

	const FString FilePath = FPaths::ProjectSavedDir() / GuestDeviceIdFileName;
	FString ExistingId;
	if (FFileHelper::LoadFileToString(ExistingId, *FilePath))
	{
		ExistingId.TrimStartAndEndInline();
		if (!ExistingId.IsEmpty())
		{
			return ExistingId;
		}
	}

	const FString Generated = TEXT("guest_") + FGuid::NewGuid().ToString(EGuidFormats::DigitsLower);
	FFileHelper::SaveStringToFile(Generated, *FilePath);
	return Generated;
}

//生成单次写操作幂等编号
FString UCleanSoftTissueMatchSubsystem::NextRequestId() const
{
	return FGuid::NewGuid().ToString(EGuidFormats::DigitsLower);
}

//加锁发起单次请求
bool UCleanSoftTissueMatchSubsystem::BeginRequest(const FString& ActionName)
{
	if (bRequestInFlight)
	{
		print_dev(Core, Warning, TEXT("UCleanSoftTissueMatchSubsystem::BeginRequest skipped busy current=%s incoming=%s"),
			*PendingActionName, *ActionName);
		return false;
	}
	bRequestInFlight = true;
	PendingActionName = ActionName;
	return true;
}

//释放进行中标记
void UCleanSoftTissueMatchSubsystem::EndRequest()
{
	bRequestInFlight = false;
	PendingActionName.Empty();
}

//解析对局与构筑联合JSON
bool UCleanSoftTissueMatchSubsystem::ParseMatchPayload(const FString& JsonBody, FString& OutError)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonBody);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OutError = TEXT("Invalid match payload json");
		return false;
	}

	const TSharedPtr<FJsonObject>* MatchJsonPtr = nullptr;
	if (!Root->TryGetObjectField(TEXT("match"), MatchJsonPtr) || !MatchJsonPtr || !MatchJsonPtr->IsValid())
	{
		OutError = TEXT("Missing match object");
		return false;
	}

	FCleanSoftTissueMatchModel ParsedMatch;
	const TSharedPtr<FJsonObject>& MatchJson = *MatchJsonPtr;
	MatchJson->TryGetStringField(TEXT("match_id"), ParsedMatch.MatchId);
	MatchJson->TryGetStringField(TEXT("mode"), ParsedMatch.Mode);
	FString StateStr;
	MatchJson->TryGetStringField(TEXT("state"), StateStr);
	ParsedMatch.Phase = ParseMatchPhase(StateStr);
	MatchJson->TryGetNumberField(TEXT("current_turn"), ParsedMatch.CurrentTurn);
	MatchJson->TryGetNumberField(TEXT("max_lives"), ParsedMatch.MaxLives);
	MatchJson->TryGetNumberField(TEXT("target_victories"), ParsedMatch.TargetVictories);
	MatchJson->TryGetNumberField(TEXT("lives"), ParsedMatch.Lives);
	MatchJson->TryGetNumberField(TEXT("victories"), ParsedMatch.Victories);
	MatchJson->TryGetNumberField(TEXT("losses"), ParsedMatch.Losses);
	MatchJson->TryGetNumberField(TEXT("version"), ParsedMatch.Version);
	MatchJson->TryGetStringField(TEXT("last_battle_id"), ParsedMatch.LastBattleId);
	MatchJson->TryGetStringField(TEXT("outcome"), ParsedMatch.Outcome);
	ParsedMatch.bHasActiveMatch = !ParsedMatch.MatchId.IsEmpty();

	FCleanSoftTissueBuildModel ParsedBuild;
	const TSharedPtr<FJsonObject>* BuildJsonPtr = nullptr;
	if (Root->TryGetObjectField(TEXT("build"), BuildJsonPtr) && BuildJsonPtr && BuildJsonPtr->IsValid())
	{
		const TSharedPtr<FJsonObject>& BuildJson = *BuildJsonPtr;
		BuildJson->TryGetNumberField(TEXT("turn"), ParsedBuild.Turn);
		BuildJson->TryGetNumberField(TEXT("shop_tier"), ParsedBuild.ShopTier);
		BuildJson->TryGetNumberField(TEXT("gold"), ParsedBuild.Gold);
		BuildJson->TryGetNumberField(TEXT("free_rolls"), ParsedBuild.FreeRolls);
		BuildJson->TryGetNumberField(TEXT("roll_cost"), ParsedBuild.RollCost);
		BuildJson->TryGetNumberField(TEXT("max_occultism_slots"), ParsedBuild.MaxOccultismSlots);
		BuildJson->TryGetNumberField(TEXT("pills_consumed"), ParsedBuild.PillsConsumed);
		BuildJson->TryGetStringField(TEXT("hero_name"), ParsedBuild.HeroName);
		BuildJson->TryGetNumberField(TEXT("hero_attack"), ParsedBuild.HeroAttack);
		BuildJson->TryGetNumberField(TEXT("hero_defense"), ParsedBuild.HeroDefense);
		BuildJson->TryGetNumberField(TEXT("hero_max_hp"), ParsedBuild.HeroMaxHP);
		BuildJson->TryGetNumberField(TEXT("hero_speed"), ParsedBuild.HeroSpeed);
		BuildJson->TryGetNumberField(TEXT("bonus_attack"), ParsedBuild.BonusAttack);
		BuildJson->TryGetNumberField(TEXT("bonus_defense"), ParsedBuild.BonusDefense);
		BuildJson->TryGetNumberField(TEXT("bonus_max_hp"), ParsedBuild.BonusMaxHP);
		BuildJson->TryGetNumberField(TEXT("bonus_speed"), ParsedBuild.BonusSpeed);

		const TSharedPtr<FJsonObject>* PetJsonPtr = nullptr;
		if (BuildJson->TryGetObjectField(TEXT("pet"), PetJsonPtr) && PetJsonPtr && PetJsonPtr->IsValid())
		{
			ParsedBuild.bHasPet = true;
			ParsedBuild.Pet = ParseOwnedItem(*PetJsonPtr);
		}
		const TSharedPtr<FJsonObject>* TrickJsonPtr = nullptr;
		if (BuildJson->TryGetObjectField(TEXT("active_trick"), TrickJsonPtr) && TrickJsonPtr && TrickJsonPtr->IsValid())
		{
			ParsedBuild.bHasActiveTrick = true;
			ParsedBuild.ActiveTrick = ParseOwnedItem(*TrickJsonPtr);
		}
		const TArray<TSharedPtr<FJsonValue>>* OccArray = nullptr;
		if (BuildJson->TryGetArrayField(TEXT("occultisms"), OccArray) && OccArray)
		{
			for (const TSharedPtr<FJsonValue>& Val : *OccArray)
			{
				if (Val.IsValid() && Val->Type == EJson::Object)
				{
					ParsedBuild.Occultisms.Add(ParseOwnedItem(Val->AsObject()));
				}
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* SlotsArray = nullptr;
		if (BuildJson->TryGetArrayField(TEXT("shop_slots"), SlotsArray) && SlotsArray)
		{
			for (const TSharedPtr<FJsonValue>& Val : *SlotsArray)
			{
				if (Val.IsValid() && Val->Type == EJson::Object)
				{
					ParsedBuild.ShopSlots.Add(ParseShopSlot(Val->AsObject()));
				}
			}
		}
		const TSharedPtr<FJsonObject>* OppJsonPtr = nullptr;
		if (BuildJson->TryGetObjectField(TEXT("next_opponent"), OppJsonPtr) && OppJsonPtr && OppJsonPtr->IsValid())
		{
			ParsedBuild.NextOpponent = ParseNextOpponent(*OppJsonPtr);
		}
	}

	CurrentMatch = MoveTemp(ParsedMatch);
	CurrentBuild = MoveTemp(ParsedBuild);
	return true;
}

//提取服务端错误摘要
FString UCleanSoftTissueMatchSubsystem::ExtractErrorMessage(const FString& ResponseBody, int32 StatusCode, ECleanSoftTissueNetworkResult Result)
{
	if (Result == ECleanSoftTissueNetworkResult::RequestFailed)
	{
		return TEXT("无法连接服务端，请确认已启动 Server/scripts/run_local.bat");
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseBody);
	if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
	{
		FString ServerError;
		if (Root->TryGetStringField(TEXT("error"), ServerError) && !ServerError.IsEmpty())
		{
			return ServerError;
		}
	}
	return FString::Printf(TEXT("HTTP %d"), StatusCode);
}
//*******************************************************************工具函数*******************************************************************//
