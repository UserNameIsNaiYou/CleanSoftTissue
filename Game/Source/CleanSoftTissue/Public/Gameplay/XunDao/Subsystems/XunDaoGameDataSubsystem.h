#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Gameplay/XunDao/XunDaoTypes.h"
#include "XunDaoGameDataSubsystem.generated.h"

class UDataTable;
struct FCharacterConfigRow;
struct FSkillConfigRow;
struct FOccultismConfigRow;
struct FPetConfigRow;

//配置表只读查询中心
UCLASS()
class CLEANSOFTTISSUE_API UXunDaoGameDataSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	//生命周期
	virtual void Initialize(FSubsystemCollectionBase& Collection) override; //加载全部配置表
	//生命周期

	//获取
	UFUNCTION(BlueprintPure, Category = "XunDao|Data", meta = (WorldContext = "WorldContextObject")) static UXunDaoGameDataSubsystem* Get(const UObject* WorldContextObject); //按世界上下文获取子系统
	//获取

	//楼层
	const FXunDaoFloorConfigRow* FindFloor(int32 FloorID) const; //按层号取楼层配置
	UFUNCTION(BlueprintPure, Category = "XunDao|Data") int32 GetMaxFloorID() const; //取配置表内最大层号
	//楼层

	//角色与技能
	const FCharacterConfigRow* FindCharacter(FName RowName) const; //按行键取角色配置
	const FCharacterConfigRow* FindCharacterByTag(const FGameplayTag& CharacterTag) const; //按角色标签取角色配置
	const FSkillConfigRow* FindSkill(FName RowName) const; //按行键取招式配置
	const FOccultismConfigRow* FindSecretArt(FName RowName) const; //按行键取秘法配置
	const FPetConfigRow* FindPet(FName RowName) const; //按行键取灵宠配置
	//角色与技能

	//装备与抽卡
	const FXunDaoEquipmentBaseRow* FindEquipmentBase(FName RowName) const; //按行键取装备基表
	const FXunDaoGachaPoolConfigRow* FindPool(EXunDaoPoolType PoolType) const; //按池类型取配置
	bool HasRow(const UDataTable* Table, FName RowName) const; //判断表内是否存在指定行
	//装备与抽卡

private:

	//加载
	bool LoadTable(const TCHAR* AssetPath, TObjectPtr<UDataTable>& OutTable) const; //按资产路径加载一张表
	//加载

	//配置表
	UPROPERTY(Transient) TObjectPtr<UDataTable> CharacterTable = nullptr; //DT_Character
	UPROPERTY(Transient) TObjectPtr<UDataTable> TrickTable = nullptr; //DT_Trick
	UPROPERTY(Transient) TObjectPtr<UDataTable> OccultismTable = nullptr; //DT_Occultism
	UPROPERTY(Transient) TObjectPtr<UDataTable> PetTable = nullptr; //DT_Pet
	UPROPERTY(Transient) TObjectPtr<UDataTable> BattleEffectTable = nullptr; //DT_BattleEffect
	UPROPERTY(Transient) TObjectPtr<UDataTable> FloorTable = nullptr; //DT_Floor
	UPROPERTY(Transient) TObjectPtr<UDataTable> EquipmentTable = nullptr; //DT_Equipment
	UPROPERTY(Transient) TObjectPtr<UDataTable> GachaPoolTable = nullptr; //DT_GachaPool
	//配置表
};
