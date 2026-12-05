#include "Gameplay/Battle/CleanSoftTissueBattlePlaybackComponent.h"

#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/CleanSoftTissueBattleStageComponent.h"
#include "Gameplay/Battle/Framework/Visual/CleanSoftTissueBattleEffectActor.h"
#include "GameplayTagContainer.h"

namespace CleanSoftTissueBattlePlaybackComponentPrivate
{
	const FName HitFrameEventName(TEXT("show")); //Spine内嵌打击帧事件名
	constexpr float RoundStartDelaySeconds = 0.25f; //回合开始演出停留
	constexpr float StunSkippedDelaySeconds = 0.55f; //眩晕跳过演出停留
	constexpr float DotTickDelaySeconds = 0.45f; //持续效果结算演出停留
	constexpr float BuffExpiredDelaySeconds = 0.05f; //Buff到期演出停留
	constexpr float DeathDelaySeconds = 1.2f; //阵亡演出停留
	constexpr float PassiveDelaySeconds = 0.45f; //被动触发演出停留
	constexpr float ActionCompleteDelaySeconds = 0.12f; //动作播完后的衔接停留
	constexpr float ActionFallbackDelaySeconds = 0.45f; //无骨骼表现时的兜底停留
	constexpr float AnimationSafetySeconds = 8.0f; //等待打击帧的兜底超时
}

//*******************************************************************生命周期*******************************************************************//
//构造带Tick的演出播放器
UCleanSoftTissueBattlePlaybackComponent::UCleanSoftTissueBattlePlaybackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

//推进演出时间轴
void UCleanSoftTissueBattlePlaybackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bPlaying || bPaused)
	{
		return;
	}

	const float ScaledDelta = DeltaTime * PlaybackSpeed;
	if (Phase == EPlaybackPhase::WaitDelay)
	{
		DelayRemaining -= ScaledDelta;
		if (DelayRemaining <= 0.0f)
		{
			Phase = EPlaybackPhase::Idle;
			CompleteCurrentStep();
		}
		return;
	}

	if (Phase == EPlaybackPhase::WaitHitFrame)
	{
		SafetyRemaining -= ScaledDelta;
		if (SafetyRemaining <= 0.0f)
		{
			//无show事件的骨骼以兜底超时落地结算，保证演出永不卡死
			if (!bHitFrameApplied && CurrentPacket.Steps.IsValidIndex(NextStepIndex))
			{
				bHitFrameApplied = true;
				ApplyStepOutcomes(CurrentPacket.Steps[NextStepIndex]);
			}
			UnbindAnimationCallbacks();
			Phase = EPlaybackPhase::Idle;
			CompleteCurrentStep();
		}
	}
}

//销毁前解绑动画回调
void UCleanSoftTissueBattlePlaybackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindAnimationCallbacks();
	Super::EndPlay(EndPlayReason);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************依赖装配*******************************************************************//
//绑定舞台组件
void UCleanSoftTissueBattlePlaybackComponent::SetStageComponent(UCleanSoftTissueBattleStageComponent* InStageComponent)
{
	StageComponent = InStageComponent;
}
//*******************************************************************依赖装配*******************************************************************//


//*******************************************************************播放控制*******************************************************************//
//开始播放一份战报
bool UCleanSoftTissueBattlePlaybackComponent::PlayReplay(const FBattleReplayPacket& Packet)
{
	if (Packet.Steps.IsEmpty())
	{
		NotifyPlaybackFailed(TEXT("battle replay has no step"));
		return false;
	}

	UnbindAnimationCallbacks();
	CurrentPacket = Packet;
	NextStepIndex = 0;
	CurrentRound = 1;
	MaxRound = FMath::Max(1, Packet.RoundCap);
	UnitSnapshots.Reset();
	bPlaying = true;
	bPaused = false;
	PlaybackSpeed = 1.0f;
	bHitFrameApplied = false;
	Phase = EPlaybackPhase::Idle;
	DelayRemaining = 0.0f;

	ApplySidesSnapshots(Packet.InitialSides);
	ApplySpeedAndPauseToStage();

	OnPlaybackStarted.Broadcast();
	OnRoundChanged.Broadcast(CurrentRound, MaxRound);
	BeginCurrentStep();
	return true;
}

