#pragma once

#include "CoreMinimal.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueBattleReplayTypes.generated.h"

//战报表现反馈种类
UENUM(BlueprintType)
enum class EBattleReplayFeedbackKind : uint8
{
	Damage UMETA(DisplayName = "伤害"),
	Dodge UMETA(DisplayName = "闪避"),
	Heal UMETA(DisplayName = "治疗"),
	Shield UMETA(DisplayName = "护盾"),
	Energy UMETA(DisplayName = "能量"),
	Stun UMETA(DisplayName = "击晕"),
	StunSkipped UMETA(DisplayName = "眩晕跳过"),
	Buff UMETA(DisplayName = "增益或状态"),
};

//单个单位的权威快照
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleReplayUnitSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName UnitTag = NAME_None; //单位身份标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") EBattleTeam Team = EBattleTeam::Invalid; //所属阵营
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FString DisplayName; //显示名
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName SpineTag = NAME_None; //骨骼标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") float Scale = 1.0f; //舞台体型缩放
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double HP = 0.0; //当前生命
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double MaxHP = 0.0; //最大生命
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Shield = 0.0; //当前护盾
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Energy = 0.0; //当前能量
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double MaxEnergy = 0.0; //能量上限
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Attack = 0.0; //当前攻击
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Defense = 0.0; //当前防御
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Speed = 0.0; //当前速度
	UPROPERTY(BlueprintReadOnly, Category = "Replay") TArray<FName> States; //当前持有的状态标签
};

//一次成功施加或刷新的Buff描述
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleReplayAppliedBuff
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 BuffID = 0; //Buff主键
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName StatTag = NAME_None; //属性修正目标标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName StateTag = NAME_None; //授予的状态标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName ModifierOp = NAME_None; //属性修正方式
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Magnitude = 0.0; //修正幅度
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 Stacks = 1; //当前层数
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 Duration = 0; //剩余寿命
};

//一次行动或被动触发对单个目标的结算结果
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleReplayOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Replay") EBattleTeam TargetTeam = EBattleTeam::Invalid; //目标阵营
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName TargetUnitTag = NAME_None; //目标身份标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bHit = false; //是否命中
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bCrit = false; //是否暴击
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bDodged = false; //是否被闪避
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bStunned = false; //是否成功击晕
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Damage = 0.0; //本次伤害
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double ShieldAbsorbed = 0.0; //被护盾吸收量
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double HPLoss = 0.0; //实际扣血量
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Heal = 0.0; //本次治疗量
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double ShieldGain = 0.0; //本次护盾增量
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double EnergyDelta = 0.0; //本次能量增量
	UPROPERTY(BlueprintReadOnly, Category = "Replay") TArray<FBattleReplayAppliedBuff> Buffs; //本次施加的Buff
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName ExtraActionTag = NAME_None; //追加行动招式标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") TArray<FName> SourceFlags; //表现来源修饰标记
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName ProjectileEffectTag = NAME_None; //弹道特效标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName HitEffectTag = NAME_None; //受击特效标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double ActorHPAfter = 0.0; //行动者终值生命
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double ActorShieldAfter = 0.0; //行动者终值护盾
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double ActorEnergyAfter = 0.0; //行动者终值能量
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double TargetHPAfter = 0.0; //目标终值生命
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double TargetShieldAfter = 0.0; //目标终值护盾
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double TargetEnergyAfter = 0.0; //目标终值能量
	UPROPERTY(BlueprintReadOnly, Category = "Replay") TArray<FName> TargetStates; //目标终值状态
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bHasActorSnapshot = false; //是否携带行动者快照
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplayUnitSnapshot ActorSnapshot; //行动者权威快照
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bHasTargetSnapshot = false; //是否携带目标快照
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplayUnitSnapshot TargetSnapshot; //目标权威快照
};

