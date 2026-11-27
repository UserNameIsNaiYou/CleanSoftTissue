#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "CleanSoftTissueConfigRows.generated.h"

//技能配置行(DT_Skill)
//图标走磁盘 PNG 路径(运行时 LoadPNG), 不走 uasset 引用
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FSkillConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skill")
	int32 SkillID = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skill")
	FString DisplayName;

	//active / passive
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skill")
	FString SkillType = TEXT("active");

	//图标 PNG 磁盘路径(LoadPNG 用)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skill")
	FString IconPath;

	//冷却(秒)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skill")
	float CD = 0.f;

	//消耗能量
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skill")
	int32 EnergyCost = 0;

	//伤害基础值
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skill")
	int32 Damage = 0;
};

//怪物/灵宠配置行(DT_Monster)
//立绘/序列帧均走磁盘路径; 战斗属性为万分比(3000 = 30%, 对齐 Config.BaseStats 口径)
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FMonsterConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster")
	int32 MonsterID = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster")
	FString DisplayName;

	//pets / occultisms / players
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster")
	FString Category;

	//立绘 PNG 磁盘路径(LoadPNG 用)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster")
	FString PortraitPath;

	//序列帧根目录(pipeline/out/frames 下相对目录, 如 pets/111001)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster")
	FString ArtDir;

	//各动作序列帧数(帧率取 Config.Battle.fps)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Anim")
	int32 AttackFrames = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Anim")
	int32 Attack2Frames = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Anim")
	int32 RunFrames = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Anim")
	int32 StandFrames = 0;

	//标准四类之外的动作帧数, 格式 "idle1=30,enter=30"
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Anim")
	FString ExtraAnims;

	//---- 战斗属性(万分比) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Stats")
	int32 Attack = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Stats")
	int32 Defense = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Stats")
	int32 MaxHP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Stats")
	int32 Speed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Stats")
	int32 Stun = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Stats")
	int32 Crit = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Stats")
	int32 Combo = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Stats")
	int32 Dodge = 0;
};
