#include "Gameplay/Battle/CleanSoftTissueScenarioBattle.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Network/CleanSoftTissueNetworkSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Gameplay/Battle/CleanSoftTissueBattlePlaybackComponent.h"
#include "Gameplay/Battle/CleanSoftTissueBattleReplayTypes.h"
#include "Gameplay/Battle/CleanSoftTissueBattleStageComponent.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	const FName BattleHudUIKey(TEXT("hud")); //战斗HUD在UIList中的主键
	const TCHAR* SimulatePath = TEXT("/api/debug/simulate"); //演武测试模拟端点路径
	constexpr int32 SimulateProtocolVersion = 1; //模拟端点协议版本

	//把面板属性序列化为服务端属性对象
	TSharedRef<FJsonObject> BuildAttributeJson(const FBattleAttributeValues& Attributes)
	{
		TSharedRef<FJsonObject> AttributeJson = MakeShared<FJsonObject>();
		AttributeJson->SetNumberField(TEXT("attack"), Attributes.Attack);
		AttributeJson->SetNumberField(TEXT("defense"), Attributes.Defense);
		AttributeJson->SetNumberField(TEXT("max_hp"), Attributes.MaxHp);
		AttributeJson->SetNumberField(TEXT("speed"), Attributes.Speed);
		AttributeJson->SetNumberField(TEXT("max_energy"), Attributes.MaxEnergy);
		AttributeJson->SetNumberField(TEXT("crit"), Attributes.Crit);
		AttributeJson->SetNumberField(TEXT("combo"), Attributes.Combo);
		AttributeJson->SetNumberField(TEXT("dodge"), Attributes.Dodge);
		AttributeJson->SetNumberField(TEXT("counter"), Attributes.Counter);
		AttributeJson->SetNumberField(TEXT("stun"), Attributes.Stun);
		AttributeJson->SetNumberField(TEXT("life_steal"), Attributes.LifeSteal);
		AttributeJson->SetNumberField(TEXT("anti_crit"), Attributes.AntiCrit);
		AttributeJson->SetNumberField(TEXT("anti_combo"), Attributes.AntiCombo);
		AttributeJson->SetNumberField(TEXT("anti_dodge"), Attributes.AntiDodge);
		AttributeJson->SetNumberField(TEXT("anti_counter"), Attributes.AntiCounter);
		AttributeJson->SetNumberField(TEXT("anti_stun"), Attributes.AntiStun);
		AttributeJson->SetNumberField(TEXT("anti_life_steal"), Attributes.AntiLifeSteal);
		AttributeJson->SetNumberField(TEXT("crit_damage_bonus"), Attributes.CritDamageBonus);
		AttributeJson->SetNumberField(TEXT("crit_damage_reduction"), Attributes.CritDamageReduction);
		AttributeJson->SetNumberField(TEXT("final_bonus"), Attributes.FinalBonus);
		AttributeJson->SetNumberField(TEXT("final_reduction"), Attributes.FinalReduction);
		AttributeJson->SetNumberField(TEXT("pet_damage_bonus"), Attributes.PetDamageBonus);
		AttributeJson->SetNumberField(TEXT("pet_damage_reduction"), Attributes.PetDamageReduction);
		AttributeJson->SetNumberField(TEXT("heal_bonus"), Attributes.HealBonus);
		return AttributeJson;
	}

	//把单个参战单位序列化为服务端单位对象
	TSharedRef<FJsonObject> BuildUnitJson(const FGameplayTag& UnitTag, const FBattleUnitData& UnitData)
	{
		TSharedRef<FJsonObject> UnitJson = MakeShared<FJsonObject>();
		UnitJson->SetStringField(TEXT("unit_tag"), UnitTag.ToString());
		UnitJson->SetStringField(TEXT("display_name"), UnitData.UnitName.ToString());
		UnitJson->SetStringField(TEXT("spine_tag"), UnitData.SpineTag.ToString());
		UnitJson->SetNumberField(TEXT("visual_scale"), UnitData.VisualScale);
		UnitJson->SetObjectField(TEXT("attributes"), BuildAttributeJson(UnitData.Attributes));

		TArray<TSharedPtr<FJsonValue>> SkillTagValues;
		SkillTagValues.Reserve(UnitData.BattleSkillTags.Num());
		for (const FGameplayTag& SkillTag : UnitData.BattleSkillTags)
		{
			SkillTagValues.Add(MakeShared<FJsonValueString>(SkillTag.ToString()));
		}
		UnitJson->SetArrayField(TEXT("skill_tags"), SkillTagValues);
		return UnitJson;
	}
}

