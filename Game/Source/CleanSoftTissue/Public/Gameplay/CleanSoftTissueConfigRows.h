#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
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

//技能通用底层行结构: 供DT_Trick与DT_Occultism共同继承, 保持BattleHelper与GA零改造复用
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FSkillConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FGameplayTag SkillTag; //技能唯一标签, 与RowName保持一致
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") int32 SkillID = 0; //技能数值主键(兼容展示与路径拼接)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString DisplayName; //中文显示名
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
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") FString IconPath; //图标PNG磁盘路径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") FGameplayTag CastEffectTag; //施法特效标签(DT_BattleEffect行键)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") FGameplayTag ProjectileEffectTag; //弹道特效标签(DT_BattleEffect行键)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") FGameplayTag HitEffectTag; //受击特效标签(DT_BattleEffect行键)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") int32 CastEffectID = 0; //兼容施法特效ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") int32 ProjectileEffectID = 0; //兼容弹道特效ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") int32 HitEffectID = 0; //兼容受击特效ID

	//数据驱动核心: 每个原子条目直接携带GE类与参数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Effect") TArray<FBattleAtomicEffectSpec> AtomicEffects; //原子效果与GE组合
};

//招式配置行(DT_Trick): 存放全部主动技能(普攻, 大招, 反击, 死亡, 灵宠主动技)
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FTrickConfigRow : public FSkillConfigRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trick") FGameplayTag TrickTag; //招式标签(RowName: Battle.Trick.*)
};

//秘术配置行(DT_Occultism): 存放全部被动触发技能(原精怪与被动神通)
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FOccultismConfigRow : public FSkillConfigRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism") FGameplayTag OccultismTag; //秘术标签(RowName: Battle.Occultism.*)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism") int32 Quality = 1; //秘术品质等级(1~5)
};

//角色配置行(DT_Character): 统一描述我方主角与敌方怪物/Boss, 灵宠独立到DT_Pet
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCharacterConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") FGameplayTag CharacterTag; //角色唯一标签(RowName: Unit.Character.*)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") int32 CharacterID = 0; //角色数值ID(图标路径拼接与展示)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") FString DisplayName; //中文显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") bool bIsHero = false; //是否我方主角
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") bool bIsBoss = false; //是否Boss
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") int32 Quality = 1; //品质等级

	//战斗装配
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") FGameplayTag SpineTag; //骨骼标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") FBattleAttributeValues Attributes; //完整战斗面板
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") FGameplayTag NormalAttackTrickTag; //普攻招式标签(DT_Trick行键)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") FGameplayTag ActiveTrickTag; //满能量大招标签(DT_Trick行键)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") TArray<FGameplayTag> OccultismTags; //默认携带秘术标签列表(DT_Occultism行键)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") FGameplayTag DefaultPetTag; //默认伴生灵宠标签(DT_Pet行键)

	//表现
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Visual") FString PortraitPath; //头像与立绘路径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Visual") float VisualScale = 1.0f; //舞台体型缩放
};

//灵宠配置行(DT_Pet): 独立于角色表, 只描述伴生单位与主人加成
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FPetConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") FGameplayTag PetTag; //灵宠唯一标签(RowName: Unit.Pet.*)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") int32 PetID = 0; //灵宠数值ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") FString DisplayName; //中文显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") int32 Quality = 1; //品质等级

	//战斗装配
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") FGameplayTag SpineTag; //骨骼标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") double BonusAttack = 0.0; //并入主人的攻击加成
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") double BonusDefense = 0.0; //并入主人的防御加成
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") double BonusMaxHP = 0.0; //并入主人的生命加成
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") FGameplayTag ActiveTrickTag; //主动招式标签(DT_Trick行键)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") int32 ActionIntervalRounds = 1; //出手间隔回合数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") TArray<FGameplayTag> OccultismTags; //协作秘术标签列表

	//表现
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Visual") FString PortraitPath; //头像路径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Visual") float VisualScale = 1.0f; //舞台体型缩放
};

//战斗Spine特效配置行(DT_BattleEffect)
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleEffectConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FGameplayTag EffectTag; //特效标签(RowName: Battle.Effect.*)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") int32 EffectID = 0; //兼容特效ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FName EffectKey; //逻辑键名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FGameplayTag SpineTag; //特效骨骼标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") EBattleEffectAttachType AttachType = EBattleEffectAttachType::Target; //挂接方式
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FVector2D Offset = FVector2D::ZeroVector; //相对挂点偏移
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") float Scale = 1.0f; //播放缩放
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") float MoveSpeed = 0.0f; //弹道飞行速度
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FName AnimationName = TEXT("idle"); //播放动画名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") float DurationSeconds = 0.0f; //兜底最大寿命, 0表示按动画播完销毁
};
