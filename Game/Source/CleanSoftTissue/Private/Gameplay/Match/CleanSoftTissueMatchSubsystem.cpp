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

namespace CleanSoftTissueMatchSubsystemPrivate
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

	FCleanSoftTissueStatModifier ParseStatModifier(const TSharedPtr<FJsonObject>& ModJson)
	{
		FCleanSoftTissueStatModifier Mod;
		if (!ModJson.IsValid())
		{
			return Mod;
		}
		ModJson->TryGetStringField(TEXT("stat_tag"), Mod.StatTag);
		ModJson->TryGetNumberField(TEXT("value"), Mod.Value);
		return Mod;
	}

	FCleanSoftTissueStatPanel ParseStatPanel(const TSharedPtr<FJsonObject>& PanelJson)
	{
		FCleanSoftTissueStatPanel Panel;
		if (!PanelJson.IsValid())
		{
			return Panel;
		}
		PanelJson->TryGetNumberField(TEXT("attack"), Panel.Attack);
		PanelJson->TryGetNumberField(TEXT("defense"), Panel.Defense);
		PanelJson->TryGetNumberField(TEXT("max_hp"), Panel.MaxHP);
		PanelJson->TryGetNumberField(TEXT("speed"), Panel.Speed);
		PanelJson->TryGetNumberField(TEXT("crit"), Panel.Crit);
		PanelJson->TryGetNumberField(TEXT("combo"), Panel.Combo);
		PanelJson->TryGetNumberField(TEXT("dodge"), Panel.Dodge);
		PanelJson->TryGetNumberField(TEXT("counter"), Panel.Counter);
		PanelJson->TryGetNumberField(TEXT("stun"), Panel.Stun);
		PanelJson->TryGetNumberField(TEXT("life_steal"), Panel.LifeSteal);
		PanelJson->TryGetNumberField(TEXT("anti_crit"), Panel.AntiCrit);
		PanelJson->TryGetNumberField(TEXT("anti_combo"), Panel.AntiCombo);
		PanelJson->TryGetNumberField(TEXT("anti_dodge"), Panel.AntiDodge);
		PanelJson->TryGetNumberField(TEXT("anti_counter"), Panel.AntiCounter);
		PanelJson->TryGetNumberField(TEXT("anti_stun"), Panel.AntiStun);
		PanelJson->TryGetNumberField(TEXT("anti_life_steal"), Panel.AntiLifeSteal);
		PanelJson->TryGetNumberField(TEXT("crit_damage_bonus"), Panel.CritDamageBonus);
		PanelJson->TryGetNumberField(TEXT("crit_damage_reduction"), Panel.CritDamageReduction);
		PanelJson->TryGetNumberField(TEXT("final_bonus"), Panel.FinalBonus);
		PanelJson->TryGetNumberField(TEXT("final_reduction"), Panel.FinalReduction);
		PanelJson->TryGetNumberField(TEXT("pet_damage_bonus"), Panel.PetDamageBonus);
		PanelJson->TryGetNumberField(TEXT("pet_damage_reduction"), Panel.PetDamageReduction);
		PanelJson->TryGetNumberField(TEXT("heal_bonus"), Panel.HealBonus);
		return Panel;
	}

	FCleanSoftTissueDaoBodyInfo ParseDaoBodyInfo(const TSharedPtr<FJsonObject>& DaoJson)
	{
		FCleanSoftTissueDaoBodyInfo Info;
		if (!DaoJson.IsValid())
		{
			return Info;
		}
		DaoJson->TryGetStringField(TEXT("tag"), Info.Tag);
		DaoJson->TryGetStringField(TEXT("display_name"), Info.DisplayName);
		DaoJson->TryGetStringField(TEXT("description"), Info.Description);
		DaoJson->TryGetStringField(TEXT("icon_path"), Info.IconPath);
		DaoJson->TryGetStringField(TEXT("derived_summary"), Info.DerivedSummary);
		DaoJson->TryGetStringField(TEXT("penalty_summary"), Info.PenaltySummary);
		DaoJson->TryGetBoolField(TEXT("forbid_summon"), Info.bForbidSummon);
		Info.bValid = !Info.Tag.IsEmpty() || !Info.DisplayName.IsEmpty();
		return Info;
	}

	FCleanSoftTissuePendingChoice ParsePendingChoice(const TSharedPtr<FJsonObject>& ChoiceJson)
	{
		FCleanSoftTissuePendingChoice Choice;
		if (!ChoiceJson.IsValid())
		{
			return Choice;
		}
		ChoiceJson->TryGetStringField(TEXT("choice_id"), Choice.ChoiceId);
		ChoiceJson->TryGetStringField(TEXT("choice_type"), Choice.ChoiceType);
		ChoiceJson->TryGetStringField(TEXT("title"), Choice.Title);

		const TArray<TSharedPtr<FJsonValue>>* OptionArray = nullptr;
		if (ChoiceJson->TryGetArrayField(TEXT("options"), OptionArray) && OptionArray)
		{
			Choice.Options.Reserve(OptionArray->Num());
			for (const TSharedPtr<FJsonValue>& Val : *OptionArray)
			{
				if (Val.IsValid() && Val->Type == EJson::Object)
				{
					const TSharedPtr<FJsonObject> OptJson = Val->AsObject();
					FCleanSoftTissueChoiceOption Option;
					OptJson->TryGetStringField(TEXT("tag"), Option.Tag);
					OptJson->TryGetStringField(TEXT("display_name"), Option.DisplayName);
					OptJson->TryGetStringField(TEXT("description"), Option.Description);
					OptJson->TryGetStringField(TEXT("icon_path"), Option.IconPath);
					OptJson->TryGetStringField(TEXT("derived_summary"), Option.DerivedSummary);
					OptJson->TryGetStringField(TEXT("penalty_summary"), Option.PenaltySummary);
					if (!Option.Tag.IsEmpty())
					{
						Choice.Options.Add(MoveTemp(Option));
					}
				}
			}
		}
		Choice.bValid = !Choice.ChoiceId.IsEmpty() && Choice.Options.Num() > 0;
		return Choice;
	}

	FCleanSoftTissueDerivedMeta ParseDerivedMeta(const TSharedPtr<FJsonObject>& MetaJson)
	{
		FCleanSoftTissueDerivedMeta Meta;
		if (!MetaJson.IsValid())
		{
			return Meta;
		}
		MetaJson->TryGetNumberField(TEXT("round_shield_defense_pct"), Meta.RoundShieldDefensePct);
		MetaJson->TryGetNumberField(TEXT("dot_damage_bps"), Meta.DotDamageBps);
		MetaJson->TryGetNumberField(TEXT("big_hit_energy_gain"), Meta.BigHitEnergyGain);
		MetaJson->TryGetNumberField(TEXT("counter_defense_damage_bps"), Meta.CounterDefenseDamageBps);
		MetaJson->TryGetBoolField(TEXT("forbid_summon"), Meta.bForbidSummon);
		MetaJson->TryGetNumberField(TEXT("max_units_override"), Meta.MaxUnitsOverride);
		return Meta;
	}

	FCleanSoftTissueDerivedPreview ParseDerivedPreview(const TSharedPtr<FJsonObject>& PreviewJson)
	{
		FCleanSoftTissueDerivedPreview Preview;
		if (!PreviewJson.IsValid())
		{
			return Preview;
		}
		Preview.bValid = true;
		PreviewJson->TryGetStringField(TEXT("dao_body_tag"), Preview.DaoBodyTag);
		PreviewJson->TryGetNumberField(TEXT("empty_slot_count"), Preview.EmptySlotCount);
		PreviewJson->TryGetNumberField(TEXT("enemy_hero_speed"), Preview.EnemyHeroSpeed);

		const TSharedPtr<FJsonObject>* RawStatsPtr = nullptr;
		if (PreviewJson->TryGetObjectField(TEXT("raw_stats"), RawStatsPtr) && RawStatsPtr && RawStatsPtr->IsValid())
		{
			Preview.RawStats = ParseStatPanel(*RawStatsPtr);
		}
		const TSharedPtr<FJsonObject>* FinalStatsPtr = nullptr;
		if (PreviewJson->TryGetObjectField(TEXT("final_stats"), FinalStatsPtr) && FinalStatsPtr && FinalStatsPtr->IsValid())
		{
			Preview.FinalStats = ParseStatPanel(*FinalStatsPtr);
		}
		const TSharedPtr<FJsonObject>* MetaPtr = nullptr;
		if (PreviewJson->TryGetObjectField(TEXT("meta"), MetaPtr) && MetaPtr && MetaPtr->IsValid())
		{
			Preview.Meta = ParseDerivedMeta(*MetaPtr);
		}

		const TArray<TSharedPtr<FJsonValue>>* EntriesArray = nullptr;
		if (PreviewJson->TryGetArrayField(TEXT("entries"), EntriesArray) && EntriesArray)
		{
			Preview.Entries.Reserve(EntriesArray->Num());
			for (const TSharedPtr<FJsonValue>& Val : *EntriesArray)
			{
				if (Val.IsValid() && Val->Type == EJson::Object)
				{
					const TSharedPtr<FJsonObject> EntryJson = Val->AsObject();
					FCleanSoftTissueDerivedStatEntry Entry;
					EntryJson->TryGetStringField(TEXT("stat_tag"), Entry.StatTag);
					EntryJson->TryGetStringField(TEXT("label"), Entry.Label);
					EntryJson->TryGetNumberField(TEXT("flat_bonus"), Entry.FlatBonus);
					EntryJson->TryGetNumberField(TEXT("percent_bps"), Entry.PercentBps);
					double OverrideNum = 0.0;
					if (EntryJson->TryGetNumberField(TEXT("override_value"), OverrideNum))
					{
						Entry.bHasOverride = true;
						Entry.OverrideValue = OverrideNum;
					}
					EntryJson->TryGetNumberField(TEXT("final_value"), Entry.FinalValue);
					Preview.Entries.Add(MoveTemp(Entry));
				}
			}
		}
		return Preview;
	}

	void ParseDoubleMapField(const TSharedPtr<FJsonObject>& ParentJson, const FString& FieldName, TMap<FString, double>& OutMap)
	{
		OutMap.Reset();
		if (!ParentJson.IsValid())
		{
			return;
		}
		const TSharedPtr<FJsonObject>* MapObjPtr = nullptr;
		if (ParentJson->TryGetObjectField(FieldName, MapObjPtr) && MapObjPtr && MapObjPtr->IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*MapObjPtr)->Values)
			{
				if (Pair.Value.IsValid() && Pair.Value->Type == EJson::Number)
				{
					OutMap.Add(Pair.Key, Pair.Value->AsNumber());
				}
			}
		}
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
		SlotJson->TryGetBoolField(TEXT("is_next_battle_only"), Slot.bIsNextBattleOnly);
		SlotJson->TryGetNumberField(TEXT("gold_per_turn"), Slot.GoldPerTurn);
		SlotJson->TryGetNumberField(TEXT("max_stacks"), Slot.MaxStacks);
		SlotJson->TryGetNumberField(TEXT("current_stacks"), Slot.CurrentStacks);
		SlotJson->TryGetStringField(TEXT("tag_category"), Slot.TagCategory);

		const TArray<TSharedPtr<FJsonValue>>* ModArray = nullptr;
		if (SlotJson->TryGetArrayField(TEXT("modifiers"), ModArray) && ModArray)
		{
			Slot.Modifiers.Reserve(ModArray->Num());
			for (const TSharedPtr<FJsonValue>& Val : *ModArray)
			{
				if (Val.IsValid() && Val->Type == EJson::Object)
				{
					Slot.Modifiers.Add(ParseStatModifier(Val->AsObject()));
				}
			}
		}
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
		OppJson->TryGetBoolField(TEXT("is_ghost"), Info.bIsGhost);
		OppJson->TryGetStringField(TEXT("source_label"), Info.SourceLabel);
		OppJson->TryGetNumberField(TEXT("attack"), Info.Attack);
		OppJson->TryGetNumberField(TEXT("defense"), Info.Defense);
		OppJson->TryGetNumberField(TEXT("max_hp"), Info.MaxHP);
		OppJson->TryGetNumberField(TEXT("speed"), Info.Speed);
		OppJson->TryGetStringField(TEXT("pet_name"), Info.PetName);
		OppJson->TryGetStringField(TEXT("active_trick_name"), Info.ActiveTrickName);
		OppJson->TryGetNumberField(TEXT("occultism_count"), Info.OccultismCount);
		return Info;
	}

	FCleanSoftTissuePlayerStats ParsePlayerStats(const TSharedPtr<FJsonObject>& StatsJson)
	{
		FCleanSoftTissuePlayerStats Stats;
		if (!StatsJson.IsValid())
		{
			return Stats;
		}
		Stats.bLoaded = true;
		StatsJson->TryGetNumberField(TEXT("elo_rating"), Stats.EloRating);
		StatsJson->TryGetNumberField(TEXT("total_matches"), Stats.TotalMatches);
		StatsJson->TryGetNumberField(TEXT("total_ten_wins"), Stats.TotalTenWins);
		StatsJson->TryGetNumberField(TEXT("battle_wins"), Stats.BattleWins);
		StatsJson->TryGetNumberField(TEXT("battle_losses"), Stats.BattleLosses);
		StatsJson->TryGetNumberField(TEXT("win_rate_pct"), Stats.WinRatePct);
		StatsJson->TryGetNumberField(TEXT("current_win_streak"), Stats.CurrentWinStreak);
		StatsJson->TryGetNumberField(TEXT("best_win_streak"), Stats.BestWinStreak);
		StatsJson->TryGetNumberField(TEXT("ghost_pool_count"), Stats.GhostPoolCount);
		return Stats;
	}

	FCleanSoftTissueMatchHistoryItem ParseMatchHistoryItem(const TSharedPtr<FJsonObject>& ItemJson)
	{
		FCleanSoftTissueMatchHistoryItem Item;
		if (!ItemJson.IsValid())
		{
			return Item;
		}
		ItemJson->TryGetStringField(TEXT("match_id"), Item.MatchId);
		ItemJson->TryGetStringField(TEXT("mode"), Item.Mode);
		ItemJson->TryGetStringField(TEXT("state"), Item.State);
		ItemJson->TryGetStringField(TEXT("outcome"), Item.Outcome);
		ItemJson->TryGetNumberField(TEXT("current_turn"), Item.CurrentTurn);
		ItemJson->TryGetNumberField(TEXT("lives"), Item.Lives);
		ItemJson->TryGetNumberField(TEXT("max_lives"), Item.MaxLives);
		ItemJson->TryGetNumberField(TEXT("victories"), Item.Victories);
		ItemJson->TryGetNumberField(TEXT("target_victories"), Item.TargetVictories);
		ItemJson->TryGetNumberField(TEXT("losses"), Item.Losses);
		double UpdatedAtNum = 0.0;
		if (ItemJson->TryGetNumberField(TEXT("updated_at"), UpdatedAtNum))
		{
			Item.UpdatedAt = static_cast<int64>(UpdatedAtNum);
		}

		const TArray<TSharedPtr<FJsonValue>>* BattleIdArray = nullptr;
		if (ItemJson->TryGetArrayField(TEXT("battle_ids"), BattleIdArray) && BattleIdArray)
		{
			for (const TSharedPtr<FJsonValue>& Val : *BattleIdArray)
			{
				if (Val.IsValid() && Val->Type == EJson::String)
				{
					Item.BattleIds.Add(Val->AsString());
				}
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* BattlesArray = nullptr;
		if (ItemJson->TryGetArrayField(TEXT("battles"), BattlesArray) && BattlesArray)
		{
			for (const TSharedPtr<FJsonValue>& Val : *BattlesArray)
			{
				if (Val.IsValid() && Val->Type == EJson::Object)
				{
					const TSharedPtr<FJsonObject> BattleObj = Val->AsObject();
					FCleanSoftTissueBattleHistoryItem Entry;
					BattleObj->TryGetStringField(TEXT("battle_id"), Entry.BattleId);
					BattleObj->TryGetNumberField(TEXT("turn"), Entry.Turn);
					BattleObj->TryGetStringField(TEXT("winner_side"), Entry.WinnerSide);
					BattleObj->TryGetStringField(TEXT("opponent_name"), Entry.OpponentName);
					BattleObj->TryGetBoolField(TEXT("opponent_is_ghost"), Entry.bOpponentIsGhost);
					double CreatedAtNum = 0.0;
					if (BattleObj->TryGetNumberField(TEXT("created_at"), CreatedAtNum))
					{
						Entry.CreatedAt = static_cast<int64>(CreatedAtNum);
					}
					Item.Battles.Add(MoveTemp(Entry));
				}
			}
		}
		return Item;
	}

	FCleanSoftTissueRoomInfo ParseRoomInfo(const TSharedPtr<FJsonObject>& RoomJson)
	{
		FCleanSoftTissueRoomInfo Room;
		if (!RoomJson.IsValid())
		{
			return Room;
		}
		RoomJson->TryGetStringField(TEXT("room_code"), Room.RoomCode);
		RoomJson->TryGetStringField(TEXT("status"), Room.Status);
		RoomJson->TryGetStringField(TEXT("host_user_id"), Room.HostUserId);
		RoomJson->TryGetStringField(TEXT("host_display_name"), Room.HostDisplayName);
		RoomJson->TryGetStringField(TEXT("guest_user_id"), Room.GuestUserId);
		RoomJson->TryGetStringField(TEXT("guest_display_name"), Room.GuestDisplayName);
		RoomJson->TryGetStringField(TEXT("match_id"), Room.MatchId);
		RoomJson->TryGetNumberField(TEXT("max_lives"), Room.MaxLives);
		RoomJson->TryGetNumberField(TEXT("turn_duration_sec"), Room.TurnDurationSec);
		RoomJson->TryGetBoolField(TEXT("is_host"), Room.bIsHost);
		RoomJson->TryGetBoolField(TEXT("can_start"), Room.bCanStart);
		Room.bInRoom = !Room.RoomCode.IsEmpty() && Room.Status == TEXT("waiting");
		return Room;
	}

	constexpr float FallbackPollIntervalSeconds = 3.0f; //WebSocket兜底轮询周期秒数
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

	if (UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr)
	{
		Network->OnWebSocketEvent.RemoveAll(this);
		Network->OnWebSocketStateChanged.RemoveAll(this);
		Network->OnWebSocketEvent.AddDynamic(this, &UCleanSoftTissueMatchSubsystem::HandleWebSocketEvent);
		Network->OnWebSocketStateChanged.AddDynamic(this, &UCleanSoftTissueMatchSubsystem::HandleWebSocketStateChanged);
	}

	FallbackPollTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UCleanSoftTissueMatchSubsystem::HandleFallbackPollTick),
		CleanSoftTissueMatchSubsystemPrivate::FallbackPollIntervalSeconds);

	print(Core, Display, TEXT("UCleanSoftTissueMatchSubsystem::Initialize deviceId=%s"), *GuestDeviceId);
}