//*******************************************************************生命周期*******************************************************************//
//构造战斗玩法入口，舞台组件与战报播放器
ACleanSoftTissueScenarioBattle::ACleanSoftTissueScenarioBattle()
{
	BattleStageComponent = CreateDefaultSubobject<UCleanSoftTissueBattleStageComponent>(TEXT("BattleStageComponent"));
	BattlePlaybackComponent = CreateDefaultSubobject<UCleanSoftTissueBattlePlaybackComponent>(TEXT("BattlePlaybackComponent"));
	if (BattlePlaybackComponent)
	{
		BattlePlaybackComponent->SetStageComponent(BattleStageComponent);
	}
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

//进入战斗玩法
void ACleanSoftTissueScenarioBattle::OnEnter()
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnEnter Begin"));
	Super::OnEnter();
	if (BattleStageComponent)
	{
		//确保2D正交舞台相机就绪并锁定视角
		BattleStageComponent->InitializeStage();
	}
	if (BattlePlaybackComponent)
	{
		BattlePlaybackComponent->OnPlaybackFinished.RemoveAll(this);
		BattlePlaybackComponent->OnPlaybackFinished.AddDynamic(this, &ACleanSoftTissueScenarioBattle::ReceiveBattleResult);
	}
	if (UWorld* World = GetWorld(); World && World->GetGameInstance())
	{
		ShowUI(BattleHudUIKey);
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnEnter End"));
}

//Tick
void ACleanSoftTissueScenarioBattle::OnTick(float DeltaSeconds)
{
	Super::OnTick(DeltaSeconds);
}

//退出战斗玩法
void ACleanSoftTissueScenarioBattle::OnExit(const FString& AbortedReason)
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnExit Begin"));
	HideUI(BattleHudUIKey);
	if (BattlePlaybackComponent)
	{
		BattlePlaybackComponent->OnPlaybackFinished.RemoveAll(this);
		BattlePlaybackComponent->StopPlayback();
	}
	if (BattleStageComponent)
	{
		BattleStageComponent->ClearStage();
	}
	Super::OnExit(AbortedReason);
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnExit End"));
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************战斗流程*******************************************************************//
//向服务端请求权威战报并开始演出
void ACleanSoftTissueScenarioBattle::BeginBattle()
{
	if (!BattleStageComponent || !BattlePlaybackComponent)
	{
		print(Scenario, Error, TEXT("ACleanSoftTissueScenarioBattle::BeginBattle stage or playback component missing"));
		return;
	}

	BattlePlaybackComponent->StopPlayback();
	BattleStageComponent->ClearStage();

	UGameInstance* GameInstance = GetGameInstance();
	UCleanSoftTissueNetworkSubsystem* NetworkSubsystem =
		GameInstance ? GameInstance->GetSubsystem<UCleanSoftTissueNetworkSubsystem>() : nullptr;
	if (!NetworkSubsystem)
	{
		BattlePlaybackComponent->NotifyPlaybackFailed(TEXT("network subsystem is not available"));
		return;
	}

	FCleanSoftTissueNetworkJsonResponse ResponseDelegate;
	ResponseDelegate.BindUFunction(this, FName(TEXT("HandleSimulateResponse")));
	NetworkSubsystem->PostJson(SimulatePath, BuildSimulateRequestBody(), ResponseDelegate);
}

//中止当前演出
void ACleanSoftTissueScenarioBattle::FinishBattle(const FString& AbortedReason)
{
	if (BattlePlaybackComponent)
	{
		BattlePlaybackComponent->StopPlayback();
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::FinishBattle stopped reason=%s"), *AbortedReason);
}

//获取舞台组件
UCleanSoftTissueBattleStageComponent* ACleanSoftTissueScenarioBattle::GetBattleStageComponent() const
{
	return BattleStageComponent;
}

//获取战报播放器
UCleanSoftTissueBattlePlaybackComponent* ACleanSoftTissueScenarioBattle::GetBattlePlaybackComponent() const
{
	return BattlePlaybackComponent;
}
//*******************************************************************战斗流程*******************************************************************//


//*******************************************************************数据传输*******************************************************************//
//写入待开战输入
void ACleanSoftTissueScenarioBattle::SetStartBattleData(const FStartBattleData& InStartBattleData)
{
	PendingStartBattleData = InStartBattleData;
}

//读取待开战输入
const FStartBattleData& ACleanSoftTissueScenarioBattle::GetStartBattleData() const
{
	return PendingStartBattleData;
}

//清空待开战输入并写入回合上限
void ACleanSoftTissueScenarioBattle::ClearPendingStartBattleData(int32 InRoundCap)
{
	PendingStartBattleData = FStartBattleData();
	PendingStartBattleData.RoundCap = FMath::Clamp(InRoundCap, 1, CleanSoftTissueBattleRule::MaxRoundLimit);
}

//按阵营与单位标签名向待开战输入写入单个单位配置，规避Lua动态操作TMap<FGameplayTag,...>触发反射哈希断言
bool ACleanSoftTissueScenarioBattle::SetPendingBattleUnit(EBattleTeam BattleTeam, FName UnitTagName, const FBattleUnitData& InUnitData)
{
	if (BattleTeam == EBattleTeam::Invalid || UnitTagName.IsNone())
	{
		print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioBattle::SetPendingBattleUnit invalid team or tag"));
		return false;
	}

	const FGameplayTag UnitTag = FGameplayTag::RequestGameplayTag(UnitTagName, false);
	if (!UnitTag.IsValid())
	{
		print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioBattle::SetPendingBattleUnit unregistered unit tag=%s"), *UnitTagName.ToString());
		return false;
	}

	FBattleUnitData NormalizedData = InUnitData;
	if (NormalizedData.SpineTag.IsValid())
	{
		const FGameplayTag RegisteredSpineTag = FGameplayTag::RequestGameplayTag(NormalizedData.SpineTag.GetTagName(), false);
		if (RegisteredSpineTag.IsValid())
		{
			NormalizedData.SpineTag = RegisteredSpineTag;
		}
	}
	TArray<FGameplayTag> DeduplicatedSkills;
	DeduplicatedSkills.Reserve(NormalizedData.BattleSkillTags.Num());
	for (const FGameplayTag& SkillTag : NormalizedData.BattleSkillTags)
	{
		if (!SkillTag.IsValid())
		{
			continue;
		}
		const FGameplayTag RegisteredSkillTag = FGameplayTag::RequestGameplayTag(SkillTag.GetTagName(), false);
		const FGameplayTag EffectiveTag = RegisteredSkillTag.IsValid() ? RegisteredSkillTag : SkillTag;
		DeduplicatedSkills.AddUnique(EffectiveTag);
	}
	NormalizedData.BattleSkillTags = MoveTemp(DeduplicatedSkills);

	FBattleTeamData& TeamData = PendingStartBattleData.TeamDatas.FindOrAdd(BattleTeam);
	TeamData.Units.Add(UnitTag, NormalizedData);
	return true;
}

//按阵营与单位标签名读取待开战单位配置
bool ACleanSoftTissueScenarioBattle::GetPendingBattleUnit(EBattleTeam BattleTeam, FName UnitTagName, FBattleUnitData& OutUnitData) const
{
	OutUnitData = FBattleUnitData();
	if (BattleTeam == EBattleTeam::Invalid || UnitTagName.IsNone())
	{
		return false;
	}

	const FGameplayTag UnitTag = FGameplayTag::RequestGameplayTag(UnitTagName, false);
	const FBattleTeamData* TeamData = PendingStartBattleData.TeamDatas.Find(BattleTeam);
	if (!UnitTag.IsValid() || !TeamData)
	{
		return false;
	}

	if (const FBattleUnitData* FoundUnit = TeamData->Units.Find(UnitTag))
	{
		OutUnitData = *FoundUnit;
		return true;
	}
	return false;
}

//获取战斗输入
void ACleanSoftTissueScenarioBattle::AcquireStartData(FStartBattleData& StartBattleData)
{
	StartBattleData = PendingStartBattleData;
}

//接收播放完成后的战斗结算
void ACleanSoftTissueScenarioBattle::ReceiveBattleResult(const FBattleResult& InResult)
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::ReceiveBattleResult reason=%d winner=%d round=%d"),
		static_cast<int32>(InResult.Reason), static_cast<int32>(InResult.Winner), InResult.EndRound);
}
//*******************************************************************数据传输*******************************************************************//


