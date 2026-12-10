#include "Gameplay/XunDao/Subsystems/XunDaoGachaSubsystem.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/GameInstance.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"
#include "Gameplay/XunDao/Subsystems/XunDaoEconomySubsystem.h"
#include "Gameplay/XunDao/Subsystems/XunDaoGameDataSubsystem.h"
#include "Gameplay/XunDao/Subsystems/XunDaoLoadoutSubsystem.h"

namespace
{
	constexpr double BasisPointScale = 10000.0; //万分比基准
	constexpr double MinStatRoll = 0.85; //属性随机下限系数
	constexpr double MaxStatRoll = 1.15; //属性随机上限系数
	constexpr double RarityScaleStep = 0.65; //每档稀有度的属性放大系数

	//属性种类对应的基础数值，按物品等级线性放大
	double GetBaseStatValue(EXunDaoStat Stat)
	{
		switch (Stat)
		{
		case EXunDaoStat::Attack:
			return 12.0;
		case EXunDaoStat::MaxHP:
			return 260.0;
		case EXunDaoStat::Defense:
			return 8.0;
		case EXunDaoStat::CritRate:
			return 60.0;
		case EXunDaoStat::CritDamage:
			return 300.0;
		case EXunDaoStat::Speed:
			return 3.0;
		case EXunDaoStat::EnergyRegen:
			return 150.0;
		case EXunDaoStat::DamageReduction:
			return 60.0;
		case EXunDaoStat::LifeSteal:
			return 60.0;
		case EXunDaoStat::HPRegen:
			return 40.0;
		default:
			return 0.0;
		}
	}
}

//*******************************************************************生命周期*******************************************************************//
void UXunDaoGachaSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	PityCounters.Add(EXunDaoPoolType::Equipment, 0);
	PityCounters.Add(EXunDaoPoolType::Skill, 0);
	PityCounters.Add(EXunDaoPoolType::SecretArt, 0);
	PityCounters.Add(EXunDaoPoolType::Pet, 0);
	print(Core, Display, TEXT("UXunDaoGachaSubsystem::Initialize pools=4"));
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************获取*******************************************************************//
UXunDaoGachaSubsystem* UXunDaoGachaSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UXunDaoGachaSubsystem>() : nullptr;
}
//*******************************************************************获取*******************************************************************//


//*******************************************************************池状态*******************************************************************//
bool UXunDaoGachaSubsystem::IsPoolUnlocked(EXunDaoPoolType PoolType) const
{
	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	const UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this);
	if (!GameData || !Economy)
	{
		return false;
	}
	const FXunDaoGachaPoolConfigRow* PoolRow = GameData->FindPool(PoolType);
	if (!PoolRow)
	{
		return false;
	}
	return Economy->GetMaxClearedFloor() >= PoolRow->UnlockFloor;
}

int32 UXunDaoGachaSubsystem::GetPoolUnlockFloor(EXunDaoPoolType PoolType) const
{
	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	const FXunDaoGachaPoolConfigRow* PoolRow = GameData ? GameData->FindPool(PoolType) : nullptr;
	return PoolRow ? PoolRow->UnlockFloor : 0;
}

double UXunDaoGachaSubsystem::GetPullCost(EXunDaoPoolType PoolType) const
{
	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	const FXunDaoGachaPoolConfigRow* PoolRow = GameData ? GameData->FindPool(PoolType) : nullptr;
	return PoolRow ? PoolRow->PullCost : 0.0;
}

int32 UXunDaoGachaSubsystem::GetPityCounter(EXunDaoPoolType PoolType) const
{
	const int32* FoundCounter = PityCounters.Find(PoolType);
	return FoundCounter ? *FoundCounter : 0;
}
//*******************************************************************池状态*******************************************************************//