//中止播放并解绑回调
void UCleanSoftTissueBattlePlaybackComponent::StopPlayback()
{
	UnbindAnimationCallbacks();
	bPlaying = false;
	bPaused = false;
	bHitFrameApplied = false;
	Phase = EPlaybackPhase::Idle;
	DelayRemaining = 0.0f;
}

//跳过演出直达结算
void UCleanSoftTissueBattlePlaybackComponent::SkipToEnd()
{
	if (!bPlaying)
	{
		return;
	}
	UnbindAnimationCallbacks();
	Phase = EPlaybackPhase::Idle;
	ApplySidesSnapshots(CurrentPacket.FinalSides);
	FinishPlayback();
}

//通知播放失败
void UCleanSoftTissueBattlePlaybackComponent::NotifyPlaybackFailed(const FString& ErrorMessage)
{
	StopPlayback();
	print(Battle, Error, TEXT("UCleanSoftTissueBattlePlaybackComponent::NotifyPlaybackFailed reason=%s"), *ErrorMessage);
	OnPlaybackFailed.Broadcast(ErrorMessage);
}

//设置演出倍速
void UCleanSoftTissueBattlePlaybackComponent::SetPlaybackSpeed(float InSpeed)
{
	PlaybackSpeed = FMath::Clamp(InSpeed, 0.25f, 8.0f);
	ApplySpeedAndPauseToStage();
}

//在1x，2x与3x之间循环切换倍速
void UCleanSoftTissueBattlePlaybackComponent::CyclePlaybackSpeed()
{
	if (PlaybackSpeed < 1.5f)
	{
		SetPlaybackSpeed(2.0f);
	}
	else if (PlaybackSpeed < 2.5f)
	{
		SetPlaybackSpeed(3.0f);
	}
	else
	{
		SetPlaybackSpeed(1.0f);
	}
}

//查询当前倍速
float UCleanSoftTissueBattlePlaybackComponent::GetPlaybackSpeed() const
{
	return PlaybackSpeed;
}

//暂停或继续演出
void UCleanSoftTissueBattlePlaybackComponent::SetPlaybackPaused(bool bInPaused)
{
	bPaused = bInPaused;
	ApplySpeedAndPauseToStage();
}

//切换暂停状态
void UCleanSoftTissueBattlePlaybackComponent::TogglePlaybackPaused()
{
	SetPlaybackPaused(!bPaused);
}

//查询是否处于暂停
bool UCleanSoftTissueBattlePlaybackComponent::IsPlaybackPaused() const
{
	return bPaused;
}

//查询是否正在播放
bool UCleanSoftTissueBattlePlaybackComponent::IsPlaying() const
{
	return bPlaying;
}

//查询当前回合
int32 UCleanSoftTissueBattlePlaybackComponent::GetCurrentRound() const
{
	return CurrentRound;
}

//查询回合上限
int32 UCleanSoftTissueBattlePlaybackComponent::GetMaxRound() const
{
	return MaxRound;
}

//查询指定单位的最新权威快照
bool UCleanSoftTissueBattlePlaybackComponent::GetUnitSnapshot(FName UnitTag, FBattleReplayUnitSnapshot& OutSnapshot) const
{
	if (const FBattleReplayUnitSnapshot* FoundSnapshot = UnitSnapshots.Find(UnitTag))
	{
		OutSnapshot = *FoundSnapshot;
		return true;
	}
	return false;
}
//*******************************************************************播放控制*******************************************************************//


