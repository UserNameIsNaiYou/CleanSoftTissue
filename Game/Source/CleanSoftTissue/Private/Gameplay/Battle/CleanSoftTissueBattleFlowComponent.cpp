#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Core/Unit/Character/CleanSoftTissueCharacter.h"
#include "Base/Core/Unit/Character/CleanSoftTissueEnemyCharacter.h"
#include "Base/Core/Unit/Character/CleanSoftTissueFriendlyCharacter.h"
#include "Base/Core/Unit/Pet/CleanSoftTissuePet.h"
#include "Engine/World.h"
#include "Gameplay/Battle/Abilities/CleanSoftTissueBattleAttackGA.h"
#include "Gameplay/Battle/Abilities/CleanSoftTissueBattleDeathGA.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

namespace
{
	constexpr float BattleTimeEpsilon = 0.0001f; //剩余时间比较时能接受的误差

	//判断队列优先级
	bool IsHigherPriorityEntry(const FBattleActionQueueEntry& Candidate, const FBattleActionQueueEntry& Reference)
	{
		if (FMath::Abs(Candidate.RemainingTime - Reference.RemainingTime) > BattleTimeEpsilon)
		{
			//剩余时间不同则直接比较
			return Candidate.RemainingTime < Reference.RemainingTime;
		}
		//剩余时间相同时只看入队序号
		return Candidate.Sequence < Reference.Sequence;
	}
}

//构造
UCleanSoftTissueBattleFlowComponent::UCleanSoftTissueBattleFlowComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

//开始战斗
void UCleanSoftTissueBattleFlowComponent::TryStartBattle(const FStartBattleData& InStartBattleData)
{
	//是否已经开始
	if (bBattleStart)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattle battle already running"));
		return;
	}

	//先清理并重置回放缓冲
	PlaybackEvents.Reset();
	ClearPreviousBattle();

	//输入至少要有两个阵营
	if (InStartBattleData.TeamDatas.Num() != CleanSoftTissueBattleRule::BattleTeamCount)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattle requires exactly two sides"));
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return;
	}

	//生成战斗单位
	if (!SpawnBattleUnits(InStartBattleData))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattle battle initialization failed"));
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return;
	}

	//开始战斗
	bBattleStart = true;
	CurrentDistance = 0.0f;
	OnBattleStarted.Broadcast();
	OnBattleStartedDynamic.Broadcast();

	CurrentRound = 1;
	MaxRound = FMath::Clamp(InStartBattleData.RoundCap, 1, CleanSoftTissueBattleRule::MaxRoundLimit);
	print(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattle started CurrentRound=%d,maxRound=%d"), CurrentRound, MaxRound);
	OnBattleRoundChanged.Broadcast(CurrentRound, MaxRound);
	OnBattleRoundChangedDynamic.Broadcast(CurrentRound, MaxRound);

	//准备下一个行动
	ExecuteNextActionQueue();
}

//停止战斗, 主动中断只在尚未结算时回传一次异常结果
void UCleanSoftTissueBattleFlowComponent::TryStopBattle(const FString& InAbortReason, EBattleEndReason Reason, EBattleTeam Winner)
{
	if (!bBattleStart)
	{
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::TryStopBattle battle already stopped"));
		return;
	}

	print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::TryStopBattle battle aborted reason=%s"), *InAbortReason);
	ReturnBattleResult(Reason, Winner);
}

