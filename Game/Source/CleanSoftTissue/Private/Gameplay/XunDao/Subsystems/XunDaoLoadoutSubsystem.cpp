#include "Gameplay/XunDao/Subsystems/XunDaoLoadoutSubsystem.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/GameInstance.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"
#include "Gameplay/XunDao/Subsystems/XunDaoGameDataSubsystem.h"

namespace
{
	constexpr int32 EquipmentSlotCount = 12; //装备部位数量
	constexpr int32 SecretArtSlotCount = 3; //秘法槽位数量
	constexpr double StarScalePerStepBps = 10000.0; //星级倍率的万分比基准
}

//*******************************************************************生命周期*******************************************************************//
void UXunDaoLoadoutSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Equipment.SetNum(EquipmentSlotCount);
	SecretArts.SetNum(SecretArtSlotCount);

	//默认参与自动装配比较的属性：攻击、生命与防御
	SelectedFilterStats = { EXunDaoStat::Attack, EXunDaoStat::MaxHP, EXunDaoStat::Defense };
	print(Core, Display, TEXT("UXunDaoLoadoutSubsystem::Initialize equipmentSlots=%d secretArtSlots=%d"), Equipment.Num(), SecretArts.Num());
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************获取*******************************************************************//
UXunDaoLoadoutSubsystem* UXunDaoLoadoutSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UXunDaoLoadoutSubsystem>() : nullptr;
}
//*******************************************************************获取*******************************************************************//


//*******************************************************************装备*******************************************************************//
int32 UXunDaoLoadoutSubsystem::GetSlotIndex(EXunDaoEquipSlot Slot) const
{
	return FMath::Clamp(static_cast<int32>(Slot), 0, EquipmentSlotCount - 1);
}

FXunDaoStatBlock UXunDaoLoadoutSubsystem::GetEquipmentStats() const
{
	FXunDaoStatBlock Stats;
	for (const FXunDaoEquipmentInstance& EquipInstance : Equipment)
	{
		for (const FXunDaoStatValue& StatValue : EquipInstance.Stats)
		{
			Stats.AddStat(StatValue.Stat, StatValue.Value);
		}
	}
	return Stats;
}

bool UXunDaoLoadoutSubsystem::IsStrictlyBetter(const FXunDaoEquipmentInstance& Candidate,
	const FXunDaoEquipmentInstance& Reference) const
{
	if (Candidate.Rarity < Reference.Rarity)
	{
		return false;
	}

	bool bAnyStrictlyGreater = Candidate.Rarity > Reference.Rarity;
	const TArray<EXunDaoStat>& CompareStats = SelectedFilterStats.IsEmpty()
		? TArray<EXunDaoStat>({ EXunDaoStat::Attack }) : SelectedFilterStats;

	for (EXunDaoStat Stat : CompareStats)
	{
		const double CandidateValue = Candidate.GetStatValue(Stat);
		const double ReferenceValue = Reference.GetStatValue(Stat);
		if (CandidateValue < ReferenceValue)
		{
			return false;
		}
		if (CandidateValue > ReferenceValue)
		{
			bAnyStrictlyGreater = true;
		}
	}
	return bAnyStrictlyGreater;
}

void UXunDaoLoadoutSubsystem::ApplyEquipmentToSlot(const FXunDaoEquipmentInstance& EquipInstance)
{
	const int32 SlotIndex = GetSlotIndex(EquipInstance.Slot);
	if (!Equipment.IsValidIndex(SlotIndex))
	{
		return;
	}
	Equipment[SlotIndex] = EquipInstance;
	OnLoadoutChanged.Broadcast();
}

EXunDaoEquipAction UXunDaoLoadoutSubsystem::EvaluateEquipment(const FXunDaoEquipmentInstance& NewEquipment,
	FXunDaoEquipmentInstance& OutOldEquipment)
{
	OutOldEquipment = FXunDaoEquipmentInstance();
	if (!NewEquipment.IsValid())
	{
		return EXunDaoEquipAction::AutoDiscarded;
	}

	const int32 SlotIndex = GetSlotIndex(NewEquipment.Slot);
	if (!Equipment.IsValidIndex(SlotIndex))
	{
		return EXunDaoEquipAction::AutoDiscarded;
	}

	if (!Equipment[SlotIndex].IsValid())
	{
		ApplyEquipmentToSlot(NewEquipment);
		return EXunDaoEquipAction::EmptySlotEquipped;
	}

	OutOldEquipment = Equipment[SlotIndex];
	if (!bAutoEquipEnabled)
	{
		PendingEquip = NewEquipment;
		PendingOldEquip = OutOldEquipment;
		return EXunDaoEquipAction::NeedDecision;
	}

	if (IsStrictlyBetter(NewEquipment, OutOldEquipment))
	{
		ApplyEquipmentToSlot(NewEquipment);
		return EXunDaoEquipAction::AutoEquipped;
	}
	return EXunDaoEquipAction::AutoDiscarded;
}

