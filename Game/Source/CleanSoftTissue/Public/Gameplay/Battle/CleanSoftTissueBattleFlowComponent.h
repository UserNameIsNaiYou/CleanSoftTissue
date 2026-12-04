#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueBattleFlowComponent.generated.h"

class ACameraActor;
class ACleanSoftTissueUnit;
class UDataTable;
struct FSkillConfigRow;

//行动队列
USTRUCT(BlueprintType)
struct FBattleActionQueueEntry
{
	GENERATED_BODY()

	//行动主体
	UPROPERTY(BlueprintReadOnly, Category = "Battle") EBattleTeam BattleTeam = EBattleTeam::Invalid; //行动所属阵营
	UPROPERTY(BlueprintReadOnly, Category = "Battle") TObjectPtr<ACleanSoftTissueUnit> BattleUnit = nullptr; //行动所属单位
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayTag ActionTag; //本次行动的SkillTag
	//行动主体

	//排队参数
	UPROPERTY(BlueprintReadOnly, Category = "Battle") float RemainingTime = 0.0f; //剩余出手时间
	UPROPERTY(BlueprintReadOnly, Category = "Battle") float ActionSpeed = 0.0f; //入队时的行动速度
	UPROPERTY(BlueprintReadOnly, Category = "Battle") int64 Sequence = 0; //入队序号
	UPROPERTY(BlueprintReadOnly, Category = "Battle") bool bImmediate = false; //是否为立即插队行动
	//排队参数
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCleanSoftTissueBattleStarted); //战斗开始
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueBattleRoundChanged, int32, CurrentRound, int32, MaxRound); //回合数变更
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FCleanSoftTissueBattleActionStarted, EBattleTeam, ActorTeam, FName, ActorName, FGameplayTag, ActionTag); //行动开始
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueBattleResultReturned, const FBattleResult&, BattleResult); //战斗结束

//战斗流程
UCLASS(Blueprintable)
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleFlowComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueBattleFlowComponent(); //构造
	virtual void BeginPlay() override; //进入场景时生成舞台相机并锁定视角
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override; //退出时销毁舞台相机
	//生命周期

	//舞台相机与清理控制
	UFUNCTION(BlueprintCallable, Category = "Battle|Stage") void InitializeStage(); //生成正交舞台相机并锁定视角
	UFUNCTION(BlueprintCallable, Category = "Battle|Stage") void ShutdownStage(); //销毁舞台相机
	UFUNCTION(BlueprintCallable, Category = "Battle|Stage") void ClearBattleStage(); //销毁场上单位并重置运行状态
	//舞台相机与清理控制

	//外部接口
	UFUNCTION(BlueprintCallable, Category = "Battle") void TryStartBattle(const FStartBattleData& InStartBattleData); //开始战斗
	UFUNCTION(BlueprintCallable, Category = "Battle") void TryStopBattle(const FString& InAbortReason, EBattleEndReason Reason = EBattleEndReason::Aborted, EBattleTeam Winner = EBattleTeam::Invalid); //停止战斗
	UFUNCTION(BlueprintCallable, Category = "Battle") bool AddActionQueue(EBattleTeam BattleTeam, ACleanSoftTissueUnit* BattleUnit, const FGameplayTag& ActionTag, bool bImmediately, float ActionSpeed); //加入队列
	UFUNCTION(BlueprintCallable, Category = "Battle") void BattleActionFinished(EBattleTeam BattleTeam, ACleanSoftTissueUnit* BattleUnit, const FGameplayTag& ActionTag); //行动结束后回调
	//外部接口

	//战斗事件
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleStarted OnBattleStarted; //战斗开始广播
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleRoundChanged OnBattleRoundChanged; //回合变更广播
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleResultReturned OnBattleResultReturned; //战斗结果广播
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleActionStarted OnBattleActionStarted; //行动开始广播
	//战斗事件

	//Unit与技能配置
	UPROPERTY(EditDefaultsOnly, Category = "Battle|Data") TObjectPtr<UDataTable> TrickTable = nullptr; //招式配置表（DT_Trick），未配时延迟加载默认资产
	UPROPERTY(EditDefaultsOnly, Category = "Battle|Data") TObjectPtr<UDataTable> OccultismTable = nullptr; //秘术配置表（DT_Occultism），未配时延迟加载默认资产
	UPROPERTY(EditAnywhere, Category = "Battle|Unit", meta = (Categories = "Battle.Unit")) TMap<FGameplayTag, TSubclassOf<ACleanSoftTissueUnit>> BattleUnitClasses; //Gameplay --> class
	const FSkillConfigRow* FindSkillRowByTag(const FGameplayTag& SkillTag) const; //按Tag依次以O（1）原生哈希从DT_Trick与DT_Occultism查找技能配置行
	UFUNCTION(BlueprintPure, Category = "Battle|Unit") TSubclassOf<ACleanSoftTissueUnit> ResolveBattleUnitClass(const FGameplayTag& UnitTag) const; //GameplayTag-->类，未配置时向上回退
	UFUNCTION(BlueprintPure, Category = "Battle|Unit") ACleanSoftTissueUnit* FindBattleUnit(const FGameplayTag& UnitTag) const; //精确查找unit
	UFUNCTION(BlueprintPure, Category = "Battle|Unit") void FindBattleUnitsByTag(const FGameplayTag& UnitRootTag, TArray<ACleanSoftTissueUnit*>& OutUnits) const; //找某个GamePlayTag下所有unit
	//Unit与技能配置