//*******************************************************************随机*******************************************************************//
EXunDaoRarity UXunDaoGachaSubsystem::RollRarity(const FXunDaoGachaPoolConfigRow* PoolRow, EXunDaoPoolType PoolType) const
{
	TArray<double> Weights;
	if (PoolRow && PoolRow->EntryIDs.Num() > 0)
	{
		//权重直接取最高层的稀有度配置，MVP不追求数值平衡
		if (const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this))
		{
			if (const UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
			{
				const int32 DropFloor = FMath::Max(1, Economy->GetMaxClearedFloor());
				if (const FXunDaoFloorConfigRow* FloorRow = GameData->FindFloor(DropFloor))
				{
					Weights = FloorRow->RarityWeights;
				}
			}
		}
	}

	if (Weights.Num() < 4)
	{
		Weights = { 60.0, 25.0, 12.0, 3.0 };
	}

	const int32 PityCounter = GetPityCounter(PoolType);
	const int32 SoftPityStart = PoolRow ? PoolRow->SoftPityStart : 50;
	const double SoftPityBonus = PoolRow ? PoolRow->SoftPityBonusPerPull : 0.02;
	if (PityCounter >= SoftPityStart)
	{
		const double Bonus = 1.0 + (PityCounter - SoftPityStart + 1) * SoftPityBonus;
		Weights[2] *= Bonus;
		Weights[3] *= Bonus;
	}

	//兜底钳制：负权重按0处理并保持总和为正
	for (double& Weight : Weights)
	{
		Weight = FMath::Max(0.0, Weight);
	}
	const double TotalWeight = Weights[0] + Weights[1] + Weights[2] + Weights[3];
	if (TotalWeight <= 0.0)
	{
		return EXunDaoRarity::Common;
	}

	double Roll = FMath::FRandRange(0.0, TotalWeight);
	for (int32 RarityIndex = 0; RarityIndex < Weights.Num(); ++RarityIndex)
	{
		Roll -= Weights[RarityIndex];
		if (Roll <= 0.0)
		{
			return static_cast<EXunDaoRarity>(RarityIndex);
		}
	}
	return EXunDaoRarity::Legendary;
}

FName UXunDaoGachaSubsystem::PickRandomEntry(const FXunDaoGachaPoolConfigRow* PoolRow) const
{
	if (!PoolRow || PoolRow->EntryIDs.IsEmpty())
	{
		return NAME_None;
	}
	const int32 PickIndex = FMath::RandRange(0, PoolRow->EntryIDs.Num() - 1);
	return PoolRow->EntryIDs[PickIndex];
}
//*******************************************************************随机*******************************************************************//


