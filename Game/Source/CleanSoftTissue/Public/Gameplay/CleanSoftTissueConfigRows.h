#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Component/CleanSoftTissueUnitVisualComponent.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillTypes.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueConfigRows.generated.h"

class UCleanSoftTissueBattleGA;

//战斗特效挂接方式
UENUM(BlueprintType)
enum class EBattleEffectAttachType : uint8
{
	Caster UMETA(DisplayName = "施法者挂点"),
	Target UMETA(DisplayName = "受击者挂点"),
	Projectile UMETA(DisplayName = "弹道飞行"),
	FullScreen UMETA(DisplayName = "全屏"),
	BuffLoop UMETA(DisplayName = "状态常驻"),
};

//技能配置行(DT_Skill): 主角, 灵宠与怪物共用同一条规则, 全部效果由原子效果数组组合
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FSkillConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FGameplayTag SkillTag; //技能唯一标签, 兼作DT_Skill行键与队列ActionTag
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") int32 SkillID = 0; //技能数值主键(UI展示与兼容)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString DisplayName; //显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Description; //说明文本

	//战斗规则
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") EBattleSkillCategory Category = EBattleSkillCategory::NormalAttack; //技能类别
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") TSubclassOf<UCleanSoftTissueBattleGA> AbilityClass; //可选专用GA子类, 为空则按类别选默认GA
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Lua") FString LuaModulePath; //可选Lua定制脚本路径, 留空走纯配置C++逻辑
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") EBattleTriggerTiming TriggerTiming = EBattleTriggerTiming::ActiveCast; //触发时机
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") int32 EnergyCost = 0; //能量消耗, 大招默认10000
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") int32 CooldownRounds = 0; //冷却或间隔回合数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") int32 MaxTriggerCount = 0; //单场最大触发次数, 0表示不限
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") ECleanSoftTissueUnitAnimSlot AnimationSlot = ECleanSoftTissueUnitAnimSlot::Attack; //释放动作语义槽位
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") int32 DamageMultiplierBps = 10000; //基础伤害倍率, 万分比口径

	//表现
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") FString IconPath; //图标 PNG 磁盘路径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") int32 CastEffectID = 0; //施法特效ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") int32 ProjectileEffectID = 0; //弹道特效ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") int32 HitEffectID = 0; //受击特效ID

	//数据驱动核心: 每个原子条目直接携带GE类与参数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Effect") TArray<FBattleAtomicEffectSpec> AtomicEffects; //原子效果与GE组合
};

//怪物与Boss配置行(DT_Monster): 只描述怪物本体, 灵宠独立到DT_Pet
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FMonsterConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") int32 MonsterID = 0; //怪物主键
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") FString DisplayName; //显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") int32 Quality = 0; //品质等级
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") bool bIsBoss = false; //是否Boss

	//战斗装配
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Battle") FGameplayTag SpineTag; //骨骼标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Battle") FBattleAttributeValues Attributes; //完整战斗面板
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Battle") FGameplayTag NormalAttackSkillTag; //普攻技能标签(DT_Skill行键)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Battle") FGameplayTag ActiveSkillTag; //满能量大招标签(DT_Skill行键)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Battle") TArray<FGameplayTag> PassiveSkillTags; //被动技能标签列表
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Battle") int32 NormalAttackSkillID = 0; //普攻技能ID(兼容展示)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Battle") int32 ActiveSkillID = 0; //满能量大招技能ID(兼容展示)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Battle") TArray<int32> PassiveSkillIDs; //被动与触发技能ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Battle") int32 DefaultPetID = 0; //默认伴生灵宠ID, 0表示无

	//表现
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Visual") FString PortraitPath; //头像与立绘路径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster|Visual") float VisualScale = 1.0f; //舞台体型缩放
};

//灵宠配置行(DT_Pet): 独立于怪物表, 只描述伴生单位与主人加成
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FPetConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") int32 PetID = 0; //灵宠主键
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") FString DisplayName; //显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") int32 Quality = 0; //品质等级

	//战斗装配
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") FGameplayTag SpineTag; //骨骼标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") double BonusAttack = 0.0; //并入主人的攻击加成
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") double BonusDefense = 0.0; //并入主人的防御加成
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") double BonusMaxHP = 0.0; //并入主人的生命加成
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") FGameplayTag ActiveSkillTag; //主动技能标签(DT_Skill行键)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") TArray<FGameplayTag> PassiveSkillTags; //协作被动标签列表
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") int32 ActiveSkillID = 0; //主动技能ID(兼容展示)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") int32 ActionIntervalRounds = 1; //出手间隔回合数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") TArray<int32> PassiveSkillIDs; //协作被动技能ID

	//表现
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Visual") FString PortraitPath; //头像路径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Visual") float VisualScale = 1.0f; //舞台体型缩放
};

//战斗Spine特效配置行(DT_BattleEffect)
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleEffectConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") int32 EffectID = 0; //特效主键
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FName EffectKey; //逻辑键名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FGameplayTag SpineTag; //特效骨骼标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") EBattleEffectAttachType AttachType = EBattleEffectAttachType::Target; //挂接方式
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FVector2D Offset = FVector2D::ZeroVector; //相对挂点偏移
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") float Scale = 1.0f; //播放缩放
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") float MoveSpeed = 0.0f; //弹道飞行速度
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FName AnimationName = TEXT("idle"); //播放动画名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") float DurationSeconds = 0.0f; //兜底最大寿命, 0表示按动画播完销毁
};
