#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillTypes.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "Gameplay/XunDao/XunDaoTypes.h"
#include "CleanSoftTissueConfigRows.generated.h"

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

//技能通用底层行结构：供DT_Trick与DT_Occultism共同继承，保持BattleHelper与GA零改造复用
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FSkillConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	//基础信息
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FGameplayTag SkillTag; //技能唯一标签，与RowName保持一致
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") int32 SkillID = 0; //技能数值主键
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString DisplayName; //中文显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Description; //说明文本
	//基础信息

	//战斗规则
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") EBattleSkillCategory Category = EBattleSkillCategory::NormalAttack; //技能类别
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Lua") FString LuaModulePath; //可选Lua定制脚本路径，留空走纯配置逻辑
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") EBattleTriggerTiming TriggerTiming = EBattleTriggerTiming::ActiveCast; //触发时机
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") int32 EnergyCost = 0; //能量消耗，大招默认10000
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") int32 CooldownRounds = 0; //冷却或间隔回合数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") int32 MaxTriggerCount = 0; //单场最大触发次数，0表示不限
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") ECleanSoftTissueUnitAnimSlot AnimationSlot = ECleanSoftTissueUnitAnimSlot::Attack; //释放动作语义槽位
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Battle") int32 DamageMultiplierBps = 10000; //基础伤害倍率，万分比口径
	//战斗规则

	//表现
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") FString IconPath; //图标PNG磁盘路径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") FGameplayTag CastEffectTag; //施法特效标签（DT_BattleEffect行键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") FGameplayTag ProjectileEffectTag; //弹道特效标签（DT_BattleEffect行键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") FGameplayTag HitEffectTag; //受击特效标签（DT_BattleEffect行键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") int32 CastEffectID = 0; //施法特效数值ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") int32 ProjectileEffectID = 0; //弹道特效数值ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Visual") int32 HitEffectID = 0; //受击特效数值ID
	//表现

	//原子效果
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Effect") TArray<FBattleAtomicEffectSpec> AtomicEffects; //原子效果与GE组合
	//原子效果

	//寻道玩法扩展
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|XunDao") EXunDaoSkillCategory XunDaoCategory = EXunDaoSkillCategory::SingleBurst; //招式五分类
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|XunDao") int32 TargetCount = 1; //单体效果作用的敌人数，1为单体，5为全队
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|XunDao") FName SummonConfigID = NAME_None; //召唤物配置行键，取自DT_Pet
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|XunDao") EXunDaoSummonInsert SummonInsertPosition = EXunDaoSummonInsert::Back; //召唤物插入位置
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|XunDao") int32 StarMultiplierStep = 1000; //每星追加倍率，万分比
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|XunDao") int32 MaxStar = 5; //满星
	//寻道玩法扩展
};

//招式配置行（DT_Trick）：存放全部主动技能（普攻，大招，反击，死亡，灵宠主动技）
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FTrickConfigRow : public FSkillConfigRow
{
	GENERATED_BODY()

	//招式标识
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trick") FGameplayTag TrickTag; //招式标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trick") int32 ShopTier = 0; //所属商店等级，0表示不进商店池
	//招式标识
};

//秘术配置行（DT_Occultism）：存放全部被动触发技能（原精怪与被动神通）
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FOccultismConfigRow : public FSkillConfigRow
{
	GENERATED_BODY()

	//秘术标识
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism") FGameplayTag OccultismTag; //秘术标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism") int32 Quality = 1; //秘术品质等级
	//秘术标识

	//商店触发
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism|Shop") FString ShopTriggerTiming; //商店触发时机（OnBuy/OnSell/OnRoll/OnTurnEnd）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism|Shop") int32 ShopMaxTriggersPerTurn = 0; //每回合最大商店触发次数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism|Shop") FString ShopEffectJson; //商店触发条件与收益JSON
	//商店触发

	//寻道玩法扩展
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism|XunDao") EXunDaoSecretTrigger XunDaoTrigger = EXunDaoSecretTrigger::BattleStart; //三类触发器
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism|XunDao") EXunDaoCombatEvent XunDaoEvent = EXunDaoCombatEvent::OnCrit; //事件触发器的具体事件
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism|XunDao") EXunDaoSecretEffect XunDaoEffect = EXunDaoSecretEffect::DamageBoost; //三类效果
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism|XunDao") double BaseValue = 0.0; //基础数值，万分比或固定值
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occultism|XunDao") bool bTriggerOncePerBattle = true; //单场是否只触发一次
	//寻道玩法扩展
};

//角色配置行（DT_Character）：统一描述我方主角与敌方怪物/Boss，灵宠独立到DT_Pet
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCharacterConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	//基础信息
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") FGameplayTag CharacterTag; //角色唯一标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") int32 CharacterID = 0; //角色数值ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") FString DisplayName; //中文显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") bool bIsHero = false; //是否我方主角
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") bool bIsBoss = false; //是否Boss
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character") int32 Quality = 1; //品质等级
	//基础信息

	//战斗装配
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") FGameplayTag SpineTag; //骨骼标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") FBattleAttributeValues Attributes; //完整战斗面板
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") FGameplayTag NormalAttackTrickTag; //普攻招式标签（DT_Trick行键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") FGameplayTag ActiveTrickTag; //满能量大招标签（DT_Trick行键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") TArray<FGameplayTag> OccultismTags; //默认携带秘术标签列表（DT_Occultism行键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Battle") FGameplayTag DefaultPetTag; //默认伴生灵宠标签
	//战斗装配

	//表现
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Visual") FString PortraitPath; //头像与立绘路径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Visual") float VisualScale = 1.0f; //舞台体型缩放
	//表现
};

