#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayTagContainer.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueBattleSkillTypes.generated.h"

class UGameplayEffect;

//技能类别，决定该行被哪个通用GA装载以及是否消耗能量
UENUM(BlueprintType)
enum class EBattleSkillCategory : uint8
{
	NormalAttack UMETA(DisplayName = "普通攻击"),
	ActiveUlt UMETA(DisplayName = "满能量大招"),
	Counter UMETA(DisplayName = "反击"),
	Death UMETA(DisplayName = "死亡"),
	PetActive UMETA(DisplayName = "灵宠主动"),
	PassiveTrigger UMETA(DisplayName = "被动触发"),
};

//标准触发时机，所有被动技能只按这9个时机派发，不引入即席条件分支
UENUM(BlueprintType)
enum class EBattleTriggerTiming : uint8
{
	ActiveCast UMETA(DisplayName = "主动释放"),
	OnBattleStart UMETA(DisplayName = "开场"),
	OnRoundStart UMETA(DisplayName = "回合开始"),
	OnBeforeAttack UMETA(DisplayName = "出手前"),
	OnHit UMETA(DisplayName = "命中后"),
	OnCrit UMETA(DisplayName = "暴击后"),
	OnDodge UMETA(DisplayName = "闪避后"),
	OnDamaged UMETA(DisplayName = "受击后"),
	OnKill UMETA(DisplayName = "击杀后"),
	OnHpBelowThreshold UMETA(DisplayName = "血线跌破"),
};

//8类正交原子效果原语，全技能只允许由这些原语组合而成
UENUM(BlueprintType)
enum class EBattleAtomicEffectType : uint8
{
	DirectDamage UMETA(DisplayName = "直接伤害"),
	Heal UMETA(DisplayName = "治疗"),
	AddShield UMETA(DisplayName = "增加护盾"),
	ModifyEnergy UMETA(DisplayName = "增减能量"),
	ApplyStatBuff UMETA(DisplayName = "属性增减益"),
	ApplyControl UMETA(DisplayName = "控制效果"),
	ApplyDot UMETA(DisplayName = "持续伤害或治疗"),
	GrantExtraAction UMETA(DisplayName = "追加行动"),
};

//原子效果前置条件，让朱雀这类条件强化无需写代码
UENUM(BlueprintType)
enum class EBattleEffectCondition : uint8
{
	None UMETA(DisplayName = "无条件"),
	TargetHasTag UMETA(DisplayName = "目标持有标签"),
	SelfHpBelowPct UMETA(DisplayName = "自身血量低于"),
	TargetHpBelowPct UMETA(DisplayName = "目标血量低于"),
	PreviousHitLanded UMETA(DisplayName = "上一次命中成立"),
};

//效果数值的缩放来源，统一到攻击/生命等少数几种面板口径
UENUM(BlueprintType)
enum class EBattleScaleStat : uint8
{
	Attack UMETA(DisplayName = "施法者攻击"),
	OwnerAttack UMETA(DisplayName = "主人攻击"),
	TargetMaxHp UMETA(DisplayName = "目标最大生命"),
	SelfMaxHp UMETA(DisplayName = "自身最大生命"),
	Flat UMETA(DisplayName = "固定值"),
};

//属性修正方式，只区分加固定值与加万分比两类
UENUM(BlueprintType)
enum class EBattleModifierOp : uint8
{
	AddFlat UMETA(DisplayName = "加固定值"),
	AddPercentBps UMETA(DisplayName = "加万分比"),
};

//Buff寿命的结算时机，战斗时间轴只认回合与出手次数，不使用真实秒数
UENUM(BlueprintType)
enum class EBattleBuffTickTiming : uint8
{
	RoundStart UMETA(DisplayName = "回合开始结算"),
	OwnerAction UMETA(DisplayName = "持有者出手结算"),
};

//同一Buff重复施加时的处理策略
UENUM(BlueprintType)
enum class EBattleBuffRefreshPolicy : uint8
{
	RefreshDuration UMETA(DisplayName = "刷新层数时长"),
	StackAndRefresh UMETA(DisplayName = "叠层并刷新"),
	IgnoreIfPresent UMETA(DisplayName = "已存在则忽略"),
};

//持续效果的种类，伤害走扣血管线，治疗走回血管线
UENUM(BlueprintType)
enum class EBattleDotKind : uint8
{
	Damage UMETA(DisplayName = "持续伤害"),
	Heal UMETA(DisplayName = "持续治疗"),
};

