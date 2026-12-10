#include "Gameplay/XunDao/Subsystems/XunDaoGameDataSubsystem.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"

namespace
{
	const TCHAR* CharacterTablePath = TEXT("/Game/Data/DT_Character.DT_Character"); //角色表
	const TCHAR* TrickTablePath = TEXT("/Game/Data/DT_Trick.DT_Trick"); //招式表
	const TCHAR* OccultismTablePath = TEXT("/Game/Data/DT_Occultism.DT_Occultism"); //秘法表
	const TCHAR* PetTablePath = TEXT("/Game/Data/DT_Pet.DT_Pet"); //灵宠表
	const TCHAR* BattleEffectTablePath = TEXT("/Game/Data/DT_BattleEffect.DT_BattleEffect"); //特效表
	const TCHAR* FloorTablePath = TEXT("/Game/Data/DT_Floor.DT_Floor"); //楼层表
	const TCHAR* EquipmentTablePath = TEXT("/Game/Data/DT_Equipment.DT_Equipment"); //装备表
	const TCHAR* GachaPoolTablePath = TEXT("/Game/Data/DT_GachaPool.DT_GachaPool"); //抽卡池表
}

//*******************************************************************生命周期*******************************************************************//
void UXunDaoGameDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LoadTable(CharacterTablePath, CharacterTable);
	LoadTable(TrickTablePath, TrickTable);
	LoadTable(OccultismTablePath, OccultismTable);
	LoadTable(PetTablePath, PetTable);
	LoadTable(BattleEffectTablePath, BattleEffectTable);
	LoadTable(FloorTablePath, FloorTable);
	LoadTable(EquipmentTablePath, EquipmentTable);
	LoadTable(GachaPoolTablePath, GachaPoolTable);

	print(Core, Display, TEXT("UXunDaoGameDataSubsystem::Initialize character=%d trick=%d occultism=%d pet=%d floor=%d equipment=%d pool=%d"),
		CharacterTable ? CharacterTable->GetRowMap().Num() : 0,
		TrickTable ? TrickTable->GetRowMap().Num() : 0,
		OccultismTable ? OccultismTable->GetRowMap().Num() : 0,
		PetTable ? PetTable->GetRowMap().Num() : 0,
		FloorTable ? FloorTable->GetRowMap().Num() : 0,
		EquipmentTable ? EquipmentTable->GetRowMap().Num() : 0,
		GachaPoolTable ? GachaPoolTable->GetRowMap().Num() : 0);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************获取*******************************************************************//
UXunDaoGameDataSubsystem* UXunDaoGameDataSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UXunDaoGameDataSubsystem>() : nullptr;
}
//*******************************************************************获取*******************************************************************//


//*******************************************************************楼层*******************************************************************//
const FXunDaoFloorConfigRow* UXunDaoGameDataSubsystem::FindFloor(int32 FloorID) const
{
	if (!FloorTable)
	{
		return nullptr;
	}
	for (const TPair<FName, uint8*>& RowEntry : FloorTable->GetRowMap())
	{
		const FXunDaoFloorConfigRow* FloorRow = reinterpret_cast<const FXunDaoFloorConfigRow*>(RowEntry.Value);
		if (FloorRow && FloorRow->FloorID == FloorID)
		{
			return FloorRow;
		}
	}
	return nullptr;
}

int32 UXunDaoGameDataSubsystem::GetMaxFloorID() const
{
	int32 MaxFloorID = 0;
	if (!FloorTable)
	{
		return MaxFloorID;
	}
	for (const TPair<FName, uint8*>& RowEntry : FloorTable->GetRowMap())
	{
		const FXunDaoFloorConfigRow* FloorRow = reinterpret_cast<const FXunDaoFloorConfigRow*>(RowEntry.Value);
		if (FloorRow && FloorRow->FloorID > MaxFloorID)
		{
			MaxFloorID = FloorRow->FloorID;
		}
	}
	return MaxFloorID;
}
//*******************************************************************楼层*******************************************************************//