//加入队列, 阵营必须与实例技能标签自带阵营一致
bool UCleanSoftTissueBattleFlowComponent::AddActionQueue(EBattleTeam BattleTeam, ACleanSoftTissueUnit* BattleUnit, const FGameplayTag& ActionTag, bool bImmediately, float ActionSpeed)
{
	if (!BattleUnit)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::AddActionQueue invalid battle unit"));
		return false;
	}
	if (BattleTeam == EBattleTeam::Invalid || !ActionTag.IsValid()
		|| CleanSoftTissueBattleGameplayTags::GetFactionFromActionTag(ActionTag) != BattleTeam)
	{
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::AddActionQueue invalid team or action tag"));
		return false;
	}

	//只限制同一单位的同一行动
	for (const FBattleActionQueueEntry& QueueEntry : ActionQueue)
	{
		if (QueueEntry.BattleUnit == BattleUnit && QueueEntry.ActionTag == ActionTag)
		{
			return false;
		}
	}

	//是否立刻出手
	float RemainingTime = 0.0f;
	if (!bImmediately)
	{
		if (!FMath::IsFinite(ActionSpeed) || ActionSpeed <= 0.0f)
		{
			return false;
		}
		RemainingTime = CleanSoftTissueBattleRule::RoundDistance / ActionSpeed;
	}

	//入队
	FBattleActionQueueEntry QueueEntry;
	QueueEntry.BattleTeam = BattleTeam;
	QueueEntry.BattleUnit = BattleUnit;
	QueueEntry.ActionTag = ActionTag;
	QueueEntry.RemainingTime = RemainingTime;
	QueueEntry.ActionSpeed = bImmediately ? 0.0f : ActionSpeed;
	QueueEntry.Sequence = NextQueueSequence++;
	ActionQueue.Add(QueueEntry);
	return true;
}

//准备下一个行动
bool UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue()
{
	if (!bBattleStart)
	{
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue battle already stopped"));
		return false;
	}

	int32 NextActionIndex = INDEX_NONE;
	if (!FindNextAction(NextActionIndex))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue action queue empty"));
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return false;
	}
	CurrentActiveActionTag = FGameplayTag();
	CurrentActiveUnit = nullptr;
	CurrentActiveBattleTeam = EBattleTeam::Invalid;

	//本次行动应该要加多少距离
	const float ActionTime = ActionQueue[NextActionIndex].RemainingTime;
	const float ActionSpeed = ActionQueue[NextActionIndex].ActionSpeed;

	//二次保底
	if (!FMath::IsFinite(ActionTime) || ActionTime < 0.0f || !FMath::IsFinite(ActionSpeed) || ActionSpeed < 0.0f || (ActionTime > 0.0f && ActionSpeed <= 0.0f))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue invalid action time or speed"));
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return false;
	}

	const float ActionDistance = ActionTime * ActionSpeed;
	if (!FMath::IsFinite(ActionDistance) || ActionDistance < 0.0f)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue invalid action distance"));
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return false;
	}

	//跨过回合边界时增加回合数
	CurrentDistance += ActionDistance;
	while (CurrentDistance > CurrentRound * CleanSoftTissueBattleRule::RoundDistance + BattleTimeEpsilon)
	{
		++CurrentRound;
		if (CurrentRound > MaxRound)
		{
			print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue round limit reached round=%d"), CurrentRound);
			ReturnBattleResult(EBattleEndReason::Timeout, EBattleTeam::Enemy);
			return false;
		}
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue round=%d"), CurrentRound);
		OnBattleRoundChanged.Broadcast(CurrentRound, MaxRound);
		OnBattleRoundChangedDynamic.Broadcast(CurrentRound, MaxRound);
		if (!bBattleStart)
		{
			return false;
		}
	}

	//更新其他条目的剩余时间
	for (int32 ActionIndex = 0; ActionIndex < ActionQueue.Num(); ++ActionIndex)
	{
		if (ActionIndex != NextActionIndex)
		{
			ActionQueue[ActionIndex].RemainingTime = FMath::Max(0.0f, ActionQueue[ActionIndex].RemainingTime - ActionTime);
		}
	}

	//取出行动并清空队列
	const EBattleTeam NextBattleTeam = ActionQueue[NextActionIndex].BattleTeam;
	ACleanSoftTissueUnit* BattleUnit = ActionQueue[NextActionIndex].BattleUnit;
	const FGameplayTag ActionTag = ActionQueue[NextActionIndex].ActionTag;
	ActionQueue.RemoveAt(NextActionIndex);
	CurrentActiveActionTag = ActionTag;
	CurrentActiveBattleTeam = NextBattleTeam;
	CurrentActiveUnit = BattleUnit;

	//执行行动
	if (!IsValid(BattleUnit))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue invalid battle unit"));
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return false;
	}
	CapturePendingPlaybackStep(NextBattleTeam, BattleUnit, ActionTag);
	//流程只负责把行动标签交给单位, 具体执行由单位上挂载的玩法组件通过委托完成
	if (!BattleUnit->ExecuteActionByTag(ActionTag))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue execute action failed unit=%s tag=%s"),
			*BattleUnit->GetName(), *ActionTag.ToString());
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return false;
	}
	return true;
}