//灵宠配置行（DT_Pet）：独立于角色表，只描述伴生单位与主人加成
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FPetConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	//基础信息
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") FGameplayTag PetTag; //灵宠唯一标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") int32 PetID = 0; //灵宠数值ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") FString DisplayName; //中文显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") int32 Quality = 1; //品质等级
	//基础信息

	//战斗装配
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") FGameplayTag SpineTag; //骨骼标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") double BonusAttack = 0.0; //并入主人的攻击加成
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") double BonusDefense = 0.0; //并入主人的防御加成
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") double BonusMaxHP = 0.0; //并入主人的生命加成
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") FGameplayTag ActiveTrickTag; //主动招式标签（DT_Trick行键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") int32 ActionIntervalRounds = 1; //出手间隔回合数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") TArray<FGameplayTag> OccultismTags; //协作秘术标签列表
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Battle") int32 ActiveSkillID = 0; //对应灵宠主动技能数值ID
	//战斗装配

	//表现
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Visual") FString PortraitPath; //头像路径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet|Visual") float VisualScale = 1.0f; //舞台体型缩放
	//表现
};

//战斗Spine特效配置行（DT_BattleEffect）
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleEffectConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	//特效标识
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FGameplayTag EffectTag; //特效标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") int32 EffectID = 0; //特效数值ID
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FName EffectKey; //逻辑键名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FGameplayTag SpineTag; //特效骨骼标签
	//特效标识

	//挂接与播放
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") EBattleEffectAttachType AttachType = EBattleEffectAttachType::Target; //挂接方式
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FVector2D Offset = FVector2D::ZeroVector; //相对挂点偏移
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") float Scale = 1.0f; //播放缩放
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") float MoveSpeed = 0.0f; //弹道飞行速度
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") FName AnimationName = TEXT("idle"); //播放动画名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") float DurationSeconds = 0.0f; //最大寿命，0表示按动画播完销毁
	//挂接与播放
};

//丹药配置行（DT_Pill）：即买即生效的永久主角属性提升
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FPillConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	//基础信息
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill") FName PillTag = NAME_None; //丹药唯一标识
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill") FString DisplayName; //中文显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill") int32 ShopTier = 1; //所属商店等级
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill") int32 Price = 2; //购买价格
	//基础信息

	//属性提升
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill|Stat") FGameplayTag StatTag; //提升的目标属性标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill|Stat") double AddFlatValue = 0.0; //永久增加的基础数值
	//属性提升

	//表现
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill|Visual") FString IconPath; //图标PNG磁盘路径
	//表现

	//双面与特殊规则
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill|Rule") FString ModifiersJson; //多词条正负属性修正JSON
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill|Rule") bool IsNextBattleOnly = false; //是否仅下场战斗生效（临场反制符）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill|Rule") int32 GoldPerTurn = 0; //每回合额外固定灵石收益
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill|Rule") int32 MaxStacks = 0; //最大叠加购买层数，0表示不限
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pill|Rule") FString TagCategory; //丹药分类标签（Dual/Counter等）
	//双面与特殊规则
};

//道体配置行（DT_DaoBody）：开局三选一核心流派，定义正向属性派生与代价约束
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FDaoBodyConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	//基础信息
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DaoBody") FName DaoBodyTag = NAME_None; //道体唯一标识
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DaoBody") FString DisplayName; //中文显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DaoBody") FString Description; //规则与代价说明
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DaoBody|Visual") FString IconPath; //图标PNG磁盘路径
	//基础信息

	//派生与约束
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DaoBody|Rule") FString DerivedRulesJson; //正向属性派生规则JSON
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DaoBody|Rule") FString PenaltiesJson; //代价与属性覆盖约束JSON
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DaoBody|Rule") int32 MaxUnitsOverride = 0; //单方最大上阵单位覆写，0表示不限
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DaoBody|Rule") bool bForbidSummon = false; //是否禁止战内召唤
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DaoBody|Rule") FGameplayTag OnBattleStartSkillTag; //开战自动触发技能标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DaoBody|Rule") FGameplayTag OnRoundStartSkillTag; //回合初自动触发技能标签
	//派生与约束
};

//商店等级规则行（DT_ShopRule）：统一ShopTier 1~5的经济与出货权重
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FShopRuleConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	//等级与解锁
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop") int32 ShopTier = 1; //商店等级
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop") int32 UnlockTurn = 1; //解锁回合
	//等级与解锁

	//经济
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Economy") int32 SlotCount = 5; //商店格数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Economy") int32 RollCost = 1; //付费刷新金币
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Economy") int32 FreeRollsPerTurn = 1; //每回合免费刷新次数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Economy") int32 TurnGold = 10; //每回合重置金币
	//经济

	//权重
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Weight") FString TierWeightsJson; //各商品等级出货权重JSON
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Weight") FString StarMultipliersJson; //星级倍率万分比JSON
	//权重
};

//单机爬塔关卡行（DT_SoloStage）：第1~15回合的预设AI与Boss阵容
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FSoloStageConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	//关卡信息
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SoloStage") int32 StageTurn = 1; //对应回合
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SoloStage") FString DisplayName; //关卡显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SoloStage") bool bIsBoss = false; //是否为Boss关
	//关卡信息

	//阵容引用
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SoloStage|Lineup") FGameplayTag CharacterTag; //对手角色标签（DT_Character行键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SoloStage|Lineup") FGameplayTag PetTag; //对手伴生灵宠标签（DT_Pet行键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SoloStage|Lineup") FGameplayTag ActiveTrickTag; //对手主动大招标签（DT_Trick行键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SoloStage|Lineup") TArray<FGameplayTag> OccultismTags; //对手秘术标签列表（DT_Occultism行键）
	//阵容引用
};