//*******************************************************************角色与技能*******************************************************************//
const FCharacterConfigRow* UXunDaoGameDataSubsystem::FindCharacter(FName RowName) const
{
	return CharacterTable ? CharacterTable->FindRow<FCharacterConfigRow>(RowName, TEXT("UXunDaoGameDataSubsystem::FindCharacter"), false) : nullptr;
}

const FSkillConfigRow* UXunDaoGameDataSubsystem::FindSkill(FName RowName) const
{
	return TrickTable ? TrickTable->FindRow<FSkillConfigRow>(RowName, TEXT("UXunDaoGameDataSubsystem::FindSkill"), false) : nullptr;
}

const FOccultismConfigRow* UXunDaoGameDataSubsystem::FindSecretArt(FName RowName) const
{
	return OccultismTable ? OccultismTable->FindRow<FOccultismConfigRow>(RowName, TEXT("UXunDaoGameDataSubsystem::FindSecretArt"), false) : nullptr;
}

const FCharacterConfigRow* UXunDaoGameDataSubsystem::FindCharacterByTag(const FGameplayTag& CharacterTag) const
{
	if (!CharacterTable || !CharacterTag.IsValid())
	{
		return nullptr;
	}
	for (const TPair<FName, uint8*>& RowEntry : CharacterTable->GetRowMap())
	{
		const FCharacterConfigRow* CharacterRow = reinterpret_cast<const FCharacterConfigRow*>(RowEntry.Value);
		if (CharacterRow && CharacterRow->CharacterTag == CharacterTag)
		{
			return CharacterRow;
		}
	}
	return nullptr;
}

const FPetConfigRow* UXunDaoGameDataSubsystem::FindPet(FName RowName) const
{
	return PetTable ? PetTable->FindRow<FPetConfigRow>(RowName, TEXT("UXunDaoGameDataSubsystem::FindPet"), false) : nullptr;
}
//*******************************************************************角色与技能*******************************************************************//


//*******************************************************************装备与抽卡*******************************************************************//
const FXunDaoEquipmentBaseRow* UXunDaoGameDataSubsystem::FindEquipmentBase(FName RowName) const
{
	return EquipmentTable ? EquipmentTable->FindRow<FXunDaoEquipmentBaseRow>(RowName, TEXT("UXunDaoGameDataSubsystem::FindEquipmentBase"), false) : nullptr;
}

const FXunDaoGachaPoolConfigRow* UXunDaoGameDataSubsystem::FindPool(EXunDaoPoolType PoolType) const
{
	if (!GachaPoolTable)
	{
		return nullptr;
	}
	for (const TPair<FName, uint8*>& RowEntry : GachaPoolTable->GetRowMap())
	{
		const FXunDaoGachaPoolConfigRow* PoolRow = reinterpret_cast<const FXunDaoGachaPoolConfigRow*>(RowEntry.Value);
		if (PoolRow && PoolRow->PoolType == PoolType)
		{
			return PoolRow;
		}
	}
	return nullptr;
}

bool UXunDaoGameDataSubsystem::HasRow(const UDataTable* Table, FName RowName) const
{
	return Table && Table->GetRowMap().Contains(RowName);
}
//*******************************************************************装备与抽卡*******************************************************************//


//*******************************************************************加载*******************************************************************//
bool UXunDaoGameDataSubsystem::LoadTable(const TCHAR* AssetPath, TObjectPtr<UDataTable>& OutTable) const
{
	OutTable = LoadObject<UDataTable>(nullptr, AssetPath);
	if (!OutTable)
	{
		print(Core, Warning, TEXT("UXunDaoGameDataSubsystem::LoadTable missing table=%s"), AssetPath);
		return false;
	}
	return true;
}
//*******************************************************************加载*******************************************************************//