//*******************************************************************网络请求*******************************************************************//
//把待开战输入序列化为模拟端点请求体
FString ACleanSoftTissueScenarioBattle::BuildSimulateRequestBody() const
{
	int32 RoundCap = PendingStartBattleData.RoundCap;
	if (RoundCap <= 0 || RoundCap > CleanSoftTissueBattleRule::MaxRoundLimit)
	{
		print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioBattle::BuildSimulateRequestBody invalid roundCap=%d fallback to limit"), RoundCap);
		RoundCap = CleanSoftTissueBattleRule::MaxRoundLimit;
	}

	TSharedRef<FJsonObject> RootJson = MakeShared<FJsonObject>();
	RootJson->SetNumberField(TEXT("protocol_version"), SimulateProtocolVersion);
	RootJson->SetNumberField(TEXT("seed"), 0);
	RootJson->SetNumberField(TEXT("round_cap"), RoundCap);

	TSharedRef<FJsonObject> TeamsJson = MakeShared<FJsonObject>();
	for (EBattleTeam BattleTeam : { EBattleTeam::Myself, EBattleTeam::Enemy })
	{
		TArray<TSharedPtr<FJsonValue>> UnitValues;
		if (const FBattleTeamData* TeamData = PendingStartBattleData.TeamDatas.Find(BattleTeam))
		{
			UnitValues.Reserve(TeamData->Units.Num());
			for (const TPair<FGameplayTag, FBattleUnitData>& UnitEntry : TeamData->Units)
			{
				UnitValues.Add(MakeShared<FJsonValueObject>(BuildUnitJson(UnitEntry.Key, UnitEntry.Value)));
			}
		}
		TeamsJson->SetArrayField(BattleTeam == EBattleTeam::Myself ? TEXT("Myself") : TEXT("Enemy"), UnitValues);
	}
	RootJson->SetObjectField(TEXT("teams"), TeamsJson);

	FString RequestBody;
	const TSharedRef<TJsonWriter<>> JsonWriter = TJsonWriterFactory<>::Create(&RequestBody);
	FJsonSerializer::Serialize(RootJson, JsonWriter);
	return RequestBody;
}