void UXunDaoLoadoutSubsystem::CommitEquipDecision(bool bReplaceWithNew)
{
	if (!PendingEquip.IsValid())
	{
		return;
	}
	if (bReplaceWithNew)
	{
		ApplyEquipmentToSlot(PendingEquip);
	}
	PendingEquip = FXunDaoEquipmentInstance();
	PendingOldEquip = FXunDaoEquipmentInstance();
}
//*******************************************************************装备*******************************************************************//


//*******************************************************************自动装配*******************************************************************//
void UXunDaoLoadoutSubsystem::SetAutoEquipEnabled(bool bEnabled)
{
	bAutoEquipEnabled = bEnabled;
	OnLoadoutChanged.Broadcast();
}

void UXunDaoLoadoutSubsystem::SetSelectedFilterStats(const TArray<EXunDaoStat>& InStats)
{
	SelectedFilterStats = InStats;
	if (SelectedFilterStats.IsEmpty())
	{
		//自动装配必须至少勾选一项，未勾选时回落为攻击
		SelectedFilterStats.Add(EXunDaoStat::Attack);
	}
	OnLoadoutChanged.Broadcast();
}
//*******************************************************************自动装配*******************************************************************//


//*******************************************************************招式与秘法*******************************************************************//
int32 UXunDaoLoadoutSubsystem::GetSkillStar(FName SkillID) const
{
	const int32* FoundStar = SkillStars.Find(SkillID);
	return FoundStar ? *FoundStar : 0;
}

bool UXunDaoLoadoutSubsystem::IsSkillUnlocked(FName SkillID) const
{
	return SkillStars.Contains(SkillID) && SkillStars[SkillID] > 0;
}

bool UXunDaoLoadoutSubsystem::EquipSkill(FName SkillID)
{
	if (!SkillID.IsNone() && !IsSkillUnlocked(SkillID))
	{
		return false;
	}
	EquippedSkillID = SkillID;
	OnLoadoutChanged.Broadcast();
	return true;
}

int32 UXunDaoLoadoutSubsystem::GetSecretArtStar(FName ArtID) const
{
	const int32* FoundStar = SecretArtStars.Find(ArtID);
	return FoundStar ? *FoundStar : 0;
}

bool UXunDaoLoadoutSubsystem::IsSecretArtUnlocked(FName ArtID) const
{
	return SecretArtStars.Contains(ArtID) && SecretArtStars[ArtID] > 0;
}

bool UXunDaoLoadoutSubsystem::EquipSecretArt(int32 SlotIndex, FName ArtID)
{
	if (!SecretArts.IsValidIndex(SlotIndex))
	{
		return false;
	}
	if (!ArtID.IsNone() && !IsSecretArtUnlocked(ArtID))
	{
		return false;
	}

	//同一秘法不允许重复占两个槽位
	for (int32 OtherIndex = 0; OtherIndex < SecretArts.Num(); ++OtherIndex)
	{
		if (OtherIndex != SlotIndex && SecretArts[OtherIndex].SecretArtID == ArtID && !ArtID.IsNone())
		{
			return false;
		}
	}

	SecretArts[SlotIndex].SecretArtID = ArtID;
	SecretArts[SlotIndex].Star = ArtID.IsNone() ? 0 : GetSecretArtStar(ArtID);
	OnLoadoutChanged.Broadcast();
	return true;
}
//*******************************************************************招式与秘法*******************************************************************//


//*******************************************************************灵宠*******************************************************************//
bool UXunDaoLoadoutSubsystem::IsPetUnlocked(FName PetID) const
{
	return UnlockedPets.Contains(PetID);
}