//*******************************************************************生成*******************************************************************//
FXunDaoGachaResult UXunDaoGachaSubsystem::RollEquipment(const FXunDaoGachaPoolConfigRow* PoolRow)
{
	FXunDaoGachaResult Result;
	Result.PoolType = EXunDaoPoolType::Equipment;

	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	const UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this);
	const UXunDaoLoadoutSubsystem* Loadout = UXunDaoLoadoutSubsystem::Get(this);
	if (!GameData || !Loadout)
	{
		return Result;
	}

	const FName EquipBaseID = PickRandomEntry(PoolRow);
	const FXunDaoEquipmentBaseRow* BaseRow = EquipBaseID.IsNone() ? nullptr : GameData->FindEquipmentBase(EquipBaseID);
	if (!BaseRow)
	{
		print(Core, Warning, TEXT("UXunDaoGachaSubsystem::RollEquipment missing base row=%s"), *EquipBaseID.ToString());
		return Result;
	}

	//物品等级跟随最高通关层的掉落等级
	int32 ItemLevel = 1;
	if (Economy)
	{
		if (const FXunDaoFloorConfigRow* FloorRow = GameData->FindFloor(FMath::Max(1, Economy->GetMaxClearedFloor())))
		{
			ItemLevel = FMath::Max(1, FloorRow->DropItemLevel);
		}
	}

	const EXunDaoRarity Rarity = RollRarity(PoolRow, EXunDaoPoolType::Equipment);
	FXunDaoEquipmentInstance EquipmentInstance;
	EquipmentInstance.EquipID = EquipBaseID;
	EquipmentInstance.DisplayName = BaseRow->DisplayName;
	EquipmentInstance.Slot = BaseRow->Slot;
	EquipmentInstance.Rarity = Rarity;
	EquipmentInstance.ItemLevel = ItemLevel;

	const int32 StatRollCount = FMath::Max(1, BaseRow->StatRollCount);
	const double RarityScale = 1.0 + static_cast<int32>(Rarity) * RarityScaleStep;
	for (int32 RollIndex = 0; RollIndex < StatRollCount; ++RollIndex)
	{
		const TArray<EXunDaoStat>& StatPool = BaseRow->StatPool;
		if (StatPool.IsEmpty())
		{
			break;
		}
		const EXunDaoStat Stat = StatPool[FMath::RandRange(0, StatPool.Num() - 1)];
		const double RollFactor = FMath::FRandRange(MinStatRoll, MaxStatRoll);

		FXunDaoStatValue StatValue;
		StatValue.Stat = Stat;
		StatValue.Value = FMath::RoundToDouble(GetBaseStatValue(Stat) * ItemLevel * RarityScale * RollFactor);
		EquipmentInstance.Stats.Add(StatValue);
	}

	Result.ItemID = EquipBaseID;
	Result.DisplayName = BaseRow->DisplayName;
	Result.Rarity = Rarity;
	Result.ItemLevel = ItemLevel;
	Result.Equipment = EquipmentInstance;

	//抽取结算直接改写配装编辑态，绝不作用于正在进行的战斗
	FXunDaoEquipmentInstance OldEquipment;
	const EXunDaoEquipAction Action = const_cast<UXunDaoLoadoutSubsystem*>(Loadout)->EvaluateEquipment(EquipmentInstance, OldEquipment);
	const double DismantleRefund = PoolRow ? PoolRow->PullCost * PoolRow->DismantleReturnRate : 0.0;
	switch (Action)
	{
	case EXunDaoEquipAction::EmptySlotEquipped:
		Result.ResolveMessage = TEXT("已自动穿戴");
		break;
	case EXunDaoEquipAction::AutoEquipped:
		Result.SpiritLightRefund = DismantleRefund;
		Result.ResolveMessage = FString::Printf(TEXT("已自动替换（旧件分解 +%.0f 灵光）"), DismantleRefund);
		break;
	case EXunDaoEquipAction::AutoDiscarded:
		Result.SpiritLightRefund = DismantleRefund;
		Result.ResolveMessage = FString::Printf(TEXT("已自动分解（+%.0f 灵光）"), DismantleRefund);
		break;
	case EXunDaoEquipAction::NeedDecision:
	default:
		Result.bWaitingEquipDecision = true;
		Result.ResolveMessage = TEXT("等待选择替换或放弃");
		break;
	}

	if (Result.SpiritLightRefund > 0.0)
	{
		if (UXunDaoEconomySubsystem* MutableEconomy = UXunDaoEconomySubsystem::Get(this))
		{
			MutableEconomy->AddSpiritLight(Result.SpiritLightRefund);
		}
	}
	return Result;
}