//*******************************************************************步骤推进*******************************************************************//
//开始当前步骤的演出
void UCleanSoftTissueBattlePlaybackComponent::BeginCurrentStep()
{
	if (!bPlaying)
	{
		return;
	}
	if (!CurrentPacket.Steps.IsValidIndex(NextStepIndex))
	{
		FinishPlayback();
		return;
	}

	const FBattleReplayStep& Step = CurrentPacket.Steps[NextStepIndex];
	bHitFrameApplied = false;
	if (Step.Round > 0 && Step.Round != CurrentRound)
	{
		CurrentRound = Step.Round;
		OnRoundChanged.Broadcast(CurrentRound, MaxRound);
	}

	using namespace CleanSoftTissueBattlePlaybackComponentPrivate;
	if (Step.Type == CleanSoftTissueBattleReplayStepType::RoundStart)
	{
		ApplyStepSnapshots(Step);
		QueueDelay(RoundStartDelaySeconds);
		return;
	}

	if (Step.Type == CleanSoftTissueBattleReplayStepType::StunSkipped)
	{
		OnActionStarted.Broadcast(Step);
		ApplyStepSnapshots(Step);
		TArray<FName> SkippedFlags;
		SkippedFlags.Add(TEXT("Battle.CueFlag.StunSkipped"));
		EmitFeedback(Step.ActorUnitTag, Step.ActorTeam, EBattleReplayFeedbackKind::StunSkipped, 0.0, SkippedFlags, 0, NAME_None);
		QueueDelay(StunSkippedDelaySeconds);
		return;
	}

	if (Step.Type == CleanSoftTissueBattleReplayStepType::DotTick)
	{
		ApplyStepSnapshots(Step);
		TArray<FName> DotFlags;
		DotFlags.Add(TEXT("Battle.CueFlag.Dot"));
		if (Step.Damage > 0.0)
		{
			EmitFeedback(Step.TargetUnitTag, Step.TargetTeam, EBattleReplayFeedbackKind::Damage, Step.Damage, DotFlags, Step.BuffID, NAME_None);
		}
		if (Step.Heal > 0.0)
		{
			EmitFeedback(Step.TargetUnitTag, Step.TargetTeam, EBattleReplayFeedbackKind::Heal, Step.Heal, DotFlags, Step.BuffID, NAME_None);
		}
		QueueDelay(DotTickDelaySeconds);
		return;
	}

	if (Step.Type == CleanSoftTissueBattleReplayStepType::BuffExpired)
	{
		ApplyStepSnapshots(Step);
		QueueDelay(BuffExpiredDelaySeconds);
		return;
	}

	if (Step.Type == CleanSoftTissueBattleReplayStepType::UnitDied)
	{
		OnActionStarted.Broadcast(Step);
		ApplyStepSnapshots(Step);
		PlayDeathAnimation(FindUnit(Step.ActorUnitTag));
		QueueDelay(DeathDelaySeconds);
		return;
	}

	//行动步骤
	OnActionStarted.Broadcast(Step);

	ACleanSoftTissueUnit* ActorUnit = FindUnit(Step.ActorUnitTag);
	ACleanSoftTissueUnit* PrimaryTarget = Step.Outcomes.IsEmpty() ? nullptr : FindUnit(Step.Outcomes[0].TargetUnitTag);
	SpawnEffect(Step.CastEffectTag, ActorUnit, PrimaryTarget);
	SpawnEffect(Step.ProjectileEffectTag, ActorUnit, PrimaryTarget);

	if (Step.bIsPassive || Step.AnimSlot.IsNone() || !ActorUnit)
	{
		ApplyStepOutcomes(Step);
		QueueDelay(PassiveDelaySeconds);
		return;
	}

	if (!StartActionAnimation(Step, ActorUnit))
	{
		ApplyStepOutcomes(Step);
		QueueDelay(ActionFallbackDelaySeconds);
		return;
	}

	Phase = EPlaybackPhase::WaitHitFrame;
	SafetyRemaining = AnimationSafetySeconds;
}

//结束当前步骤并推进到下一步
void UCleanSoftTissueBattlePlaybackComponent::CompleteCurrentStep()
{
	if (!bPlaying)
	{
		return;
	}
	++NextStepIndex;
	BeginCurrentStep();
}

//播完全部步骤并广播结算
void UCleanSoftTissueBattlePlaybackComponent::FinishPlayback()
{
	bPlaying = false;
	bPaused = false;
	bHitFrameApplied = false;
	Phase = EPlaybackPhase::Idle;
	UnbindAnimationCallbacks();
	ApplySpeedAndPauseToStage();
	OnPlaybackFinished.Broadcast(CleanSoftTissueBattleReplayParser::ToBattleResult(CurrentPacket.Result));
}

//进入延时等待
void UCleanSoftTissueBattlePlaybackComponent::QueueDelay(float Seconds)
{
	DelayRemaining = FMath::Max(0.0f, Seconds);
	Phase = EPlaybackPhase::WaitDelay;
}
//*******************************************************************步骤推进*******************************************************************//