bool UXunDaoLoadoutSubsystem::SetPetDeployment(FName PetID, EXunDaoPetPosition Position)
{
	if (!PetID.IsNone() && !IsPetUnlocked(PetID))
	{
		return false;
	}
	if (PetID.IsNone())
	{
		EquippedPetID = NAME_None;
		PetPosition = EXunDaoPetPosition::NotDeployed;
		OnLoadoutChanged.Broadcast();
		return true;
	}

	EquippedPetID = PetID;
	PetPosition = Position == EXunDaoPetPosition::NotDeployed ? EXunDaoPetPosition::BehindHero : Position;
	OnLoadoutChanged.Broadcast();
	return true;
}
//*******************************************************************灵宠*******************************************************************//


//*******************************************************************养成解锁与升星*******************************************************************//
bool UXunDaoLoadoutSubsystem::UnlockOrStarUpSkill(FName SkillID, int32 MaxStar, int32& OutStar, bool& bOutNewUnlock)
{
	bOutNewUnlock = false;
	if (SkillID.IsNone())
	{
		return false;
	}

	int32& Star = SkillStars.FindOrAdd(SkillID);
	if (Star <= 0)
	{
		Star = 1;
		bOutNewUnlock = true;
		OutStar = Star;
		if (EquippedSkillID.IsNone())
		{
			EquippedSkillID = SkillID;
		}
		OnLoadoutChanged.Broadcast();
		return true;
	}
	if (Star >= MaxStar)
	{
		OutStar = Star;
		return false;
	}

	++Star;
	OutStar = Star;
	OnLoadoutChanged.Broadcast();
	return true;
}

bool UXunDaoLoadoutSubsystem::UnlockOrStarUpSecretArt(FName ArtID, int32 MaxStar, int32& OutStar, bool& bOutNewUnlock)
{
	bOutNewUnlock = false;
	if (ArtID.IsNone())
	{
		return false;
	}

	int32& Star = SecretArtStars.FindOrAdd(ArtID);
	if (Star <= 0)
	{
		Star = 1;
		bOutNewUnlock = true;
		OutStar = Star;
		//自动填入第一个空秘法槽
		for (FXunDaoSecretArtSlot& Slot : SecretArts)
		{
			if (Slot.SecretArtID.IsNone())
			{
				Slot.SecretArtID = ArtID;
				Slot.Star = Star;
				break;
			}
		}
		OnLoadoutChanged.Broadcast();
		return true;
	}
	if (Star >= MaxStar)
	{
		OutStar = Star;
		return false;
	}

	++Star;
	OutStar = Star;
	for (FXunDaoSecretArtSlot& Slot : SecretArts)
	{
		if (Slot.SecretArtID == ArtID)
		{
			Slot.Star = Star;
		}
	}
	OnLoadoutChanged.Broadcast();
	return true;
}

bool UXunDaoLoadoutSubsystem::UnlockPet(FName PetID, bool& bOutNewUnlock)
{
	bOutNewUnlock = false;
	if (PetID.IsNone())
	{
		return false;
	}
	if (UnlockedPets.Contains(PetID))
	{
		return false;
	}
	UnlockedPets.Add(PetID);
	bOutNewUnlock = true;
	if (EquippedPetID.IsNone())
	{
		EquippedPetID = PetID;
		PetPosition = EXunDaoPetPosition::BehindHero;
	}
	OnLoadoutChanged.Broadcast();
	return true;
}
//*******************************************************************养成解锁与升星*******************************************************************//


//*******************************************************************快照*******************************************************************//
FXunDaoBattleSnapshot UXunDaoLoadoutSubsystem::BuildBattleSnapshot() const
{
	FXunDaoBattleSnapshot Snapshot;
	Snapshot.Equipment = Equipment;
	Snapshot.EquipmentStats = GetEquipmentStats();
	Snapshot.SkillID = EquippedSkillID;
	Snapshot.SkillStar = GetSkillStar(EquippedSkillID);
	Snapshot.SecretArts = SecretArts;
	Snapshot.PetID = EquippedPetID;
	Snapshot.PetPosition = PetPosition;

	//星级只提升倍率，不改机制
	double StarStepBps = 1000.0;
	if (const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this))
	{
		if (const FSkillConfigRow* SkillRow = GameData->FindSkill(EquippedSkillID))
		{
			StarStepBps = SkillRow->StarMultiplierStep;
		}
	}
	const int32 EffectiveStar = FMath::Max(1, Snapshot.SkillStar);
	Snapshot.StarDamageScale = 1.0 + (EffectiveStar - 1) * StarStepBps / StarScalePerStepBps;
	return Snapshot;
}
//*******************************************************************快照*******************************************************************//
