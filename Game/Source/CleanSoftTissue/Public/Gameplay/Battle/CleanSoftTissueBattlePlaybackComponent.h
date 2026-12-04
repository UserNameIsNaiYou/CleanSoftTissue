#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Gameplay/Battle/CleanSoftTissueBattleReplayTypes.h"
#include "CleanSoftTissueBattlePlaybackComponent.generated.h"

class ACleanSoftTissueBattleEffectActor;
class ACleanSoftTissueUnit;
class UCleanSoftTissueBattleStageComponent;

//播放开始通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCleanSoftTissuePlaybackStarted);

//回合变更通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissuePlaybackRoundChanged, int32, CurrentRound, int32, MaxRound);

//步骤开始通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCleanSoftTissuePlaybackActionStarted, const FBattleReplayStep&, Step);

//单位权威快照通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCleanSoftTissuePlaybackUnitSnapshot, const FBattleReplayUnitSnapshot&, Snapshot);

//表现反馈通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCleanSoftTissuePlaybackFeedback, const FBattleReplayFeedback&, Feedback);

//播放结束通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCleanSoftTissuePlaybackFinished, const FBattleResult&, BattleResult);

//播放失败通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCleanSoftTissuePlaybackFailed, const FString&, ErrorMessage);

//纯战报演出播放器：按战报步骤驱动Spine动作，特效与数值快照，支持倍速，暂停与跳过
UCLASS(ClassGroup = (Battle), meta = (BlueprintSpawnableComponent))
class CLEANSOFTTISSUE_API UCleanSoftTissueBattlePlaybackComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueBattlePlaybackComponent(); //构造
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; //推进演出时间轴
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override; //销毁前解绑动画回调
	//生命周期

	//依赖装配
	void SetStageComponent(UCleanSoftTissueBattleStageComponent* InStageComponent); //绑定舞台组件
	//依赖装配

	//播放控制
	UFUNCTION(BlueprintCallable, Category = "Battle|Playback") bool PlayReplay(const FBattleReplayPacket& Packet); //开始播放一份战报
	UFUNCTION(BlueprintCallable, Category = "Battle|Playback") void StopPlayback(); //中止播放并解绑回调
	UFUNCTION(BlueprintCallable, Category = "Battle|Playback") void SkipToEnd(); //跳过演出直达结算
	UFUNCTION(BlueprintCallable, Category = "Battle|Playback") void NotifyPlaybackFailed(const FString& ErrorMessage); //通知播放失败
	UFUNCTION(BlueprintCallable, Category = "Battle|Playback") void SetPlaybackSpeed(float InSpeed); //设置演出倍速
	UFUNCTION(BlueprintCallable, Category = "Battle|Playback") void CyclePlaybackSpeed(); //在1x，2x与3x之间循环切换倍速
	UFUNCTION(BlueprintPure, Category = "Battle|Playback") float GetPlaybackSpeed() const; //查询当前倍速
	UFUNCTION(BlueprintCallable, Category = "Battle|Playback") void SetPlaybackPaused(bool bInPaused); //暂停或继续演出
	UFUNCTION(BlueprintCallable, Category = "Battle|Playback") void TogglePlaybackPaused(); //切换暂停状态
	UFUNCTION(BlueprintPure, Category = "Battle|Playback") bool IsPlaybackPaused() const; //查询是否处于暂停
	UFUNCTION(BlueprintPure, Category = "Battle|Playback") bool IsPlaying() const; //查询是否正在播放
	UFUNCTION(BlueprintPure, Category = "Battle|Playback") int32 GetCurrentRound() const; //查询当前回合
	UFUNCTION(BlueprintPure, Category = "Battle|Playback") int32 GetMaxRound() const; //查询回合上限
	UFUNCTION(BlueprintPure, Category = "Battle|Playback") bool GetUnitSnapshot(FName UnitTag, FBattleReplayUnitSnapshot& OutSnapshot) const; //查询指定单位的最新权威快照
	//播放控制

	//播放事件
	UPROPERTY(BlueprintAssignable, Category = "Battle|Playback") FCleanSoftTissuePlaybackStarted OnPlaybackStarted; //播放开始广播
	UPROPERTY(BlueprintAssignable, Category = "Battle|Playback") FCleanSoftTissuePlaybackRoundChanged OnRoundChanged; //回合变更广播
	UPROPERTY(BlueprintAssignable, Category = "Battle|Playback") FCleanSoftTissuePlaybackActionStarted OnActionStarted; //步骤开始广播
	UPROPERTY(BlueprintAssignable, Category = "Battle|Playback") FCleanSoftTissuePlaybackUnitSnapshot OnUnitSnapshot; //单位权威快照广播
	UPROPERTY(BlueprintAssignable, Category = "Battle|Playback") FCleanSoftTissuePlaybackFeedback OnFeedback; //表现反馈广播
	UPROPERTY(BlueprintAssignable, Category = "Battle|Playback") FCleanSoftTissuePlaybackFinished OnPlaybackFinished; //播放结束广播
	UPROPERTY(BlueprintAssignable, Category = "Battle|Playback") FCleanSoftTissuePlaybackFailed OnPlaybackFailed; //播放失败广播
	//播放事件