//*******************************************************************表现驱动*******************************************************************//
//播放行动动画并等待打击帧
bool UCleanSoftTissueBattlePlaybackComponent::StartActionAnimation(const FBattleReplayStep& Step, ACleanSoftTissueUnit* ActorUnit)
{
	UCleanSoftTissueUnitVisualComponent* VisualComponent = ActorUnit ? ActorUnit->GetVisualComponent() : nullptr;
	ECleanSoftTissueUnitAnimSlot AnimSlot = ECleanSoftTissueUnitAnimSlot::Attack;
	if (!VisualComponent || !CleanSoftTissueBattleReplayParser::ResolveAnimSlot(Step.AnimSlot, AnimSlot))
	{
		return false;
	}

	UnbindAnimationCallbacks();
	VisualComponent->OnAnimationEvent.AddUObject(this, &UCleanSoftTissueBattlePlaybackComponent::HandleAnimationEvent);
	VisualComponent->OnAnimationFinished.AddUObject(this, &UCleanSoftTissueBattlePlaybackComponent::HandleAnimationFinished);
	PendingActorUnit = ActorUnit;

	if (!VisualComponent->PlaySemanticAnimation(AnimSlot, false))
	{
		UnbindAnimationCallbacks();
		return false;
	}
	VisualComponent->SetPlaybackRate(PlaybackSpeed);
	VisualComponent->SetAnimationPaused(bPaused);
	return true;
}

//在打击帧落地全部结算结果
void UCleanSoftTissueBattlePlaybackComponent::ApplyStepOutcomes(const FBattleReplayStep& Step)
{
	ACleanSoftTissueUnit* ActorUnit = FindUnit(Step.ActorUnitTag);
	for (const FBattleReplayOutcome& Outcome : Step.Outcomes)
	{
		ACleanSoftTissueUnit* TargetUnit = FindUnit(Outcome.TargetUnitTag);
		if (Outcome.bHit)
		{
			const FName ResolvedHitEffectTag = Outcome.HitEffectTag.IsNone() ? Step.HitEffectTag : Outcome.HitEffectTag;
			SpawnEffect(ResolvedHitEffectTag, ActorUnit, TargetUnit);
			if (TargetUnit)
			{
				PlayHitReaction(TargetUnit);
			}
		}
		if (Outcome.bHasActorSnapshot)
		{
			ApplySnapshot(Outcome.ActorSnapshot);
		}
		if (Outcome.bHasTargetSnapshot)
		{
			ApplySnapshot(Outcome.TargetSnapshot);
		}
		EmitOutcomeFeedbacks(Outcome);
	}
	//步骤级快照代表行动结束状态，最后统一应用一次，避免早于充能的结果快照回退数值
	if (Step.bHasActorSnapshot)
	{
		ApplySnapshot(Step.ActorSnapshot);
	}
	if (Step.bHasTargetSnapshot)
	{
		ApplySnapshot(Step.TargetSnapshot);
	}
}

//应用步骤携带的权威快照
void UCleanSoftTissueBattlePlaybackComponent::ApplyStepSnapshots(const FBattleReplayStep& Step)
{
	if (Step.bHasActorSnapshot)
	{
		ApplySnapshot(Step.ActorSnapshot);
	}
	if (Step.bHasTargetSnapshot)
	{
		ApplySnapshot(Step.TargetSnapshot);
	}
}

//应用并广播单位权威快照
void UCleanSoftTissueBattlePlaybackComponent::ApplySnapshot(const FBattleReplayUnitSnapshot& Snapshot)
{
	if (Snapshot.UnitTag.IsNone())
	{
		return;
	}
	UnitSnapshots.Add(Snapshot.UnitTag, Snapshot);
	OnUnitSnapshot.Broadcast(Snapshot);
}

//应用并广播双方快照
void UCleanSoftTissueBattlePlaybackComponent::ApplySidesSnapshots(const FBattleReplaySides& Sides)
{
	for (const FBattleReplaySide* Side : { &Sides.Myself, &Sides.Enemy })
	{
		if (Side->bHasCharacter)
		{
			ApplySnapshot(Side->Character);
		}
		if (Side->bHasPet)
		{
			ApplySnapshot(Side->Pet);
		}
	}
}

