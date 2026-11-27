#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueBattleFlowComponent.generated.h"

class ACleanSoftTissueUnit;
class ACleanSoftTissueCharacter;
class ACleanSoftTissuePet;

//某方阵营的主角与宠物
USTRUCT(BlueprintType)
struct FBattleUnitGroup
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Battle") TObjectPtr<ACleanSoftTissueCharacter> Character; //主角
	UPROPERTY(VisibleAnywhere, Category = "Battle") TObjectPtr<ACleanSoftTissuePet> Pet; //宠物
};

//行动队列条目
USTRUCT(BlueprintType)
struct FBattleActionQueueEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Battle") EBattleTeam BattleTeam = EBattleTeam::Invalid; //行动所属阵营
	UPROPERTY(BlueprintReadOnly, Category = "Battle") TObjectPtr<ACleanSoftTissueUnit> BattleUnit = nullptr; //行动所属单位
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayTag ActionTag; //本次行动的实例技能标签
	UPROPERTY(BlueprintReadOnly, Category = "Battle") float RemainingTime = 0.0f; //剩余出手时间
	UPROPERTY(BlueprintReadOnly, Category = "Battle") float ActionSpeed = 0.0f; //入队时的行动速度
	UPROPERTY(BlueprintReadOnly, Category = "Battle") int64 Sequence = 0; //入队序号
};

DECLARE_MULTICAST_DELEGATE(FCleanSoftTissueBattleStarted); //战斗开始
DECLARE_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueBattleRoundChanged, int32, int32); //回合数变更
DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueBattleResultReturned, const FBattleResult&); //战斗结束
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCleanSoftTissueBattleStartedDynamic); //战斗开始动态委托
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueBattleRoundChangedDynamic, int32, CurrentRound, int32, MaxRound); //回合变更动态委托
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueBattleResultReturnedDynamic, const FBattleResult&, BattleResult); //战斗结果动态委托

//战斗流程
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleFlowComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleFlowComponent();

	//战斗接口
	UFUNCTION(BlueprintCallable, Category = "Battle") void TryStartBattle(const FStartBattleData& InStartBattleData); //开始战斗
	UFUNCTION(BlueprintCallable, Category = "Battle") void TryStopBattle(const FString& InAbortReason, EBattleEndReason Reason = EBattleEndReason::Aborted, EBattleTeam Winner = EBattleTeam::Invalid); //停止战斗
	UFUNCTION(BlueprintCallable, Category = "Battle") bool AddActionQueue(EBattleTeam BattleTeam, ACleanSoftTissueUnit* BattleUnit, const FGameplayTag& ActionTag, bool bImmediately, float ActionSpeed); //加入队列
	UFUNCTION(BlueprintCallable, Category = "Battle") void BattleActionFinished(EBattleTeam BattleTeam, ACleanSoftTissueUnit* BattleUnit, const FGameplayTag& ActionTag); //行动结束后回调
	//战斗接口

	//战斗事件
	FCleanSoftTissueBattleStarted OnBattleStarted; //战斗开始广播
	FCleanSoftTissueBattleRoundChanged OnBattleRoundChanged; //回合数变更广播
	FCleanSoftTissueBattleResultReturned OnBattleResultReturned; //战斗结果广播
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleStartedDynamic OnBattleStartedDynamic; //战斗开始动态广播
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleRoundChangedDynamic OnBattleRoundChangedDynamic; //回合变更动态广播
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleResultReturnedDynamic OnBattleResultReturnedDynamic; //战斗结果动态广播
	//战斗事件

	//只读状态与回放查询(供HUD与Lua层读取)
	UFUNCTION(BlueprintCallable, Category = "Battle") bool IsBattleRunning() const;
	UFUNCTION(BlueprintCallable, Category = "Battle") int32 GetCurrentRound() const;
	UFUNCTION(BlueprintCallable, Category = "Battle") int32 GetMaxRound() const;
	UFUNCTION(BlueprintCallable, Category = "Battle") TArray<FBattleActionQueueEntry> GetActionQueueSnapshot() const;
	UFUNCTION(BlueprintCallable, Category = "Battle") bool GetTeamHealthSnapshot(EBattleTeam Team, double& OutCurrentHp, double& OutMaxHp) const;
	UFUNCTION(BlueprintCallable, Category = "Battle") TArray<FBattlePlaybackEvent> GetPlaybackEvents() const;
	UFUNCTION(BlueprintCallable, Category = "Battle") ACleanSoftTissueCharacter* GetTeamCharacter(EBattleTeam Team) const; //获取指定阵营主角单位
	UFUNCTION(BlueprintCallable, Category = "Battle") ACleanSoftTissuePet* GetTeamPet(EBattleTeam Team) const; //获取指定阵营灵宠单位
	UFUNCTION(BlueprintCallable, Category = "Battle") void GetTeamUnits(EBattleTeam Team, TArray<ACleanSoftTissueUnit*>& OutUnits, bool bAliveOnly = true) const; //获取指定阵营当前单位列表(主角与灵宠)
	//只读状态与回放查询