//清理运行时状态
void UCleanSoftTissueMatchSubsystem::Deinitialize()
{
	if (FallbackPollTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(FallbackPollTickerHandle);
		FallbackPollTickerHandle.Reset();
	}
	if (DeferredSyncTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(DeferredSyncTickerHandle);
		DeferredSyncTickerHandle.Reset();
	}
	if (UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr)
	{
		Network->OnWebSocketEvent.RemoveAll(this);
		Network->OnWebSocketStateChanged.RemoveAll(this);
	}
	bRequestInFlight = false;
	bPendingRoomSync = false;
	PendingSyncMatchId.Empty();
	PendingFetchReplayBattleId.Empty();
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
	Network->PostJson(TEXT("/api/auth/guest"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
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
	Network->PostJson(TEXT("/api/user/profile"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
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
	Network->PostJson(TEXT("/api/match/start"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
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
	Network->PostJson(TEXT("/api/build/roll"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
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
	Network->PostJson(TEXT("/api/build/freeze"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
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
	Network->PostJson(TEXT("/api/build/buy"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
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
	Network->PostJson(TEXT("/api/build/sell"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
}

//提交当前待确认的通用多选一事件（如开局道体三选一）
void UCleanSoftTissueMatchSubsystem::ChooseOption(const FString& ChoiceId, const FString& OptionTag)
{
	if (!CurrentMatch.bHasActiveMatch)
	{
		OnMatchRequestFailed.Broadcast(TEXT("ChooseOption"), TEXT("No active match"));
		return;
	}
	const FString TrimmedOptionTag = OptionTag.TrimStartAndEnd();
	if (TrimmedOptionTag.IsEmpty())
	{
		OnMatchRequestFailed.Broadcast(TEXT("ChooseOption"), TEXT("Option tag is required"));
		return;
	}
	FString EffectiveChoiceId = ChoiceId.TrimStartAndEnd();
	if (EffectiveChoiceId.IsEmpty() && CurrentBuild.PendingChoice.bValid)
	{
		EffectiveChoiceId = CurrentBuild.PendingChoice.ChoiceId;
	}
	if (!BeginRequest(TEXT("ChooseOption")))
	{
		return;
	}
	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		OnMatchRequestFailed.Broadcast(TEXT("ChooseOption"), TEXT("Network subsystem unavailable"));
		return;
	}

	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("match_id"), CurrentMatch.MatchId);
	Body->SetNumberField(TEXT("version"), CurrentMatch.Version);
	Body->SetStringField(TEXT("choice_id"), EffectiveChoiceId);
	Body->SetStringField(TEXT("option_tag"), TrimmedOptionTag);
	Body->SetStringField(TEXT("request_id"), NextRequestId());

	print_dev(Core, Display, TEXT("UCleanSoftTissueMatchSubsystem::ChooseOption match=%s ver=%d choice=%s option=%s"),
		*CurrentMatch.MatchId, CurrentMatch.Version, *EffectiveChoiceId, *TrimmedOptionTag);

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->PostJson(TEXT("/api/build/choose"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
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
	Network->PostJson(TEXT("/api/build/end_turn"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
}

//按战报编号下载权威战报
void UCleanSoftTissueMatchSubsystem::FetchBattleReplay(const FString& BattleId)
{
	if (BattleId.IsEmpty())
	{
		return;
	}
	if (!BeginRequest(TEXT("FetchBattleReplay")))
	{
		PendingFetchReplayBattleId = BattleId;
		ScheduleDeferredSync();
		print_dev(Core, Display, TEXT("UCleanSoftTissueMatchSubsystem::FetchBattleReplay queued busy battle=%s"), *BattleId);
		return;
	}
	if (PendingFetchReplayBattleId == BattleId)
	{
		PendingFetchReplayBattleId.Empty();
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
	Network->PostJson(TEXT("/api/match/watch_done"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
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
	Network->PostJson(TEXT("/api/match/abandon"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
}

//拉取近期历史对局，战报列表与战绩统计
void UCleanSoftTissueMatchSubsystem::FetchMatchHistory()
{
	if (!UserProfile.bLoggedIn)
	{
		OnMatchRequestFailed.Broadcast(TEXT("FetchMatchHistory"), TEXT("Please login first"));
		return;
	}
	if (!BeginRequest(TEXT("FetchMatchHistory")))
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
	Callback.BindUFunction(this, FName(TEXT("HandleMatchHistoryResponse")));
	Network->GetJson(TEXT("/api/history/matches"), Callback);
}

//设置待播放的历史战报编号并标记回放模式
void UCleanSoftTissueMatchSubsystem::BeginHistoryReplay(const FString& BattleId)
{
	PendingHistoryReplayBattleId = BattleId;
}

//清除历史战报回放上下文
void UCleanSoftTissueMatchSubsystem::ClearHistoryReplay()
{
	PendingHistoryReplayBattleId.Empty();
}

//清空本地缓存对局态
void UCleanSoftTissueMatchSubsystem::ClearLocalMatchState()
{
	CurrentMatch = FCleanSoftTissueMatchModel();
	CurrentBuild = FCleanSoftTissueBuildModel();
	LastReplayPacket = FBattleReplayPacket();
	LastServerSyncPlatformSeconds = 0.0;
	PendingFetchReplayBattleId.Empty();
	PendingSyncMatchId.Empty();
}
//*******************************************************************对局与商店请求*******************************************************************//


//*******************************************************************双人房间请求*******************************************************************//
//创建4位房间码好友双人房
void UCleanSoftTissueMatchSubsystem::CreateDuoRoom(int32 MaxLives, int32 TurnDurationSec)
{
	if (!UserProfile.bLoggedIn)
	{
		OnMatchRequestFailed.Broadcast(TEXT("CreateDuoRoom"), TEXT("Please login first"));
		return;
	}
	if (!BeginRequest(TEXT("CreateDuoRoom")))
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
	Body->SetNumberField(TEXT("max_lives"), MaxLives);
	Body->SetNumberField(TEXT("turn_duration_sec"), TurnDurationSec);

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleRoomResponse")));
	Network->PostJson(TEXT("/api/room/create"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
}

//按4位房间码加入好友双人房
void UCleanSoftTissueMatchSubsystem::JoinDuoRoom(const FString& RoomCode)
{
	if (!UserProfile.bLoggedIn)
	{
		OnMatchRequestFailed.Broadcast(TEXT("JoinDuoRoom"), TEXT("Please login first"));
		return;
	}
	const FString Trimmed = RoomCode.TrimStartAndEnd().ToUpper();
	if (Trimmed.IsEmpty())
	{
		OnMatchRequestFailed.Broadcast(TEXT("JoinDuoRoom"), TEXT("Room code is required"));
		return;
	}
	if (!BeginRequest(TEXT("JoinDuoRoom")))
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
	Body->SetStringField(TEXT("room_code"), Trimmed);

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleRoomResponse")));
	Network->PostJson(TEXT("/api/room/join"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
}

//由房主正式开始双人1v1实时对局
void UCleanSoftTissueMatchSubsystem::StartDuoRoom()
{
	if (!UserProfile.bLoggedIn || !CurrentRoom.bInRoom)
	{
		OnMatchRequestFailed.Broadcast(TEXT("StartDuoRoom"), TEXT("Not in a waiting room"));
		return;
	}
	if (!BeginRequest(TEXT("StartDuoRoom")))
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
	Body->SetStringField(TEXT("room_code"), CurrentRoom.RoomCode);

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleMatchPayloadResponse")));
	Network->PostJson(TEXT("/api/room/start"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
}

//退出当前等待中的双人房间
void UCleanSoftTissueMatchSubsystem::LeaveDuoRoom()
{
	if (!UserProfile.bLoggedIn)
	{
		CurrentRoom = FCleanSoftTissueRoomInfo();
		OnRoomUpdated.Broadcast(CurrentRoom);
		return;
	}
	if (!BeginRequest(TEXT("LeaveDuoRoom")))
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
	Body->SetStringField(TEXT("room_code"), CurrentRoom.RoomCode);

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleRoomResponse")));
	Network->PostJson(TEXT("/api/room/leave"), CleanSoftTissueMatchSubsystemPrivate::SerializeJson(Body), Callback);
}

//拉取当前所在等待房（轮询兜底）
void UCleanSoftTissueMatchSubsystem::FetchCurrentRoom()
{
	if (!UserProfile.bLoggedIn)
	{
		return;
	}
	if (!BeginRequest(TEXT("FetchCurrentRoom")))
	{
		bPendingRoomSync = true;
		ScheduleDeferredSync();
		return;
	}
	UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!Network)
	{
		EndRequest();
		return;
	}

	FCleanSoftTissueNetworkJsonResponse Callback;
	Callback.BindUFunction(this, FName(TEXT("HandleRoomResponse")));
	Network->GetJson(TEXT("/api/room/current"), Callback);
}
//*******************************************************************双人房间请求*******************************************************************//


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

//读取玩家随机匹配战绩统计
const FCleanSoftTissuePlayerStats& UCleanSoftTissueMatchSubsystem::GetPlayerStats() const
{
	return PlayerStats;
}

//读取最近拉取的历史对局列表
const TArray<FCleanSoftTissueMatchHistoryItem>& UCleanSoftTissueMatchSubsystem::GetMatchHistory() const
{
	return CachedMatchHistory;
}

//查询是否处于历史战报重播模式
bool UCleanSoftTissueMatchSubsystem::HasPendingHistoryReplay() const
{
	return !PendingHistoryReplayBattleId.IsEmpty();
}

//读取待重播的历史战报编号
const FString& UCleanSoftTissueMatchSubsystem::GetPendingHistoryReplayBattleId() const
{
	return PendingHistoryReplayBattleId;
}

//读取当前双人房间状态
const FCleanSoftTissueRoomInfo& UCleanSoftTissueMatchSubsystem::GetCurrentRoom() const
{
	return CurrentRoom;
}

//查询是否处于等待中的双人房间
bool UCleanSoftTissueMatchSubsystem::IsInWaitingRoom() const
{
	return CurrentRoom.bInRoom;
}

//计算当前回合剩余倒计时秒数（无倒计时返回-1）
float UCleanSoftTissueMatchSubsystem::GetRemainingTurnSeconds() const
{
	if (!CurrentMatch.bHasActiveMatch || CurrentMatch.TurnEndUnixMs <= 0 || LastServerSyncPlatformSeconds <= 0.0)
	{
		return -1.0f;
	}
	const double InitialRemainingSec = static_cast<double>(CurrentMatch.TurnEndUnixMs - CurrentMatch.ServerUnixMs) / 1000.0;
	const double ElapsedSec = FPlatformTime::Seconds() - LastServerSyncPlatformSeconds;
	return static_cast<float>(FMath::Max(0.0, InitialRemainingSec - ElapsedSec));
}

//查询WebSocket长连接当前是否在线
bool UCleanSoftTissueMatchSubsystem::IsWebSocketConnected() const
{
	if (UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr)
	{
		return Network->IsWebSocketConnected();
	}
	return false;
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
	int32 EloValue = 0;
	if (Root->TryGetNumberField(TEXT("elo_rating"), EloValue) && EloValue > 0)
	{
		UserProfile.EloRating = EloValue;
		PlayerStats.EloRating = EloValue;
	}
	UserProfile.bLoggedIn = !UserProfile.UserId.IsEmpty() && !Token.IsEmpty();

	if (UCleanSoftTissueNetworkSubsystem* Network = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr)
	{
		Network->SetAuthToken(Token);
		if (UserProfile.bLoggedIn)
		{
			Network->ConnectWebSocket();
		}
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
		bool bSyncedFromConflictPayload = false;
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
				bSyncedFromConflictPayload = true;
				OnMatchStateUpdated.Broadcast(CurrentMatch, CurrentBuild);
			}
		}
		if (StatusCode == 409 && !bSyncedFromConflictPayload && CurrentMatch.bHasActiveMatch && !CurrentMatch.MatchId.IsEmpty())
		{
			RequestMatchSync(CurrentMatch.MatchId);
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

	//开局成功后清理旧的等待房间显示态
	if (CurrentMatch.bHasActiveMatch && CurrentMatch.Mode == TEXT("duo") && CurrentRoom.bInRoom)
	{
		CurrentRoom.bInRoom = false;
		CurrentRoom.Status = TEXT("in_match");
		CurrentRoom.MatchId = CurrentMatch.MatchId;
		OnRoomUpdated.Broadcast(CurrentRoom);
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

//处理历史对局与战绩统计响应
void UCleanSoftTissueMatchSubsystem::HandleMatchHistoryResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody)
{
	using namespace CleanSoftTissueMatchSubsystemPrivate;
	const FString ActionName = PendingActionName;
	EndRequest();

	if (Result != ECleanSoftTissueNetworkResult::Success)
	{
		const FString ErrorMsg = ExtractErrorMessage(ResponseBody, StatusCode, Result);
		print(Core, Warning, TEXT("UCleanSoftTissueMatchSubsystem::HandleMatchHistoryResponse failed status=%d err=%s"), StatusCode, *ErrorMsg);
		OnMatchRequestFailed.Broadcast(ActionName, ErrorMsg);
		return;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseBody);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OnMatchRequestFailed.Broadcast(ActionName, TEXT("Invalid history json response"));
		return;
	}

	const TSharedPtr<FJsonObject>* StatsJsonPtr = nullptr;
	if (Root->TryGetObjectField(TEXT("stats"), StatsJsonPtr) && StatsJsonPtr && StatsJsonPtr->IsValid())
	{
		PlayerStats = ParsePlayerStats(*StatsJsonPtr);
		UserProfile.EloRating = PlayerStats.EloRating;
	}

	CachedMatchHistory.Reset();
	const TArray<TSharedPtr<FJsonValue>>* MatchArray = nullptr;
	if (Root->TryGetArrayField(TEXT("matches"), MatchArray) && MatchArray)
	{
		CachedMatchHistory.Reserve(MatchArray->Num());
		for (const TSharedPtr<FJsonValue>& Val : *MatchArray)
		{
			if (Val.IsValid() && Val->Type == EJson::Object)
			{
				CachedMatchHistory.Add(ParseMatchHistoryItem(Val->AsObject()));
			}
		}
	}

	print_dev(Core, Display, TEXT("UCleanSoftTissueMatchSubsystem::HandleMatchHistoryResponse loaded matches=%d elo=%d ghosts=%d"),
		CachedMatchHistory.Num(), PlayerStats.EloRating, PlayerStats.GhostPoolCount);
	OnMatchHistoryUpdated.Broadcast(PlayerStats, CachedMatchHistory);
}

//处理双人房间建房进房退房查询响应
void UCleanSoftTissueMatchSubsystem::HandleRoomResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody)
{
	using namespace CleanSoftTissueMatchSubsystemPrivate;
	const FString ActionName = PendingActionName;
	EndRequest();

	if (Result != ECleanSoftTissueNetworkResult::Success)
	{
		TSharedPtr<FJsonObject> ErrRoot;
		const TSharedRef<TJsonReader<>> ErrReader = TJsonReaderFactory<>::Create(ResponseBody);
		if (FJsonSerializer::Deserialize(ErrReader, ErrRoot) && ErrRoot.IsValid())
		{
			FString ExistingActiveId;
			if (ErrRoot->TryGetStringField(TEXT("active_match_id"), ExistingActiveId) && !ExistingActiveId.IsEmpty())
			{
				UserProfile.ActiveMatchId = ExistingActiveId;
			}
		}
		const FString ErrorMsg = ExtractErrorMessage(ResponseBody, StatusCode, Result);
		print(Core, Warning, TEXT("UCleanSoftTissueMatchSubsystem::HandleRoomResponse action=%s failed status=%d err=%s"),
			*ActionName, StatusCode, *ErrorMsg);
		OnMatchRequestFailed.Broadcast(ActionName, ErrorMsg);
		return;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseBody);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OnMatchRequestFailed.Broadcast(ActionName, TEXT("Invalid room json response"));
		return;
	}

	const TSharedPtr<FJsonObject>* RoomJsonPtr = nullptr;
	if (Root->TryGetObjectField(TEXT("room"), RoomJsonPtr) && RoomJsonPtr && RoomJsonPtr->IsValid())
	{
		CurrentRoom = ParseRoomInfo(*RoomJsonPtr);
	}
	else
	{
		CurrentRoom = FCleanSoftTissueRoomInfo();
	}

	if (ActionName == TEXT("LeaveDuoRoom"))
	{
		CurrentRoom = FCleanSoftTissueRoomInfo();
	}

	print_dev(Core, Display, TEXT("UCleanSoftTissueMatchSubsystem::HandleRoomResponse action=%s code=%s status=%s canStart=%d"),
		*ActionName, *CurrentRoom.RoomCode, *CurrentRoom.Status, CurrentRoom.bCanStart ? 1 : 0);
	OnRoomUpdated.Broadcast(CurrentRoom);

	if (CurrentRoom.Status == TEXT("in_match") && !CurrentRoom.MatchId.IsEmpty())
	{
		UserProfile.ActiveMatchId = CurrentRoom.MatchId;
		RequestMatchSync(CurrentRoom.MatchId);
	}
}

//处理服务端WebSocket推送的room_updated与match_changed事件
void UCleanSoftTissueMatchSubsystem::HandleWebSocketEvent(const FString& EventType, const FString& RawJson)
{
	using namespace CleanSoftTissueMatchSubsystemPrivate;
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RawJson);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return;
	}

	const TSharedPtr<FJsonObject>* PayloadPtr = nullptr;
	if (!Root->TryGetObjectField(TEXT("payload"), PayloadPtr) || !PayloadPtr || !PayloadPtr->IsValid())
	{
		return;
	}
	const TSharedPtr<FJsonObject>& Payload = *PayloadPtr;

	if (EventType == TEXT("room_updated"))
	{
		const FCleanSoftTissueRoomInfo UpdatedRoom = ParseRoomInfo(Payload);
		CurrentRoom = UpdatedRoom;
		if (CurrentRoom.Status == TEXT("closed"))
		{
			CurrentRoom.bInRoom = false;
		}
		print(Core, Display, TEXT("UCleanSoftTissueMatchSubsystem::HandleWebSocketEvent room_updated code=%s status=%s match=%s"),
			*CurrentRoom.RoomCode, *CurrentRoom.Status, *CurrentRoom.MatchId);
		OnRoomUpdated.Broadcast(CurrentRoom);

		if (CurrentRoom.Status == TEXT("in_match") && !CurrentRoom.MatchId.IsEmpty())
		{
			UserProfile.ActiveMatchId = CurrentRoom.MatchId;
			RequestMatchSync(CurrentRoom.MatchId);
		}
		return;
	}

	if (EventType == TEXT("match_changed"))
	{
		FString EventMatchId;
		Payload->TryGetStringField(TEXT("match_id"), EventMatchId);
		if (EventMatchId.IsEmpty())
		{
			return;
		}
		if (EventMatchId == CurrentMatch.MatchId || EventMatchId == UserProfile.ActiveMatchId || EventMatchId == CurrentRoom.MatchId)
		{
			print_dev(Core, Display, TEXT("UCleanSoftTissueMatchSubsystem::HandleWebSocketEvent match_changed match=%s"), *EventMatchId);
			RequestMatchSync(EventMatchId);
		}
	}
}

//断线重连成功后主动校准当前对局或房间状态
void UCleanSoftTissueMatchSubsystem::HandleWebSocketStateChanged(bool bConnected)
{
	if (!bConnected || !UserProfile.bLoggedIn)
	{
		return;
	}
	if (CurrentMatch.bHasActiveMatch &&
		CurrentMatch.Phase != ECleanSoftTissueMatchPhase::Finished &&
		CurrentMatch.Phase != ECleanSoftTissueMatchPhase::Abandoned)
	{
		RequestMatchSync(CurrentMatch.MatchId);
	}
	else if (CurrentRoom.bInRoom)
	{
		FetchCurrentRoom();
	}
}
//*******************************************************************响应回调*******************************************************************//


//*******************************************************************工具函数*******************************************************************//
//读取或生成持久化游客设备编号，支持-GuestDeviceId命令行覆写与多PIE实例自动区分账号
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

	FString FileName = CleanSoftTissueMatchSubsystemPrivate::GuestDeviceIdFileName;
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (const FWorldContext* WorldContext = GameInstance->GetWorldContext())
		{
			if (WorldContext->PIEInstance > 0)
			{
				FileName = FString::Printf(TEXT("guest_device_id_pie%d.txt"), WorldContext->PIEInstance);
			}
		}
	}

	const FString FilePath = FPaths::ProjectSavedDir() / FileName;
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

//释放进行中标记并排期下一帧消费排队同步任务
void UCleanSoftTissueMatchSubsystem::EndRequest()
{
	bRequestInFlight = false;
	PendingActionName.Empty();

	if (!PendingFetchReplayBattleId.IsEmpty() || !PendingSyncMatchId.IsEmpty() || bPendingRoomSync)
	{
		ScheduleDeferredSync();
	}
}

//排期在下一帧消费排队的战报或状态同步请求
void UCleanSoftTissueMatchSubsystem::ScheduleDeferredSync()
{
	if (DeferredSyncTickerHandle.IsValid())
	{
		return;
	}
	DeferredSyncTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UCleanSoftTissueMatchSubsystem::HandleDeferredSyncTick),
		0.0f);
}

//下一帧消费排队中的战报或状态同步任务
bool UCleanSoftTissueMatchSubsystem::HandleDeferredSyncTick(float DeltaTime)
{
	DeferredSyncTickerHandle.Reset();
	if (bRequestInFlight || !UserProfile.bLoggedIn)
	{
		return false;
	}
	if (!PendingFetchReplayBattleId.IsEmpty())
	{
		const FString BattleIdToFetch = PendingFetchReplayBattleId;
		PendingFetchReplayBattleId.Empty();
		FetchBattleReplay(BattleIdToFetch);
		return false;
	}
	if (!PendingSyncMatchId.IsEmpty())
	{
		const FString MatchIdToSync = PendingSyncMatchId;
		PendingSyncMatchId.Empty();
		ResumeMatch(MatchIdToSync);
		return false;
	}
	if (bPendingRoomSync)
	{
		bPendingRoomSync = false;
		FetchCurrentRoom();
		return false;
	}
	return false;
}

//立即或排队向服务端拉取最新对局状态
void UCleanSoftTissueMatchSubsystem::RequestMatchSync(const FString& MatchId)
{
	if (MatchId.IsEmpty() || !UserProfile.bLoggedIn)
	{
		return;
	}
	if (bRequestInFlight)
	{
		PendingSyncMatchId = MatchId;
		ScheduleDeferredSync();
		return;
	}
	ResumeMatch(MatchId);
}

//等待房与双人等待阶段的低频轮询兜底
bool UCleanSoftTissueMatchSubsystem::HandleFallbackPollTick(float DeltaTime)
{
	if (!UserProfile.bLoggedIn || bRequestInFlight)
	{
		return true;
	}
	if (CurrentRoom.bInRoom)
	{
		FetchCurrentRoom();
		return true;
	}
	if (CurrentMatch.bHasActiveMatch && CurrentMatch.Mode == TEXT("duo") &&
		CurrentMatch.Phase != ECleanSoftTissueMatchPhase::Finished &&
		CurrentMatch.Phase != ECleanSoftTissueMatchPhase::Abandoned &&
		(CurrentMatch.Phase == ECleanSoftTissueMatchPhase::WaitingOpponent || !IsWebSocketConnected()))
	{
		RequestMatchSync(CurrentMatch.MatchId);
	}
	return true;
}

//解析对局与构筑联合JSON
bool UCleanSoftTissueMatchSubsystem::ParseMatchPayload(const FString& JsonBody, FString& OutError)
{
	using namespace CleanSoftTissueMatchSubsystemPrivate;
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
	MatchJson->TryGetNumberField(TEXT("turn_duration_sec"), ParsedMatch.TurnDurationSec);
	double TurnEndNum = 0.0;
	if (MatchJson->TryGetNumberField(TEXT("turn_end_unix_ms"), TurnEndNum))
	{
		ParsedMatch.TurnEndUnixMs = static_cast<int64>(TurnEndNum);
	}
	double ServerUnixNum = 0.0;
	if (MatchJson->TryGetNumberField(TEXT("server_unix_ms"), ServerUnixNum))
	{
		ParsedMatch.ServerUnixMs = static_cast<int64>(ServerUnixNum);
	}
	MatchJson->TryGetStringField(TEXT("opponent_name"), ParsedMatch.OpponentName);
	MatchJson->TryGetNumberField(TEXT("opponent_lives"), ParsedMatch.OpponentLives);
	MatchJson->TryGetNumberField(TEXT("opponent_max_lives"), ParsedMatch.OpponentMaxLives);
	MatchJson->TryGetNumberField(TEXT("opponent_victories"), ParsedMatch.OpponentVictories);
	MatchJson->TryGetBoolField(TEXT("opponent_ready"), ParsedMatch.bOpponentReady);
	MatchJson->TryGetStringField(TEXT("opponent_state"), ParsedMatch.OpponentState);
	MatchJson->TryGetStringField(TEXT("room_code"), ParsedMatch.RoomCode);
	ParsedMatch.bHasActiveMatch = !ParsedMatch.MatchId.IsEmpty();

	if (ParsedMatch.ServerUnixMs > 0)
	{
		LastServerSyncPlatformSeconds = FPlatformTime::Seconds();
	}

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
		BuildJson->TryGetNumberField(TEXT("extra_gold_per_turn"), ParsedBuild.ExtraGoldPerTurn);
		BuildJson->TryGetNumberField(TEXT("pending_next_turn_gold"), ParsedBuild.PendingNextTurnGold);
		BuildJson->TryGetNumberField(TEXT("max_occultism_slots"), ParsedBuild.MaxOccultismSlots);
		BuildJson->TryGetNumberField(TEXT("pills_consumed"), ParsedBuild.PillsConsumed);
		BuildJson->TryGetStringField(TEXT("hero_name"), ParsedBuild.HeroName);
		BuildJson->TryGetStringField(TEXT("dao_body_tag"), ParsedBuild.DaoBodyTag);
		const TSharedPtr<FJsonObject>* DaoBodyJsonPtr = nullptr;
		if (BuildJson->TryGetObjectField(TEXT("dao_body"), DaoBodyJsonPtr) && DaoBodyJsonPtr && DaoBodyJsonPtr->IsValid())
		{
			ParsedBuild.DaoBody = ParseDaoBodyInfo(*DaoBodyJsonPtr);
		}
		const TSharedPtr<FJsonObject>* PendingChoiceJsonPtr = nullptr;
		if (BuildJson->TryGetObjectField(TEXT("pending_choice"), PendingChoiceJsonPtr) && PendingChoiceJsonPtr && PendingChoiceJsonPtr->IsValid())
		{
			ParsedBuild.PendingChoice = ParsePendingChoice(*PendingChoiceJsonPtr);
		}
		BuildJson->TryGetNumberField(TEXT("hero_attack"), ParsedBuild.HeroAttack);
		BuildJson->TryGetNumberField(TEXT("hero_defense"), ParsedBuild.HeroDefense);
		BuildJson->TryGetNumberField(TEXT("hero_max_hp"), ParsedBuild.HeroMaxHP);
		BuildJson->TryGetNumberField(TEXT("hero_speed"), ParsedBuild.HeroSpeed);
		BuildJson->TryGetNumberField(TEXT("bonus_attack"), ParsedBuild.BonusAttack);
		BuildJson->TryGetNumberField(TEXT("bonus_defense"), ParsedBuild.BonusDefense);
		BuildJson->TryGetNumberField(TEXT("bonus_max_hp"), ParsedBuild.BonusMaxHP);
		BuildJson->TryGetNumberField(TEXT("bonus_speed"), ParsedBuild.BonusSpeed);
		ParseDoubleMapField(BuildJson, TEXT("bonus_stats"), ParsedBuild.BonusStats);
		ParseDoubleMapField(BuildJson, TEXT("temp_modifiers"), ParsedBuild.TempModifiers);

		const TSharedPtr<FJsonObject>* StatsJsonPtr = nullptr;
		if (BuildJson->TryGetObjectField(TEXT("stats"), StatsJsonPtr) && StatsJsonPtr && StatsJsonPtr->IsValid())
		{
			ParsedBuild.Stats = ParseStatPanel(*StatsJsonPtr);
		}
		const TSharedPtr<FJsonObject>* DerivedPreviewJsonPtr = nullptr;
		if (BuildJson->TryGetObjectField(TEXT("derived_preview"), DerivedPreviewJsonPtr) && DerivedPreviewJsonPtr && DerivedPreviewJsonPtr->IsValid())
		{
			ParsedBuild.DerivedPreview = ParseDerivedPreview(*DerivedPreviewJsonPtr);
		}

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