//销毁双方战斗单位并复位运行时状态, 任何失败或收尾路径都调它收敛, 重复调用安全
void UCleanSoftTissueBattleFlowComponent::ClearPreviousBattle()
{
	for (const TPair<EBattleTeam, FBattleUnitGroup>& UnitEntry : BattleUnits)
	{
		if (IsValid(UnitEntry.Value.Character))
		{
			UnitEntry.Value.Character->Destroy();
		}
		if (IsValid(UnitEntry.Value.Pet))
		{
			UnitEntry.Value.Pet->Destroy();
		}
	}
	BattleUnits.Reset();
	ActionQueue.Reset();

	bBattleStart = false;
	CurrentActiveActionTag = FGameplayTag();
	CurrentActiveUnit = nullptr;
	CurrentActiveBattleTeam = EBattleTeam::Invalid;
	CurrentDistance = 0.0f;
	CurrentRound = 0;
	MaxRound = 0;
	NextQueueSequence = 0;
	bHasPendingPlaybackStep = false;
	PendingPlaybackStep = FBattlePlaybackEvent();
	PendingTargetHpBefore = 0.0;
}

//查找排序最优的行动
bool UCleanSoftTissueBattleFlowComponent::FindNextAction(int32& OutActionIndex) const
{
	OutActionIndex = INDEX_NONE;
	for (int32 ActionIndex = 0; ActionIndex < ActionQueue.Num(); ++ActionIndex)
	{
		const FBattleActionQueueEntry& ActionEntry = ActionQueue[ActionIndex];
		//校验条目
		if (ActionEntry.BattleTeam == EBattleTeam::Invalid || !ActionEntry.ActionTag.IsValid()
			|| !FMath::IsFinite(ActionEntry.RemainingTime) || ActionEntry.RemainingTime < 0.0f
			|| !FMath::IsFinite(ActionEntry.ActionSpeed) || ActionEntry.ActionSpeed < 0.0f
			|| (ActionEntry.RemainingTime > 0.0f && ActionEntry.ActionSpeed <= 0.0f))
		{
			return false;
		}

		if (OutActionIndex == INDEX_NONE || IsHigherPriorityEntry(ActionEntry, ActionQueue[OutActionIndex]))
		{
			OutActionIndex = ActionIndex;
		}
	}
	return OutActionIndex != INDEX_NONE;
}

//行动结束
void UCleanSoftTissueBattleFlowComponent::BattleActionFinished(EBattleTeam BattleTeam, ACleanSoftTissueUnit* BattleUnit, const FGameplayTag& ActionTag)
{
	if (!bBattleStart || CurrentActiveBattleTeam != BattleTeam || CurrentActiveUnit != BattleUnit || CurrentActiveActionTag != ActionTag)
	{
		return;
	}

	FlushPendingPlaybackStep();

	CurrentActiveActionTag = FGameplayTag();
	CurrentActiveUnit = nullptr;
	CurrentActiveBattleTeam = EBattleTeam::Invalid;

	//执行下一个行动
	ExecuteNextActionQueue();
}