//单条原子效果规格：数据表里的一行技能由若干条规格按顺序组合而成
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleAtomicEffectSpec
{
	GENERATED_BODY()

	//原语与数值
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") EBattleAtomicEffectType EffectType = EBattleAtomicEffectType::DirectDamage; //原语类型
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") TSubclassOf<UGameplayEffect> GameplayEffectClass; //显式指定的GE类，为空时按原语类型自动匹配默认GE
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") bool bAffectEnemySide = true; //作用对象是否为敌方主角
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") EBattleScaleStat ScaleStat = EBattleScaleStat::Attack; //数值缩放来源
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") int32 MultiplierBps = 10000; //倍率，万分比口径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") int32 LostHpRatioBonusBps = 0; //按施法者已损生命比例线性追加的倍率，万分比口径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") double FlatValue = 0.0; //固定数值，改能量时使用
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") int32 ChanceBps = 10000; //独立触发概率，万分比口径
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") bool bCanCrit = true; //是否参与暴击判定
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") bool bIgnoreDodge = false; //是否无视闪避
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") bool bIsPetDamage = false; //是否走灵兽增减伤乘区
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect") bool bIndirectDamage = false; //是否记为间接伤害，跳过受击事件与吸血
	//原语与数值

	//Buff与原语共用参数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") int32 BuffId = 0; //Buff主键，同ID视为同一个Buff
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") FGameplayTag StatTag; //属性增减益的目标属性标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") FGameplayTag StateTag; //控制效果授予的状态标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") EBattleModifierOp ModifierOp = EBattleModifierOp::AddPercentBps; //属性修正方式
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") double Magnitude = 0.0; //修正幅度，万分比口径时写2500表示25%
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") int32 Duration = 1; //寿命，999表示常驻整场
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") EBattleBuffTickTiming TickTiming = EBattleBuffTickTiming::RoundStart; //寿命结算时机
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") int32 MaxStacks = 1; //最大层数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") EBattleBuffRefreshPolicy RefreshPolicy = EBattleBuffRefreshPolicy::RefreshDuration; //重复施加策略
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") bool bExtendDurationIfPresent = false; //已存在同类Buff时额外延长一层寿命，用于延长眩晕
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Buff") EBattleDotKind DotKind = EBattleDotKind::Damage; //持续效果种类
	//Buff与原语共用参数

	//条件与追加行动
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Condition") EBattleEffectCondition Condition = EBattleEffectCondition::None; //前置条件
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Condition") FGameplayTag ConditionTag; //条件标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Condition") double ConditionThresholdPercent = 0.0; //血量阈值，取值[0,1]
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Condition") int32 ConditionalBonusBps = 0; //条件满足时追加的倍率
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Extra") FGameplayTag ExtraActionTag; //追加行动招式标签（直接作为队列与DT_Trick键）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Extra") FName ExtraActionTagName; //追加行动招式标签文本名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect|Extra") int32 ProcChanceBps = 10000; //追加行动触发概率
	//条件与追加行动
};

//一个Buff的运行时实例，属性幅度由Infinite GE承载，寿命与叠层由本结构记账
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleBuffInstance
{
	GENERATED_BODY()

	//标识与寿命
	UPROPERTY(BlueprintReadOnly, Category = "Buff") int32 BuffId = 0; //Buff主键
	UPROPERTY(BlueprintReadOnly, Category = "Buff") EBattleTeam SourceTeam = EBattleTeam::Invalid; //施加方阵营
	UPROPERTY(BlueprintReadOnly, Category = "Buff") int32 RemainingCount = 0; //剩余结算次数，999表示常驻
	UPROPERTY(BlueprintReadOnly, Category = "Buff") EBattleBuffTickTiming TickTiming = EBattleBuffTickTiming::RoundStart; //寿命结算时机
	UPROPERTY(BlueprintReadOnly, Category = "Buff") int32 StackCount = 1; //当前层数
	UPROPERTY(BlueprintReadOnly, Category = "Buff") int32 MaxStacks = 1; //最大层数
	UPROPERTY(BlueprintReadOnly, Category = "Buff") EBattleBuffRefreshPolicy RefreshPolicy = EBattleBuffRefreshPolicy::RefreshDuration; //重复施加策略
	UPROPERTY(BlueprintReadOnly, Category = "Buff") bool bExtendDurationIfPresent = false; //已存在时是否延长寿命
	//标识与寿命

	//持续效果
	UPROPERTY(BlueprintReadOnly, Category = "Buff") bool bIsDot = false; //是否为持续伤害或持续治疗
	UPROPERTY(BlueprintReadOnly, Category = "Buff") EBattleDotKind DotKind = EBattleDotKind::Damage; //持续效果种类
	UPROPERTY(BlueprintReadOnly, Category = "Buff") double DotAmountSnapshot = 0.0; //施加瞬间锁定的持续效果单次数值
	//持续效果

	//属性修正
	UPROPERTY(BlueprintReadOnly, Category = "Buff") FGameplayTag StateTag; //控制状态标签
	UPROPERTY(BlueprintReadOnly, Category = "Buff") FGameplayTag StatTag; //属性修正目标标签
	UPROPERTY(BlueprintReadOnly, Category = "Buff") double Magnitude = 0.0; //属性修正幅度
	UPROPERTY(BlueprintReadOnly, Category = "Buff") EBattleModifierOp ModifierOp = EBattleModifierOp::AddPercentBps; //属性修正方式
	//属性修正

	//GE承载
	UPROPERTY(Transient) TSubclassOf<UGameplayEffect> GameplayEffectClass; //自定义Buff承载GE类，为空时使用默认GE
	UPROPERTY() FActiveGameplayEffectHandle ActiveEffectHandle; //承载属性幅度的Infinite GE句柄
	//GE承载
};