//按结算结果派发表现反馈
void UCleanSoftTissueBattlePlaybackComponent::EmitOutcomeFeedbacks(const FBattleReplayOutcome& Outcome)
{
	if (Outcome.Damage > 0.0)
	{
		EmitFeedback(Outcome.TargetUnitTag, Outcome.TargetTeam, EBattleReplayFeedbackKind::Damage, Outcome.Damage, Outcome.SourceFlags, 0, NAME_None);
	}
	if (Outcome.bDodged)
	{
		EmitFeedback(Outcome.TargetUnitTag, Outcome.TargetTeam, EBattleReplayFeedbackKind::Dodge, 0.0, Outcome.SourceFlags, 0, NAME_None);
	}
	if (Outcome.Heal > 0.0)
	{
		EmitFeedback(Outcome.TargetUnitTag, Outcome.TargetTeam, EBattleReplayFeedbackKind::Heal, Outcome.Heal, Outcome.SourceFlags, 0, NAME_None);
	}
	if (Outcome.ShieldGain > 0.0)
	{
		EmitFeedback(Outcome.TargetUnitTag, Outcome.TargetTeam, EBattleReplayFeedbackKind::Shield, Outcome.ShieldGain, Outcome.SourceFlags, 0, NAME_None);
	}
	if (!FMath::IsNearlyZero(Outcome.EnergyDelta))
	{
		EmitFeedback(Outcome.TargetUnitTag, Outcome.TargetTeam, EBattleReplayFeedbackKind::Energy, Outcome.EnergyDelta, Outcome.SourceFlags, 0, NAME_None);
	}
	if (Outcome.bStunned)
	{
		EmitFeedback(Outcome.TargetUnitTag, Outcome.TargetTeam, EBattleReplayFeedbackKind::Stun, 0.0, Outcome.SourceFlags, 0, NAME_None);
	}
	for (const FBattleReplayAppliedBuff& AppliedBuff : Outcome.Buffs)
	{
		if (AppliedBuff.StateTag == TEXT("Battle.State.Stunned"))
		{
			continue;
		}
		EmitFeedback(Outcome.TargetUnitTag, Outcome.TargetTeam, EBattleReplayFeedbackKind::Buff, AppliedBuff.Magnitude,
			Outcome.SourceFlags, AppliedBuff.BuffID, AppliedBuff.StateTag);
	}
}

//派发单条表现反馈
void UCleanSoftTissueBattlePlaybackComponent::EmitFeedback(FName TargetUnitTag, EBattleTeam TargetTeam, EBattleReplayFeedbackKind Kind,
	double Magnitude, const TArray<FName>& SourceFlags, int32 BuffID, FName StateTag)
{
	FBattleReplayFeedback Feedback;
	Feedback.TargetUnitTag = TargetUnitTag;
	Feedback.TargetTeam = TargetTeam;
	Feedback.Kind = Kind;
	Feedback.Magnitude = Magnitude;
	Feedback.SourceFlags = SourceFlags;
	Feedback.BuffID = BuffID;
	Feedback.StateTag = StateTag;
	OnFeedback.Broadcast(Feedback);
}

//生成一条舞台特效
void UCleanSoftTissueBattlePlaybackComponent::SpawnEffect(FName EffectTag, ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit)
{
	if (EffectTag.IsNone())
	{
		return;
	}
	const FGameplayTag ResolvedTag = FGameplayTag::RequestGameplayTag(EffectTag, false);
	if (!ResolvedTag.IsValid())
	{
		print_dev(Battle, Warning, TEXT("UCleanSoftTissueBattlePlaybackComponent::SpawnEffect unregistered effect tag=%s"), *EffectTag.ToString());
		return;
	}

	ACleanSoftTissueBattleEffectActor* EffectActor = ACleanSoftTissueBattleEffectActor::SpawnBattleEffectByTag(
		this, ResolvedTag, CasterUnit, TargetUnit, StageComponent.Get());
	if (!EffectActor)
	{
		return;
	}
	EffectActor->SetEffectSpeedMultiplier(PlaybackSpeed);
	EffectActor->SetEffectPaused(bPaused);
	ActiveEffects.Add(EffectActor);
}

//播放受击动作
void UCleanSoftTissueBattlePlaybackComponent::PlayHitReaction(ACleanSoftTissueUnit* TargetUnit)
{
	UCleanSoftTissueUnitVisualComponent* VisualComponent = TargetUnit ? TargetUnit->GetVisualComponent() : nullptr;
	if (!VisualComponent || !VisualComponent->HasLoadedSpineAsset())
	{
		return;
	}
	VisualComponent->PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot::Hit, false);
}

