#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "Gameplay/XunDao/XunDaoTypes.h"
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
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCleanSoftTissueBattleFormationUpdated); //队列前补与站位刷新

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
	UFUNCTION(BlueprintCallable, Category = "Battle") void TryStartBattleWithFormation(const TArray<FBattleUnitData>& AllyUnitsFrontToBack, const TArray<FBattleUnitData>& EnemyUnitsFrontToBack, int32 InRoundCap); //按前后顺序开战
	UFUNCTION(BlueprintCallable, Category = "Battle") void TryStopBattle(const FString& InAbortReason, EBattleEndReason Reason = EBattleEndReason::Aborted, EBattleTeam Winner = EBattleTeam::Invalid); //停止战斗
	UFUNCTION(BlueprintCallable, Category = "Battle") bool AddActionQueue(EBattleTeam BattleTeam, ACleanSoftTissueUnit* BattleUnit, const FGameplayTag& ActionTag, bool bImmediately, float ActionSpeed); //加入队列
	UFUNCTION(BlueprintCallable, Category = "Battle") void BattleActionFinished(EBattleTeam BattleTeam, ACleanSoftTissueUnit* BattleUnit, const FGameplayTag& ActionTag); //行动结束后回调
	//外部接口

	//槽位与召唤
	UFUNCTION(BlueprintPure, Category = "Battle|Slot") ACleanSoftTissueUnit* GetFrontAliveUnit(EBattleTeam BattleTeam) const; //取该阵营最前排存活单位
	UFUNCTION(BlueprintPure, Category = "Battle|Slot") ACleanSoftTissueUnit* GetHeroUnit(EBattleTeam BattleTeam) const; //取该阵营主角
	UFUNCTION(BlueprintPure, Category = "Battle|Slot") int32 GetAliveUnitCount(EBattleTeam BattleTeam) const; //取该阵营存活单位数
	UFUNCTION(BlueprintPure, Category = "Battle|Slot") void GetAliveUnits(EBattleTeam BattleTeam, TArray<ACleanSoftTissueUnit*>& OutUnits) const; //按前后顺序取存活单位
	UFUNCTION(BlueprintCallable, Category = "Battle|Slot") ACleanSoftTissueUnit* SummonUnit(EBattleTeam BattleTeam, const FBattleUnitData& UnitData, EXunDaoSummonInsert InsertPosition); //按插入策略生成召唤物
	UFUNCTION(BlueprintCallable, Category = "Battle|Slot") ACleanSoftTissueUnit* SummonUnitByConfigID(EBattleTeam BattleTeam, FName SummonConfigID, EXunDaoSummonInsert InsertPosition); //按角色表行键生成召唤物
	UFUNCTION(BlueprintCallable, Category = "Battle|Slot") void NotifyBattleUnitDied(ACleanSoftTissueUnit* DeadUnit); //单位死亡：出列前补并判胜负
	//槽位与召唤

	//战报采集
	void RecordDamage(ACleanSoftTissueUnit* SourceUnit, ACleanSoftTissueUnit* TargetUnit, double Damage); //累计伤害与承伤
	void RecordLethalBlow(ACleanSoftTissueUnit* KillerUnit, ACleanSoftTissueUnit* VictimUnit, const FString& SkillName); //记录致命一击来源
	UFUNCTION(BlueprintPure, Category = "Battle|Report") FXunDaoBattleReport BuildBattleReport(int32 Floor) const; //结算失败战报
	UFUNCTION(BlueprintPure, Category = "Battle|Report") bool IsHeroUnit(const ACleanSoftTissueUnit* BattleUnit) const; //判断单位是否主角
	//战报采集

	//技能表现
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; //推进震屏衰减与位移回弹
	UFUNCTION(BlueprintCallable, Category = "Battle|Presentation") void AddCameraTrauma(float Amount); //叠加一次震屏创伤值
	UFUNCTION(BlueprintCallable, Category = "Battle|Presentation") void SetCameraShakeEnabled(bool bEnabled); //震屏总开关
	UFUNCTION(BlueprintPure, Category = "Battle|Presentation") bool IsCameraShakeEnabled() const { return bCameraShakeEnabled; } //查询震屏开关
	void RequestHitStop(float Seconds); //冻结参战单位一段时间，制造顿帧
	void ApplyHitFlash(ACleanSoftTissueUnit* TargetUnit, float Seconds); //受击闪白
	void ApplyKnockback(ACleanSoftTissueUnit* TargetUnit, const FVector& Direction, float Distance, float Seconds); //沿指定方向击退
	void PlaySkillPresentation(ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit, int32 Tier, double DamageAmount = 0.0); //按档位播放一整套技能表现
	void SpawnFloatingDamageText(const FVector& WorldLocation, double DamageAmount, bool bCrit); //在世界位置弹出伤害数字
	void EndHitStop(); //顿帧结束，恢复参战单位个体时间
	//技能表现

	//战斗事件
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleStarted OnBattleStarted; //战斗开始广播
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleRoundChanged OnBattleRoundChanged; //回合变更广播
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleResultReturned OnBattleResultReturned; //战斗结果广播
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleActionStarted OnBattleActionStarted; //行动开始广播
	UPROPERTY(BlueprintAssignable, Category = "Battle") FCleanSoftTissueBattleFormationUpdated OnFormationUpdated; //队列前补广播
	//战斗事件

	//Unit与技能配置
	UPROPERTY(EditDefaultsOnly, Category = "Battle|Data") TObjectPtr<UDataTable> TrickTable = nullptr; //招式配置表（DT_Trick），未配时延迟加载默认资产
	UPROPERTY(EditDefaultsOnly, Category = "Battle|Data") TObjectPtr<UDataTable> OccultismTable = nullptr; //秘术配置表（DT_Occultism），未配时延迟加载默认资产
	UPROPERTY(EditDefaultsOnly, Category = "Battle|Data") TObjectPtr<UDataTable> CharacterTable = nullptr; //角色配置表（DT_Character），未配时延迟加载默认资产
	UPROPERTY(EditAnywhere, Category = "Battle|Unit", meta = (Categories = "Battle.Unit")) TMap<FGameplayTag, TSubclassOf<ACleanSoftTissueUnit>> BattleUnitClasses; //Gameplay --> class
	const FSkillConfigRow* FindSkillRowByTag(const FGameplayTag& SkillTag) const; //按Tag依次以O（1）原生哈希从DT_Trick与DT_Occultism查找技能配置行
	UFUNCTION(BlueprintPure, Category = "Battle|Unit") TSubclassOf<ACleanSoftTissueUnit> ResolveBattleUnitClass(const FGameplayTag& UnitTag) const; //GameplayTag-->类，未配置时向上回退
	UFUNCTION(BlueprintPure, Category = "Battle|Unit") ACleanSoftTissueUnit* FindBattleUnit(const FGameplayTag& UnitTag) const; //精确查找unit
	UFUNCTION(BlueprintPure, Category = "Battle|Unit") void FindBattleUnitsByTag(const FGameplayTag& UnitRootTag, TArray<ACleanSoftTissueUnit*>& OutUnits) const; //找某个GamePlayTag下所有unit
	UFUNCTION(BlueprintPure, Category = "Battle") bool IsBattleRunning() const { return bBattleStart; } //战斗是否进行中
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

	//单位生成与槽位
	ACleanSoftTissueUnit* SpawnFormationUnit(EBattleTeam BattleTeam, const FBattleUnitData& UnitData, const FGameplayTag& UnitTag, int32 SlotIndex); //生成一个编队单位并写入槽位
	void PruneDeadSlots(); //把阵亡单位移出槽位并保持连续
	void RefreshSlotLocations(); //按槽位顺序刷新2D站位坐标
	TArray<TObjectPtr<ACleanSoftTissueUnit>>& GetSlotArray(EBattleTeam BattleTeam); //取阵营槽位数组
	const TArray<TObjectPtr<ACleanSoftTissueUnit>>& GetSlotArray(EBattleTeam BattleTeam) const; //取阵营槽位数组只读
	//单位生成与槽位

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
	UPROPERTY(VisibleAnywhere, Category = "Battle|Slot") TArray<TObjectPtr<ACleanSoftTissueUnit>> AllySlots = {}; //我方槽位，下标0为最前排
	UPROPERTY(VisibleAnywhere, Category = "Battle|Slot") TArray<TObjectPtr<ACleanSoftTissueUnit>> EnemySlots = {}; //敌方槽位，下标0为最前排

	UPROPERTY() EBattleTeam CurrentActiveBattleTeam = EBattleTeam::Invalid; //当前行动所属阵营
	UPROPERTY() TObjectPtr<ACleanSoftTissueUnit> CurrentActiveUnit = nullptr; //当前行动所属单位
	UPROPERTY() FGameplayTag CurrentActiveActionTag = FGameplayTag(); //当前正在激活的技能标签

	UPROPERTY() float CurrentDistance = 0.0f; //当前累计路程
	UPROPERTY() int32 CurrentRound = 0; //当前回合
	UPROPERTY() int32 MaxRound = 0; //本场回合上限
	UPROPERTY() int64 NextQueueSequence = 0; //入队序号
	UPROPERTY() int32 NextSummonIndex = 0; //召唤物序号，用于派生唯一身份标签
	//运行时状态

	//战报状态
	UPROPERTY() TMap<FName, double> AllyDamageByName = {}; //我方各单位累计伤害
	UPROPERTY() double HeroDamageTaken = 0.0; //主角累计承伤
	UPROPERTY() FString RecordedKillerName; //致命一击来源单位名
	UPROPERTY() FString RecordedLethalSkillName; //致命一击技能名
	//战报状态

	//舞台对象
	UPROPERTY(Transient) TObjectPtr<ACameraActor> StageCamera = nullptr; //当前相机
	UPROPERTY(Transient) TObjectPtr<AActor> StageBackdropActor = nullptr; //当前舞台水墨背景板
	FDelegateHandle ViewportResizedHandle = FDelegateHandle(); //视口尺寸变更委托句柄
	//舞台对象

	//表现状态
	UPROPERTY() float CameraTrauma = 0.0f; //当前震屏创伤值，按平方衰减
	UPROPERTY() float HitStopRemainingSeconds = 0.0f; //顿帧剩余秒数
	UPROPERTY() bool bCameraShakeEnabled = true; //震屏总开关
	UPROPERTY() TMap<TObjectPtr<ACleanSoftTissueUnit>, FVector> SlotBaseLocations = {}; //各单位槽位基准站位
	UPROPERTY() TMap<TObjectPtr<ACleanSoftTissueUnit>, FVector> KnockbackOffsets = {}; //各单位当前击退偏移
	UPROPERTY() TMap<TObjectPtr<ACleanSoftTissueUnit>, float> KnockbackRemainingSeconds = {}; //各单位击退剩余秒数
	UPROPERTY() TMap<TObjectPtr<ACleanSoftTissueUnit>, float> FlashRemainingSeconds = {}; //各单位闪白剩余秒数
	FTimerHandle HitStopTimerHandle; //顿帧恢复定时器
	float KnockbackTotalSeconds = 0.2f; //最近一次击退的总时长，用于回弹插值
	float HitFlashTotalSeconds = 0.1f; //最近一次闪白的总时长，用于回落插值
	int32 PresentationVariantCounter = 0; //表现变体计数，用于对抗重复习惯化
	UPROPERTY() TArray<TObjectPtr<AActor>> FloatingTextActors = {}; //当前在场上的伤害数字
	//表现状态
};
