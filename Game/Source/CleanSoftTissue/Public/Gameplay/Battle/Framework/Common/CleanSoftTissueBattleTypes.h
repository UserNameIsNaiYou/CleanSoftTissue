#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueBattleTypes.generated.h"

//战斗规则
namespace CleanSoftTissueBattleRule
{
	constexpr float RoundDistance = 10000.0f; //每回合总路程
	constexpr int32 MaxRoundLimit = 30; //回合上限
	constexpr int32 BattleTeamCount = 2; //固定战斗阵营数量
}

//战斗阵营, 输入数组下标与该枚举一一对应
UENUM(BlueprintType)
enum class EBattleTeam : uint8
{
	Myself = 0 UMETA(DisplayName = "我方队伍"),
	Enemy = 1 UMETA(DisplayName = "敌方队伍"),
	Invalid = 2 UMETA(DisplayName = "无效队伍"),
};

//战斗结束原因
UENUM(BlueprintType)
enum class EBattleEndReason : uint8
{
	Error UMETA(DisplayName = "战斗异常"),
	Success UMETA(DisplayName = "战斗胜利"),
	Fail UMETA(DisplayName = "战斗失败"),
	Timeout UMETA(DisplayName = "战斗超时"),
	Aborted UMETA(DisplayName = "战斗中断"),
};

//普通攻击结果, 当前必中且无随机判定
USTRUCT(BlueprintType)
struct FBattleMainAttackResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Battle") bool bHit = true; //是否命中
	UPROPERTY(BlueprintReadOnly, Category = "Battle") double Damage = 0; //本次伤害值
};

//战斗输入属性
USTRUCT(BlueprintType)
struct FBattleAttributeValues
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double Attack = 600; //攻击力
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double Defense = 300; //防御力
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double MaxHp = 20000; //最大生命值
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double Speed = 100; //速度
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double FinalBonus = 0; //最终增伤
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double FinalReduction = 0; //最终减伤
};

//一方战斗输入, 移除BattleUnitClass, 改由SpineTag沿总表父级链解析骨骼, 实体类由阵营固定映射
USTRUCT(BlueprintType)
struct FBattleTeamData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName UnitName; //显示名
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FGameplayTag CharacterTag; //角色类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FBattleAttributeValues Attributes; //进战斗最终属性
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FGameplayTag PetTag; //宠物类型
};

//双方战斗输入
USTRUCT(BlueprintType)
struct FStartBattleData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TMap<EBattleTeam, FBattleTeamData> TeamDatas; //Key为阵营, Value为该阵营输入
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 RoundCap = 30; //回合上限, 最大为30
};

//战斗结算摘要
USTRUCT(BlueprintType)
struct FBattleResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Battle") EBattleEndReason Reason = EBattleEndReason::Error; //结束原因
	UPROPERTY(BlueprintReadWrite, Category = "Battle") EBattleTeam Winner = EBattleTeam::Invalid; //胜方阵营
	UPROPERTY(BlueprintReadWrite, Category = "Battle") int32 EndRound = 0; //结束回合
	UPROPERTY(BlueprintReadWrite, Category = "Battle") int32 MaxRound = 0; //回合上限
};

//战斗流程单步回放快照, 供HUD回放真实行动与血量变化
USTRUCT(BlueprintType)
struct FBattlePlaybackEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Battle") int32 StepIndex = 0; //事件序号
	UPROPERTY(BlueprintReadOnly, Category = "Battle") int32 Round = 0; //当前回合
	UPROPERTY(BlueprintReadOnly, Category = "Battle") int32 MaxRound = 0; //回合上限
	UPROPERTY(BlueprintReadOnly, Category = "Battle") EBattleTeam ActorTeam = EBattleTeam::Invalid; //出手阵营
	UPROPERTY(BlueprintReadOnly, Category = "Battle") EBattleTeam TargetTeam = EBattleTeam::Invalid; //受击阵营
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FName ActorName; //出手单位显示名
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayTag ActionTag; //本次触发行动标签
	UPROPERTY(BlueprintReadOnly, Category = "Battle") double DamageDealt = 0.0; //本次实际造成的伤害
	UPROPERTY(BlueprintReadOnly, Category = "Battle") double MyselfHp = 0.0; //本步结束时我方当前血量
	UPROPERTY(BlueprintReadOnly, Category = "Battle") double MyselfMaxHp = 0.0; //我方最大血量
	UPROPERTY(BlueprintReadOnly, Category = "Battle") double EnemyHp = 0.0; //本步结束时敌方当前血量
	UPROPERTY(BlueprintReadOnly, Category = "Battle") double EnemyMaxHp = 0.0; //敌方最大血量
	UPROPERTY(BlueprintReadOnly, Category = "Battle") float MyselfQueueProgress = 0.0f; //我方行动条归一化进度
	UPROPERTY(BlueprintReadOnly, Category = "Battle") float EnemyQueueProgress = 0.0f; //敌方行动条归一化进度
	UPROPERTY(BlueprintReadOnly, Category = "Battle") bool bIsBattleEnd = false; //是否为终局事件
	UPROPERTY(BlueprintReadOnly, Category = "Battle") EBattleEndReason EndReason = EBattleEndReason::Error; //终局原因
	UPROPERTY(BlueprintReadOnly, Category = "Battle") EBattleTeam Winner = EBattleTeam::Invalid; //胜方阵营
};
