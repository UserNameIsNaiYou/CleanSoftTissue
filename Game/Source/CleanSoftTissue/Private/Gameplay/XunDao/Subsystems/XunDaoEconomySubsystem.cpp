#include "Gameplay/XunDao/Subsystems/XunDaoEconomySubsystem.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/GameInstance.h"
#include "Gameplay/XunDao/Subsystems/XunDaoGameDataSubsystem.h"

namespace
{
	constexpr double SpiritTickerInterval = 0.5; //在线灵光入账间隔
	constexpr int32 InitialOfflinePullCount = 100; //初始化模拟的抽数
	constexpr double DefaultPullCost = 100.0; //取不到池配置时的单抽兜底价
}

//*******************************************************************生命周期*******************************************************************//
void UXunDaoEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	CurrentFloor = 1;
	MaxClearedFloor = 0;
	SpiritLight = 0.0;

	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UXunDaoEconomySubsystem::TickOnlineSpirit),
		static_cast<float>(SpiritTickerInterval));

	GenerateDebugOfflineMail(3600.0, InitialOfflinePullCount);
	print(Core, Display, TEXT("UXunDaoEconomySubsystem::Initialize spirit=%.1f floor=%d"), SpiritLight, CurrentFloor);
}

void UXunDaoEconomySubsystem::Deinitialize()
{
	if (TickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		TickerHandle.Reset();
	}
	Super::Deinitialize();
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************获取*******************************************************************//
UXunDaoEconomySubsystem* UXunDaoEconomySubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UXunDaoEconomySubsystem>() : nullptr;
}
//*******************************************************************获取*******************************************************************//


//*******************************************************************灵光*******************************************************************//
void UXunDaoEconomySubsystem::AddSpiritLight(double Amount)
{
	if (Amount <= 0.0)
	{
		return;
	}
	SpiritLight += Amount;
	OnSpiritLightChanged.Broadcast(SpiritLight);
}

bool UXunDaoEconomySubsystem::TrySpendSpiritLight(double Amount)
{
	if (Amount < 0.0 || SpiritLight + KINDA_SMALL_NUMBER < Amount)
	{
		return false;
	}
	SpiritLight = FMath::Max(0.0, SpiritLight - Amount);
	OnSpiritLightChanged.Broadcast(SpiritLight);
	return true;
}

double UXunDaoEconomySubsystem::GetOnlineSpiritPerSecond() const
{
	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	if (!GameData)
	{
		return 0.0;
	}
	const int32 ProductionFloor = FMath::Max(1, MaxClearedFloor);
	const FXunDaoFloorConfigRow* FloorRow = GameData->FindFloor(ProductionFloor);
	return FloorRow ? FloorRow->OnlineSpiritPerSec : 0.0;
}
//*******************************************************************灵光*******************************************************************//


//*******************************************************************层数*******************************************************************//
void UXunDaoEconomySubsystem::SetCurrentFloor(int32 Floor)
{
	CurrentFloor = FMath::Max(1, Floor);
	OnFloorChanged.Broadcast(CurrentFloor, MaxClearedFloor);
}

void UXunDaoEconomySubsystem::NotifyFloorCleared(int32 Floor)
{
	const int32 ClearedFloor = FMath::Max(1, Floor);
	bool bNewRecord = false;
	if (ClearedFloor > MaxClearedFloor)
	{
		MaxClearedFloor = ClearedFloor;
		bNewRecord = true;
	}

	if (bNewRecord)
	{
		if (const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this))
		{
			if (const FXunDaoFloorConfigRow* FloorRow = GameData->FindFloor(ClearedFloor))
			{
				AddSpiritLight(FloorRow->FirstClearSpiritBonus);
			}
		}
	}

	CurrentFloor = ClearedFloor + 1;
	OnFloorChanged.Broadcast(CurrentFloor, MaxClearedFloor);
	print(Core, Display, TEXT("UXunDaoEconomySubsystem::NotifyFloorCleared floor=%d maxCleared=%d newRecord=%d"),
		CurrentFloor, MaxClearedFloor, bNewRecord ? 1 : 0);
}
//*******************************************************************层数*******************************************************************//


//*******************************************************************挂机产出*******************************************************************//
bool UXunDaoEconomySubsystem::TickOnlineSpirit(float DeltaSeconds)
{
	const double SpiritPerSecond = GetOnlineSpiritPerSecond();
	if (SpiritPerSecond <= 0.0)
	{
		return true;
	}
	TickerAccumulator += SpiritPerSecond * DeltaSeconds;
	if (TickerAccumulator >= 1.0)
	{
		const double Pending = FMath::FloorToDouble(TickerAccumulator);
		TickerAccumulator -= Pending;
		AddSpiritLight(Pending);
	}
	return true;
}
//*******************************************************************挂机产出*******************************************************************//


//*******************************************************************离线邮件*******************************************************************//
FXunDaoOfflineMail UXunDaoEconomySubsystem::GetOfflineMailAt(int32 Index) const
{
	return OfflineMails.IsValidIndex(Index) ? OfflineMails[Index] : FXunDaoOfflineMail();
}

bool UXunDaoEconomySubsystem::ClaimOfflineMail(FName MailID)
{
	for (FXunDaoOfflineMail& Mail : OfflineMails)
	{
		if (Mail.MailID == MailID && !Mail.bClaimed)
		{
			Mail.bClaimed = true;
			AddSpiritLight(Mail.SpiritLightReward);
			OnOfflineMailsUpdated.Broadcast();
			return true;
		}
	}
	return false;
}

FName UXunDaoEconomySubsystem::GenerateDebugOfflineMail(double OfflineSeconds, int32 PullCount)
{
	double PullCost = DefaultPullCost;
	if (const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this))
	{
		if (const FXunDaoGachaPoolConfigRow* PoolRow = GameData->FindPool(EXunDaoPoolType::Equipment))
		{
			PullCost = PoolRow->PullCost;
		}
	}

	FXunDaoOfflineMail Mail;
	Mail.MailID = FName(*FString::Printf(TEXT("OfflineMail_%d"), NextMailIndex++));
	Mail.OfflineSeconds = FMath::Max(0.0, OfflineSeconds);
	Mail.SpiritLightReward = FMath::Max(0.0, static_cast<double>(PullCount)) * PullCost;
	Mail.bClaimed = false;
	Mail.GameplayTips.Add(TEXT("离线期间不推图，只结算灵光。"));
	Mail.GameplayTips.Add(TEXT("后续玩法扩展提示在此预留。"));

	OfflineMails.Add(Mail);
	OnOfflineMailsUpdated.Broadcast();
	return Mail.MailID;
}
//*******************************************************************离线邮件*******************************************************************//