//播放死亡动作并定格末帧
void UCleanSoftTissueBattlePlaybackComponent::PlayDeathAnimation(ACleanSoftTissueUnit* DeadUnit)
{
	UCleanSoftTissueUnitVisualComponent* VisualComponent = DeadUnit ? DeadUnit->GetVisualComponent() : nullptr;
	if (!VisualComponent)
	{
		return;
	}
	VisualComponent->SetPlaybackRate(PlaybackSpeed);
	VisualComponent->SetAnimationPaused(bPaused);
	VisualComponent->PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot::Death, false);
}

//按身份标签查找场上单位
ACleanSoftTissueUnit* UCleanSoftTissueBattlePlaybackComponent::FindUnit(FName UnitTag) const
{
	UCleanSoftTissueBattleStageComponent* Stage = StageComponent.Get();
	return Stage ? Stage->FindStageUnit(UnitTag) : nullptr;
}

//解绑动画回调
void UCleanSoftTissueBattlePlaybackComponent::UnbindAnimationCallbacks()
{
	if (ACleanSoftTissueUnit* ActorUnit = PendingActorUnit.Get())
	{
		if (UCleanSoftTissueUnitVisualComponent* VisualComponent = ActorUnit->GetVisualComponent())
		{
			VisualComponent->OnAnimationEvent.RemoveAll(this);
			VisualComponent->OnAnimationFinished.RemoveAll(this);
		}
	}
	PendingActorUnit = nullptr;
}

//把倍速与暂停同步到全部单位与特效
void UCleanSoftTissueBattlePlaybackComponent::ApplySpeedAndPauseToStage()
{
	if (UCleanSoftTissueBattleStageComponent* Stage = StageComponent.Get())
	{
		for (ACleanSoftTissueUnit* StageUnit : Stage->GetStageUnits())
		{
			UCleanSoftTissueUnitVisualComponent* VisualComponent = StageUnit ? StageUnit->GetVisualComponent() : nullptr;
			if (!VisualComponent)
			{
				continue;
			}
			VisualComponent->SetPlaybackRate(PlaybackSpeed);
			VisualComponent->SetAnimationPaused(bPaused);
		}
	}

	for (int32 EffectIndex = ActiveEffects.Num() - 1; EffectIndex >= 0; --EffectIndex)
	{
		ACleanSoftTissueBattleEffectActor* EffectActor = ActiveEffects[EffectIndex].Get();
		if (!EffectActor)
		{
			ActiveEffects.RemoveAt(EffectIndex);
			continue;
		}
		EffectActor->SetEffectSpeedMultiplier(PlaybackSpeed);
		EffectActor->SetEffectPaused(bPaused);
	}
}
//*******************************************************************表现驱动*******************************************************************//


//*******************************************************************动画回调*******************************************************************//
//承接Spine内嵌事件
void UCleanSoftTissueBattlePlaybackComponent::HandleAnimationEvent(FName EventName)
{
	using namespace CleanSoftTissueBattlePlaybackComponentPrivate;
	if (!bPlaying || Phase != EPlaybackPhase::WaitHitFrame || bHitFrameApplied || EventName != HitFrameEventName)
	{
		return;
	}
	if (!CurrentPacket.Steps.IsValidIndex(NextStepIndex))
	{
		return;
	}
	bHitFrameApplied = true;
	ApplyStepOutcomes(CurrentPacket.Steps[NextStepIndex]);
}

//承接动作播完通知
void UCleanSoftTissueBattlePlaybackComponent::HandleAnimationFinished(FName AnimationName)
{
	using namespace CleanSoftTissueBattlePlaybackComponentPrivate;
	if (!bPlaying || Phase != EPlaybackPhase::WaitHitFrame)
	{
		return;
	}
	//无show事件的骨骼以动作播完作为打击帧保底
	if (!bHitFrameApplied && CurrentPacket.Steps.IsValidIndex(NextStepIndex))
	{
		bHitFrameApplied = true;
		ApplyStepOutcomes(CurrentPacket.Steps[NextStepIndex]);
	}
	UnbindAnimationCallbacks();
	Phase = EPlaybackPhase::Idle;
	QueueDelay(ActionCompleteDelaySeconds);
}
//*******************************************************************动画回调*******************************************************************//