//结算并广播战斗结果
void UCleanSoftTissueBattleFlowComponent::ReturnBattleResult(EBattleEndReason Reason, EBattleTeam Winner)
{
	FBattleResult BattleResult;
	BattleResult.Reason = Reason;
	BattleResult.Winner = Winner;
	BattleResult.EndRound = CurrentRound;
	BattleResult.MaxRound = MaxRound;
	print(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::ReturnBattleResult reason=%d winner=%d round=%d maxRound=%d"), static_cast<int32>(Reason), static_cast<int32>(Winner), BattleResult.EndRound, BattleResult.MaxRound);

	//在Destroy销毁Unit前落盘最终战果快照(清理尚未落盘的非死亡待定步进)
	if (bHasPendingPlaybackStep)
	{
		if (CleanSoftTissueBattleGameplayTags::IsDeathTag(PendingPlaybackStep.ActionTag))
		{
			bHasPendingPlaybackStep = false;
		}
		else
		{
			FlushPendingPlaybackStep();
		}
	}
	RecordBattleEndPlaybackEvent(Reason, Winner, CurrentRound, MaxRound);

	//清理战斗状态
	ClearPreviousBattle();

	//广播结果
	OnBattleResultReturned.Broadcast(BattleResult);
	OnBattleResultReturnedDynamic.Broadcast(BattleResult);
}

//查询战斗是否正在运行
bool UCleanSoftTissueBattleFlowComponent::IsBattleRunning() const
{
	return bBattleStart;
}

//查询当前回合数
int32 UCleanSoftTissueBattleFlowComponent::GetCurrentRound() const
{
	return CurrentRound;
}

//查询本场回合上限
int32 UCleanSoftTissueBattleFlowComponent::GetMaxRound() const
{
	return MaxRound;
}

//返回当前行动队列只读快照
TArray<FBattleActionQueueEntry> UCleanSoftTissueBattleFlowComponent::GetActionQueueSnapshot() const
{
	return ActionQueue;
}

//查询指定阵营当前主角生命值与上限
bool UCleanSoftTissueBattleFlowComponent::GetTeamHealthSnapshot(EBattleTeam Team, double& OutCurrentHp, double& OutMaxHp) const
{
	OutCurrentHp = 0.0;
	OutMaxHp = 0.0;
	const FBattleUnitGroup* Group = BattleUnits.Find(Team);
	const ACleanSoftTissueCharacter* Character = Group ? Group->Character.Get() : nullptr;
	if (!IsValid(Character))
	{
		return false;
	}
	const UCleanSoftTissueBattleComponent* BattleComponent = Character->FindComponentByClass<UCleanSoftTissueBattleComponent>();
	if (!BattleComponent)
	{
		return false;
	}
	OutCurrentHp = BattleComponent->GetHP();
	OutMaxHp = BattleComponent->GetMaxHP();
	return true;
}

//获取本场录制的步进回放序列
TArray<FBattlePlaybackEvent> UCleanSoftTissueBattleFlowComponent::GetPlaybackEvents() const
{
	return PlaybackEvents;
}

//获取指定阵营主角单位, 未生成或已销毁时返回空
ACleanSoftTissueCharacter* UCleanSoftTissueBattleFlowComponent::GetTeamCharacter(EBattleTeam Team) const
{
	const FBattleUnitGroup* Group = BattleUnits.Find(Team);
	ACleanSoftTissueCharacter* Character = Group ? Group->Character.Get() : nullptr;
	return IsValid(Character) ? Character : nullptr;
}

//获取指定阵营灵宠单位, 未生成或已销毁时返回空
ACleanSoftTissuePet* UCleanSoftTissueBattleFlowComponent::GetTeamPet(EBattleTeam Team) const
{
	const FBattleUnitGroup* Group = BattleUnits.Find(Team);
	ACleanSoftTissuePet* Pet = Group ? Group->Pet.Get() : nullptr;
	return IsValid(Pet) ? Pet : nullptr;
}

//获取指定阵营当前单位列表, bAliveOnly为真时过滤掉已阵亡单位
void UCleanSoftTissueBattleFlowComponent::GetTeamUnits(EBattleTeam Team, TArray<ACleanSoftTissueUnit*>& OutUnits,
	bool bAliveOnly) const
{
	OutUnits.Reset();
	const FBattleUnitGroup* Group = BattleUnits.Find(Team);
	if (!Group)
	{
		return;
	}

	ACleanSoftTissueUnit* CandidateUnits[] = { Group->Character.Get(), Group->Pet.Get() };
	for (ACleanSoftTissueUnit* CandidateUnit : CandidateUnits)
	{
		if (!IsValid(CandidateUnit))
		{
			continue;
		}
		if (bAliveOnly)
		{
			const UCleanSoftTissueBattleComponent* BattleComponent =
				CandidateUnit->FindComponentByClass<UCleanSoftTissueBattleComponent>();
			if (!BattleComponent || !BattleComponent->IsAlive())
			{
				continue;
			}
		}
		OutUnits.Add(CandidateUnit);
	}
}

//计算指定阵营在流觞曲水序轴上的归一化位置[0..1]
float UCleanSoftTissueBattleFlowComponent::ComputeTeamQueueProgress(EBattleTeam Team, EBattleTeam ActingTeam) const
{
	if (Team == ActingTeam)
	{
		return 1.0f;
	}
	for (const FBattleActionQueueEntry& Entry : ActionQueue)
	{
		if (Entry.BattleTeam == Team)
		{
			const float RemainingDistance = FMath::Max(0.0f, Entry.RemainingTime * Entry.ActionSpeed);
			return 1.0f - FMath::Clamp(RemainingDistance / CleanSoftTissueBattleRule::RoundDistance, 0.0f, 1.0f);
		}
	}
	return 0.0f;
}

//行动激活前记录出手方与受击方战前生命值
void UCleanSoftTissueBattleFlowComponent::CapturePendingPlaybackStep(EBattleTeam ActorTeam, ACleanSoftTissueUnit* ActorUnit, const FGameplayTag& ActionTag)
{
	bHasPendingPlaybackStep = true;
	PendingPlaybackStep = FBattlePlaybackEvent();
	PendingPlaybackStep.StepIndex = PlaybackEvents.Num();
	PendingPlaybackStep.Round = CurrentRound;
	PendingPlaybackStep.MaxRound = MaxRound;
	PendingPlaybackStep.ActorTeam = ActorTeam;
	PendingPlaybackStep.TargetTeam = GetOppositeFaction(ActorTeam);
	PendingPlaybackStep.ActorName = IsValid(ActorUnit) ? FName(*ActorUnit->GetUnitDisplayName()) : NAME_None;
	PendingPlaybackStep.ActionTag = ActionTag;
	PendingPlaybackStep.MyselfQueueProgress = ComputeTeamQueueProgress(EBattleTeam::Myself, ActorTeam);
	PendingPlaybackStep.EnemyQueueProgress = ComputeTeamQueueProgress(EBattleTeam::Enemy, ActorTeam);

	double TargetHp = 0.0;
	double TargetMaxHp = 0.0;
	if (GetTeamHealthSnapshot(PendingPlaybackStep.TargetTeam, TargetHp, TargetMaxHp))
	{
		PendingTargetHpBefore = TargetHp;
	}
	else
	{
		PendingTargetHpBefore = 0.0;
	}
}

//行动完成后结合战后生命值落盘回放条目
void UCleanSoftTissueBattleFlowComponent::FlushPendingPlaybackStep()
{
	if (!bHasPendingPlaybackStep)
	{
		return;
	}
	bHasPendingPlaybackStep = false;

	double MyselfHp = 0.0;
	double MyselfMaxHp = 0.0;
	GetTeamHealthSnapshot(EBattleTeam::Myself, MyselfHp, MyselfMaxHp);

	double EnemyHp = 0.0;
	double EnemyMaxHp = 0.0;
	GetTeamHealthSnapshot(EBattleTeam::Enemy, EnemyHp, EnemyMaxHp);

	const double TargetHpAfter = (PendingPlaybackStep.TargetTeam == EBattleTeam::Myself) ? MyselfHp : EnemyHp;
	PendingPlaybackStep.DamageDealt = FMath::Max(0.0, PendingTargetHpBefore - TargetHpAfter);
	PendingPlaybackStep.MyselfHp = MyselfHp;
	PendingPlaybackStep.MyselfMaxHp = MyselfMaxHp;
	PendingPlaybackStep.EnemyHp = EnemyHp;
	PendingPlaybackStep.EnemyMaxHp = EnemyMaxHp;
	PlaybackEvents.Add(PendingPlaybackStep);
	PendingPlaybackStep = FBattlePlaybackEvent();
	PendingTargetHpBefore = 0.0;
}

//在清理单位之前写入终局总结条目
void UCleanSoftTissueBattleFlowComponent::RecordBattleEndPlaybackEvent(EBattleEndReason Reason, EBattleTeam Winner, int32 EndRound, int32 InMaxRound)
{
	FBattlePlaybackEvent EndEvent;
	EndEvent.StepIndex = PlaybackEvents.Num();
	EndEvent.Round = EndRound;
	EndEvent.MaxRound = InMaxRound;
	EndEvent.bIsBattleEnd = true;
	EndEvent.EndReason = Reason;
	EndEvent.Winner = Winner;
	GetTeamHealthSnapshot(EBattleTeam::Myself, EndEvent.MyselfHp, EndEvent.MyselfMaxHp);
	GetTeamHealthSnapshot(EBattleTeam::Enemy, EndEvent.EnemyHp, EndEvent.EnemyMaxHp);
	EndEvent.MyselfQueueProgress = ComputeTeamQueueProgress(EBattleTeam::Myself, EBattleTeam::Invalid);
	EndEvent.EnemyQueueProgress = ComputeTeamQueueProgress(EBattleTeam::Enemy, EBattleTeam::Invalid);
	PlaybackEvents.Add(EndEvent);
}

//按当前战斗输入生成双方通用角色, 动态挂载战斗组件并只保存Unit实例
bool UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits(const FStartBattleData& InStartBattleData)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits invalid world"));
		return false;
	}

	//阵营生成顺序固定
	const EBattleTeam BattleTeams[] = { EBattleTeam::Myself, EBattleTeam::Enemy };

	//函数内临时表仅用于初始化阶段, 流程本身不保存战斗组件
	TMap<EBattleTeam, UCleanSoftTissueBattleComponent*> BattleComponents;

	//生成双方主角, 宠物生成后续接入
	for (EBattleTeam BattleTeam : BattleTeams)
	{
		const FBattleTeamData* TeamData = InStartBattleData.TeamDatas.Find(BattleTeam);
		if (!TeamData)
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits missing team data battleTeam=%d"), static_cast<int32>(BattleTeam));
			return false;
		}

		//实体类由阵营固定映射, 具体外观由输入CharacterTag驱动
		UClass* BattleUnitClass = BattleTeam == EBattleTeam::Myself
			? ACleanSoftTissueFriendlyCharacter::StaticClass()
			: ACleanSoftTissueEnemyCharacter::StaticClass();

		FActorSpawnParameters SpawnParameters;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACleanSoftTissueCharacter* Character = World->SpawnActor<ACleanSoftTissueCharacter>(BattleUnitClass, SpawnParameters);
		if (!Character)
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits spawn failed battleTeam=%d"), static_cast<int32>(BattleTeam));
			return false;
		}

		//动态挂载战斗组件, 保持Base/Unit不依赖Gameplay/Battle
		UCleanSoftTissueBattleComponent* BattleComponent = NewObject<UCleanSoftTissueBattleComponent>(Character, TEXT("BattleComponent"));
		if (!BattleComponent)
		{
			Character->Destroy();
			print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits create battle component failed battleTeam=%d"), static_cast<int32>(BattleTeam));
			return false;
		}
		Character->AddInstanceComponent(BattleComponent);
		BattleComponent->RegisterComponent();

		FBattleUnitGroup UnitGroup;
		UnitGroup.Character = Character;
		BattleUnits.Add(BattleTeam, UnitGroup);
		BattleComponents.Add(BattleTeam, BattleComponent);
	}

	//初始化战斗单位: 阵营只取自己的输入, 敌方关系统一由本流程组件的BattleUnits查询
	const TArray<TSubclassOf<UCleanSoftTissueBattleGA>> DefaultBattleAbilities = {
		UCleanSoftTissueBattleAttackGA::StaticClass(),
		UCleanSoftTissueBattleDeathGA::StaticClass()
	};
	for (EBattleTeam BattleTeam : BattleTeams)
	{
		UCleanSoftTissueBattleComponent* SelfBattleComponent = BattleComponents.FindRef(BattleTeam);
		const FBattleTeamData* TeamData = InStartBattleData.TeamDatas.Find(BattleTeam);
		if (!SelfBattleComponent || !TeamData
			|| !SelfBattleComponent->InitializeBattleUnit(BattleTeam, *TeamData, this, DefaultBattleAbilities, true))
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits initialization failed battleTeam=%d"), static_cast<int32>(BattleTeam));
			return false;
		}
	}

	return true;
}