private:

	//演出阶段
	enum class EPlaybackPhase : uint8
	{
		Idle, //空闲
		WaitHitFrame, //等待打击帧
		WaitDelay, //等待延时
	};
	//演出阶段

	//步骤推进
	void BeginCurrentStep(); //开始当前步骤的演出
	void CompleteCurrentStep(); //结束当前步骤并推进到下一步
	void FinishPlayback(); //播完全部步骤并广播结算
	void QueueDelay(float Seconds); //进入延时等待
	//步骤推进

	//表现驱动
	bool StartActionAnimation(const FBattleReplayStep& Step, ACleanSoftTissueUnit* ActorUnit); //播放行动动画并等待打击帧
	void ApplyStepOutcomes(const FBattleReplayStep& Step); //在打击帧落地全部结算结果
	void ApplyStepSnapshots(const FBattleReplayStep& Step); //应用步骤携带的权威快照
	void ApplySnapshot(const FBattleReplayUnitSnapshot& Snapshot); //应用并广播单位权威快照
	void ApplySidesSnapshots(const FBattleReplaySides& Sides); //应用并广播双方快照
	void EmitOutcomeFeedbacks(const FBattleReplayOutcome& Outcome); //按结算结果派发表现反馈
	void EmitFeedback(FName TargetUnitTag, EBattleTeam TargetTeam, EBattleReplayFeedbackKind Kind, double Magnitude,
		const TArray<FName>& SourceFlags, int32 BuffID, FName StateTag); //派发单条表现反馈
	void SpawnEffect(FName EffectTag, ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit); //生成一条舞台特效
	void PlayHitReaction(ACleanSoftTissueUnit* TargetUnit); //播放受击动作
	void PlayDeathAnimation(ACleanSoftTissueUnit* DeadUnit); //播放死亡动作并定格末帧
	ACleanSoftTissueUnit* FindUnit(FName UnitTag) const; //按身份标签查找场上单位
	void UnbindAnimationCallbacks(); //解绑动画回调
	void ApplySpeedAndPauseToStage(); //把倍速与暂停同步到全部单位与特效
	//表现驱动

	//动画回调
	void HandleAnimationEvent(FName EventName); //承接Spine内嵌事件
	void HandleAnimationFinished(FName AnimationName); //承接动作播完通知
	//动画回调

	//运行时状态
	UPROPERTY() TWeakObjectPtr<UCleanSoftTissueBattleStageComponent> StageComponent = nullptr; //舞台组件弱引用
	UPROPERTY() FBattleReplayPacket CurrentPacket; //当前战报
	UPROPERTY() TMap<FName, FBattleReplayUnitSnapshot> UnitSnapshots = {}; //单位最新权威快照
	TArray<TWeakObjectPtr<ACleanSoftTissueBattleEffectActor>> ActiveEffects; //场上特效
	int32 NextStepIndex = 0; //下一步下标
	int32 CurrentRound = 1; //当前回合
	int32 MaxRound = 30; //回合上限
	EPlaybackPhase Phase = EPlaybackPhase::Idle; //当前演出阶段
	float DelayRemaining = 0.0f; //剩余延时
	float SafetyRemaining = 0.0f; //动画兜底剩余时间
	bool bPlaying = false; //是否正在播放
	bool bPaused = false; //是否处于暂停
	bool bHitFrameApplied = false; //当前步骤是否已落地结算
	float PlaybackSpeed = 1.0f; //当前倍速
	TWeakObjectPtr<ACleanSoftTissueUnit> PendingActorUnit = nullptr; //等待打击帧的行动者
	//运行时状态
};