//战报剧本里的一条离散事件
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleReplayStep
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 Seq = 0; //步骤序号
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName Type = NAME_None; //步骤类型
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 Round = 0; //所属回合
	UPROPERTY(BlueprintReadOnly, Category = "Replay") EBattleTeam ActorTeam = EBattleTeam::Invalid; //行动者阵营
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName ActorUnitTag = NAME_None; //行动者身份标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName SkillTag = NAME_None; //技能标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName AnimSlot = NAME_None; //语义动画槽位
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName CastEffectTag = NAME_None; //施法特效标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName ProjectileEffectTag = NAME_None; //弹道特效标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName HitEffectTag = NAME_None; //受击特效标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bIsComboHit = false; //是否为连击段
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bIsCounter = false; //是否为反击
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bIsPassive = false; //是否为被动触发
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bHasActorSnapshot = false; //是否携带行动者快照
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplayUnitSnapshot ActorSnapshot; //行动者权威快照
	UPROPERTY(BlueprintReadOnly, Category = "Replay") EBattleTeam TargetTeam = EBattleTeam::Invalid; //目标阵营
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName TargetUnitTag = NAME_None; //目标身份标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 BuffID = 0; //关联Buff主键
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Damage = 0.0; //持续伤害数值
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Heal = 0.0; //持续治疗数值
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bHasTargetSnapshot = false; //是否携带目标快照
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplayUnitSnapshot TargetSnapshot; //目标权威快照
	UPROPERTY(BlueprintReadOnly, Category = "Replay") TArray<FBattleReplayOutcome> Outcomes; //本步骤的结算结果列表
};

//单方阵营的初始或终局信息
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleReplaySide
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Replay") FString DisplayName; //阵营显示名
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bHasCharacter = false; //是否存在主角
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplayUnitSnapshot Character; //主角快照
	UPROPERTY(BlueprintReadOnly, Category = "Replay") bool bHasPet = false; //是否存在伴生灵宠
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplayUnitSnapshot Pet; //灵宠快照
};

//双方阵营的初始或终局信息
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleReplaySides
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplaySide Myself; //我方阵营
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplaySide Enemy; //敌方阵营
};

//权威结算摘要
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleReplayResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Replay") EBattleEndReason EndReason = EBattleEndReason::Error; //结束原因
	UPROPERTY(BlueprintReadOnly, Category = "Replay") EBattleTeam Winner = EBattleTeam::Invalid; //胜方阵营
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 EndRound = 0; //结束回合
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 MaxRound = 0; //回合上限
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 MyselfLivesDelta = 0; //我方扣心数
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 MyselfVictoriesDelta = 0; //我方胜场增量
};

//完整权威战报剧本
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleReplayPacket
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Replay") FString BattleID; //战报编号
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 ProtocolVersion = 1; //协议版本
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int64 Seed = 0; //随机种子
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 RoundCap = 30; //回合上限
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplaySides InitialSides; //开场快照
	UPROPERTY(BlueprintReadOnly, Category = "Replay") TArray<FBattleReplayStep> Steps; //离散步骤流
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplaySides FinalSides; //终局快照
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FBattleReplayResult Result; //权威结算
};

//战报表现反馈
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FBattleReplayFeedback
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName TargetUnitTag = NAME_None; //反馈目标身份标签
	UPROPERTY(BlueprintReadOnly, Category = "Replay") EBattleTeam TargetTeam = EBattleTeam::Invalid; //反馈目标阵营
	UPROPERTY(BlueprintReadOnly, Category = "Replay") EBattleReplayFeedbackKind Kind = EBattleReplayFeedbackKind::Damage; //反馈种类
	UPROPERTY(BlueprintReadOnly, Category = "Replay") double Magnitude = 0.0; //反馈数值
	UPROPERTY(BlueprintReadOnly, Category = "Replay") TArray<FName> SourceFlags; //来源修饰标记
	UPROPERTY(BlueprintReadOnly, Category = "Replay") int32 BuffID = 0; //关联Buff主键
	UPROPERTY(BlueprintReadOnly, Category = "Replay") FName StateTag = NAME_None; //关联状态标签
};

//战报步骤类型名
namespace CleanSoftTissueBattleReplayStepType
{
	inline const FName RoundStart(TEXT("RoundStart")); //回合开始
	inline const FName Action(TEXT("Action")); //行动
	inline const FName StunSkipped(TEXT("StunSkipped")); //眩晕跳过
	inline const FName DotTick(TEXT("DotTick")); //持续效果结算
	inline const FName BuffExpired(TEXT("BuffExpired")); //Buff到期
	inline const FName UnitDied(TEXT("UnitDied")); //单位阵亡
}

//战报JSON解析入口
namespace CleanSoftTissueBattleReplayParser
{
	CLEANSOFTTISSUE_API bool ParsePacket(const FString& JsonBody, FBattleReplayPacket& OutPacket, FString& OutError); //把战报JSON反序列化为结构体
	CLEANSOFTTISSUE_API bool ResolveAnimSlot(FName AnimSlotName, ECleanSoftTissueUnitAnimSlot& OutSlot); //把战报动画槽位名映射为语义槽位枚举
	CLEANSOFTTISSUE_API FBattleResult ToBattleResult(const FBattleReplayResult& InResult); //把战报结算转换为通用战斗结算
}