FXunDaoGachaResult UXunDaoGachaSubsystem::RollSkill(const FXunDaoGachaPoolConfigRow* PoolRow)
{
	FXunDaoGachaResult Result;
	Result.PoolType = EXunDaoPoolType::Skill;

	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	UXunDaoLoadoutSubsystem* Loadout = UXunDaoLoadoutSubsystem::Get(this);
	if (!GameData || !Loadout)
	{
		return Result;
	}

	const FName SkillID = PickRandomEntry(PoolRow);
	const FSkillConfigRow* SkillRow = SkillID.IsNone() ? nullptr : GameData->FindSkill(SkillID);
	if (!SkillRow)
	{
		return Result;
	}

	Result.ItemID = SkillID;
	Result.DisplayName = FText::FromString(SkillRow->DisplayName);
	Result.Rarity = RollRarity(PoolRow, EXunDaoPoolType::Skill);

	bool bNewUnlock = false;
	int32 StarAfter = 0;
	const bool bStarUpSucceeded = Loadout->UnlockOrStarUpSkill(SkillID, SkillRow->MaxStar, StarAfter, bNewUnlock);
	Result.bNewUnlock = bNewUnlock;
	Result.StarAfter = StarAfter;
	if (bNewUnlock)
	{
		Result.ResolveMessage = TEXT("首次解锁");
	}
	else if (bStarUpSucceeded)
	{
		Result.bStarUp = true;
		Result.ResolveMessage = FString::Printf(TEXT("升星至 %d 星"), StarAfter);
	}
	else
	{
		const double Refund = PoolRow ? PoolRow->PullCost * PoolRow->DismantleReturnRate : 0.0;
		Result.SpiritLightRefund = Refund;
		Result.ResolveMessage = FString::Printf(TEXT("已满星，转为 %.0f 灵光"), Refund);
		if (UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
		{
			Economy->AddSpiritLight(Refund);
		}
	}
	return Result;
}

FXunDaoGachaResult UXunDaoGachaSubsystem::RollSecretArt(const FXunDaoGachaPoolConfigRow* PoolRow)
{
	FXunDaoGachaResult Result;
	Result.PoolType = EXunDaoPoolType::SecretArt;

	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	UXunDaoLoadoutSubsystem* Loadout = UXunDaoLoadoutSubsystem::Get(this);
	if (!GameData || !Loadout)
	{
		return Result;
	}

	const FName ArtID = PickRandomEntry(PoolRow);
	const FOccultismConfigRow* ArtRow = ArtID.IsNone() ? nullptr : GameData->FindSecretArt(ArtID);
	if (!ArtRow)
	{
		return Result;
	}

	Result.ItemID = ArtID;
	Result.DisplayName = FText::FromString(ArtRow->DisplayName);
	Result.Rarity = RollRarity(PoolRow, EXunDaoPoolType::SecretArt);

	bool bNewUnlock = false;
	int32 StarAfter = 0;
	const bool bStarUpSucceeded = Loadout->UnlockOrStarUpSecretArt(ArtID, ArtRow->MaxStar, StarAfter, bNewUnlock);
	Result.bNewUnlock = bNewUnlock;
	Result.StarAfter = StarAfter;
	if (bNewUnlock)
	{
		Result.ResolveMessage = TEXT("首次解锁");
	}
	else if (bStarUpSucceeded)
	{
		Result.bStarUp = true;
		Result.ResolveMessage = FString::Printf(TEXT("升星至 %d 星"), StarAfter);
	}
	else
	{
		const double Refund = PoolRow ? PoolRow->PullCost * PoolRow->DismantleReturnRate : 0.0;
		Result.SpiritLightRefund = Refund;
		Result.ResolveMessage = FString::Printf(TEXT("已满星，转为 %.0f 灵光"), Refund);
		if (UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
		{
			Economy->AddSpiritLight(Refund);
		}
	}
	return Result;
}

FXunDaoGachaResult UXunDaoGachaSubsystem::RollPet(const FXunDaoGachaPoolConfigRow* PoolRow)
{
	FXunDaoGachaResult Result;
	Result.PoolType = EXunDaoPoolType::Pet;

	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	UXunDaoLoadoutSubsystem* Loadout = UXunDaoLoadoutSubsystem::Get(this);
	if (!GameData || !Loadout)
	{
		return Result;
	}

	const FName PetID = PickRandomEntry(PoolRow);
	const FPetConfigRow* PetRow = PetID.IsNone() ? nullptr : GameData->FindPet(PetID);
	if (!PetRow)
	{
		return Result;
	}

	Result.ItemID = PetID;
	Result.DisplayName = FText::FromString(PetRow->DisplayName);
	Result.Rarity = RollRarity(PoolRow, EXunDaoPoolType::Pet);

	bool bNewUnlock = false;
	const bool bUnlocked = Loadout->UnlockPet(PetID, bNewUnlock);
	Result.bNewUnlock = bNewUnlock;
	if (bUnlocked && bNewUnlock)
	{
		Result.StarAfter = 1;
		Result.ResolveMessage = TEXT("灵宠已解锁");
	}
	else
	{
		//MVP阶段重复抽到的灵宠直接转为灵光
		const double Refund = PoolRow ? PoolRow->PullCost * PoolRow->DismantleReturnRate : 0.0;
		Result.SpiritLightRefund = Refund;
		Result.ResolveMessage = FString::Printf(TEXT("重复灵宠，转为 %.0f 灵光"), Refund);
		if (UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
		{
			Economy->AddSpiritLight(Refund);
		}
	}
	return Result;
}
//*******************************************************************生成*******************************************************************//


//*******************************************************************抽取*******************************************************************//
bool UXunDaoGachaSubsystem::Pull(EXunDaoPoolType PoolType, int32 Count)
{
	if (Count <= 0)
	{
		return false;
	}
	if (!IsPoolUnlocked(PoolType))
	{
		print(Core, Warning, TEXT("UXunDaoGachaSubsystem::Pull pool locked type=%d"), static_cast<int32>(PoolType));
		return false;
	}
	if (IsSequenceRunning())
	{
		print(Core, Warning, TEXT("UXunDaoGachaSubsystem::Pull previous sequence still running"));
		return false;
	}

	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this);
	const FXunDaoGachaPoolConfigRow* PoolRow = GameData ? GameData->FindPool(PoolType) : nullptr;
	if (!PoolRow || !Economy)
	{
		return false;
	}

	const double TotalCost = PoolRow->PullCost * Count;
	if (!Economy->TrySpendSpiritLight(TotalCost))
	{
		print(Core, Warning, TEXT("UXunDaoGachaSubsystem::Pull not enough spirit light need=%.0f"), TotalCost);
		return false;
	}

	ResetSequenceState();
	PendingResults.Reserve(Count);
	for (int32 PullIndex = 0; PullIndex < Count; ++PullIndex)
	{
		FXunDaoGachaResult Result;
		switch (PoolType)
		{
		case EXunDaoPoolType::Equipment:
			Result = RollEquipment(PoolRow);
			break;
		case EXunDaoPoolType::Skill:
			Result = RollSkill(PoolRow);
			break;
		case EXunDaoPoolType::SecretArt:
			Result = RollSecretArt(PoolRow);
			break;
		case EXunDaoPoolType::Pet:
			Result = RollPet(PoolRow);
			break;
		default:
			break;
		}

		//软保底：出高稀有度后计数归零
		int32& PityCounter = PityCounters.FindOrAdd(PoolType);
		if (Result.Rarity >= EXunDaoRarity::Epic)
		{
			PityCounter = 0;
		}
		else
		{
			++PityCounter;
		}

		PendingResults.Add(Result);
	}

	PresentNextResult();
	return true;
}

void UXunDaoGachaSubsystem::PresentNextResult()
{
	if (bWaitingEquipDecision)
	{
		return;
	}
	if (!PendingResults.IsValidIndex(PresentedIndex))
	{
		OnGachaSequenceFinished.Broadcast();
		ResetSequenceState();
		return;
	}

	const FXunDaoGachaResult& CurrentResult = PendingResults[PresentedIndex];
	++PresentedIndex;
	OnGachaItemPresented.Broadcast(CurrentResult);

	if (CurrentResult.bWaitingEquipDecision)
	{
		bWaitingEquipDecision = true;
		if (const UXunDaoLoadoutSubsystem* Loadout = UXunDaoLoadoutSubsystem::Get(this))
		{
			PendingOldEquipment = Loadout->GetPendingOldEquip();
		}
		OnEquipDecisionRequired.Broadcast(CurrentResult.Equipment, PendingOldEquipment);
		return;
	}

	if (!IsSequenceRunning())
	{
		OnGachaSequenceFinished.Broadcast();
		ResetSequenceState();
	}
}

void UXunDaoGachaSubsystem::ResolveEquipDecision(bool bReplaceWithNew)
{
	if (!bWaitingEquipDecision)
	{
		return;
	}
	bWaitingEquipDecision = false;

	UXunDaoLoadoutSubsystem* Loadout = UXunDaoLoadoutSubsystem::Get(this);
	UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this);
	if (Loadout)
	{
		Loadout->CommitEquipDecision(bReplaceWithNew);
	}

	if (Economy)
	{
		const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
		const FXunDaoGachaPoolConfigRow* PoolRow = GameData ? GameData->FindPool(EXunDaoPoolType::Equipment) : nullptr;
		if (PoolRow)
		{
			Economy->AddSpiritLight(PoolRow->PullCost * PoolRow->DismantleReturnRate);
		}
	}

	PresentNextResult();
}

void UXunDaoGachaSubsystem::ResetSequenceState()
{
	PendingResults.Reset();
	PresentedIndex = 0;
	bWaitingEquipDecision = false;
	PendingOldEquipment = FXunDaoEquipmentInstance();
}
//*******************************************************************抽取*******************************************************************//