//承接模拟端点响应并驱动演出
void ACleanSoftTissueScenarioBattle::HandleSimulateResponse(ECleanSoftTissueNetworkResult Result, int32 StatusCode, const FString& ResponseBody)
{
	if (!BattleStageComponent || !BattlePlaybackComponent)
	{
		return;
	}

	if (Result != ECleanSoftTissueNetworkResult::Success)
	{
		BattlePlaybackComponent->NotifyPlaybackFailed(FString::Printf(TEXT("simulate request failed result=%d status=%d"),
			static_cast<int32>(Result), StatusCode));
		return;
	}

	FBattleReplayPacket Packet;
	FString ParseError;
	if (!CleanSoftTissueBattleReplayParser::ParsePacket(ResponseBody, Packet, ParseError))
	{
		BattlePlaybackComponent->NotifyPlaybackFailed(ParseError);
		return;
	}

	if (!BattleStageComponent->BuildStageFromPacket(Packet))
	{
		BattlePlaybackComponent->NotifyPlaybackFailed(TEXT("stage build failed"));
		return;
	}

	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::HandleSimulateResponse battleId=%s steps=%d seed=%lld"),
		*Packet.BattleID, Packet.Steps.Num(), Packet.Seed);
	BattlePlaybackComponent->PlayReplay(Packet);
}
//*******************************************************************网络请求*******************************************************************//