private:

	//内部实现
	UFUNCTION(BlueprintCallable, Category = "Battle") bool SpawnBattleUnits(const FStartBattleData& InStartBattleData); //生成双方战斗单位, 只保存Unit实例
	UFUNCTION(BlueprintCallable, Category = "Battle") bool FindNextAction(int32& OutActionIndex) const; //查找排序最优的行动下标
	UFUNCTION(BlueprintCallable, Category = "Battle") bool ExecuteNextActionQueue(); //进行下一次行动
	UFUNCTION(BlueprintCallable, Category = "Battle") void ReturnBattleResult(EBattleEndReason Reason, EBattleTeam Winner); //结算
	UFUNCTION(BlueprintCallable, Category = "Battle") void ClearPreviousBattle(); //清理上一场战斗残留
	float ComputeTeamQueueProgress(EBattleTeam Team, EBattleTeam ActingTeam) const; //计算阵营在行动条上的归一化进度
	void CapturePendingPlaybackStep(EBattleTeam ActorTeam, ACleanSoftTissueUnit* ActorUnit, const FGameplayTag& ActionTag); //行动激活前缓存双方状态
	void FlushPendingPlaybackStep(); //行动结束后落盘回放条目
	void RecordBattleEndPlaybackEvent(EBattleEndReason Reason, EBattleTeam Winner, int32 EndRound, int32 InMaxRound); //落盘终局回放条目
	//内部实现


	//运行时状态
	UPROPERTY() bool bBattleStart = false; //战斗是否运行

	UPROPERTY() TMap<EBattleTeam, FBattleUnitGroup> BattleUnits; //Key为阵营, Value为主角与宠物
	UPROPERTY(VisibleAnywhere, Category = "Battle") TArray<FBattleActionQueueEntry> ActionQueue; //行动队列, 每条行动自带阵营, 单位与技能标签

	UPROPERTY() EBattleTeam CurrentActiveBattleTeam = EBattleTeam::Invalid; //当前行动所属阵营
	UPROPERTY() TObjectPtr<ACleanSoftTissueUnit> CurrentActiveUnit = nullptr; //当前行动所属单位
	UPROPERTY() FGameplayTag CurrentActiveActionTag; //当前正在激活的技能标签

	UPROPERTY() float CurrentDistance = 0.0f; //当前累计路程
	UPROPERTY() int32 CurrentRound = 0; //当前回合
	UPROPERTY() int32 MaxRound = 0; //本场回合上限

	UPROPERTY() int64 NextQueueSequence = 0; //下一条行动的入队序号
	UPROPERTY() TArray<FBattlePlaybackEvent> PlaybackEvents; //本场战斗记录的真实步进序列
	bool bHasPendingPlaybackStep = false; //是否存在待落盘的行动记录
	FBattlePlaybackEvent PendingPlaybackStep; //正在执行的行动记录缓存
	double PendingTargetHpBefore = 0.0; //行动激活前受击方血量
	//运行时状态
};