private:

	//流程推进
	bool SpawnBattleUnits(const FStartBattleData& InStartBattleData); //生成双方战斗单位并建立对等引用
	bool FindNextAction(int32& OutActionIndex) const; //查找排序最优的行动下标
	void AdvanceRoundStartTurnEffects(); //推进全部存活单位回合开始阶段的回合制GE
	bool ExecuteNextActionQueue(); //推进到下一次行动
	void ReturnBattleResult(EBattleEndReason Reason, EBattleTeam Winner); //结算，保留场上单位
	void ClearPreviousBattle(); //销毁旧单位并复位运行时状态
	//流程推进

	//舞台搭建
	void SpawnStageCamera(); //生成正视XZ平面的2D正交舞台相机
	void SpawnStageBackdrop(); //生成位于角色身后的2D水墨舞台背景板
	void UpdateStageBackdropScale(); //按当前视口宽高比等比铺满水墨背景板
	void HideDefaultStagePawns(); //隐藏GameMode默认生成的DefaultPawn球体
	bool TryBindStageCamera(); //锁定本地玩家视角到舞台相机
	//舞台搭建

	//运行时状态
	UPROPERTY() bool bBattleStart = false; //战斗是否运行
	UPROPERTY(VisibleAnywhere, Category = "Battle|Unit") TMap<FGameplayTag, TObjectPtr<ACleanSoftTissueUnit>> BattleUnits = {}; //units
	UPROPERTY(VisibleAnywhere, Category = "Battle") TArray<FBattleActionQueueEntry> ActionQueue = {}; //行动队列

	UPROPERTY() EBattleTeam CurrentActiveBattleTeam = EBattleTeam::Invalid; //当前行动所属阵营
	UPROPERTY() TObjectPtr<ACleanSoftTissueUnit> CurrentActiveUnit = nullptr; //当前行动所属单位
	UPROPERTY() FGameplayTag CurrentActiveActionTag = FGameplayTag(); //当前正在激活的技能标签

	UPROPERTY() float CurrentDistance = 0.0f; //当前累计路程
	UPROPERTY() int32 CurrentRound = 0; //当前回合
	UPROPERTY() int32 MaxRound = 0; //本场回合上限
	UPROPERTY() int64 NextQueueSequence = 0; //入队序号
	//运行时状态

	//舞台对象
	UPROPERTY(Transient) TObjectPtr<ACameraActor> StageCamera = nullptr; //当前相机
	UPROPERTY(Transient) TObjectPtr<AActor> StageBackdropActor = nullptr; //当前舞台水墨背景板
	FDelegateHandle ViewportResizedHandle = FDelegateHandle(); //视口尺寸变更委托句柄
	//舞台对象
};
