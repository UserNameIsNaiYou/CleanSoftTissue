#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

namespace
{
	constexpr float BattleTimeEpsilon = 0.0001f; //剩余时间比较时能接受的误差

	//判断队列优先级
	bool IsHigherPriorityEntry(const FBattleActionQueueEntry& Candidate, const FBattleActionQueueEntry& Reference)
	{
		if (FMath::Abs(Candidate.RemainingTime - Reference.RemainingTime) > BattleTimeEpsilon)
		{
			return Candidate.RemainingTime < Reference.RemainingTime;
		}
		return Candidate.Sequence < Reference.Sequence;
	}
}

//构造
UCleanSoftTissueBattleFlowComponent::UCleanSoftTissueBattleFlowComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

//摄像机逻辑
void UCleanSoftTissueBattleFlowComponent::BeginPlay()
{
	Super::BeginPlay();
	InitializeStage();
}

void UCleanSoftTissueBattleFlowComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ShutdownStage();
	Super::EndPlay(EndPlayReason);
}

void UCleanSoftTissueBattleFlowComponent::InitializeStage()
{
	SpawnStageCamera();
	TryBindStageCamera();
}

void UCleanSoftTissueBattleFlowComponent::ShutdownStage()
{
	if (IsValid(StageCamera))
	{
		StageCamera->Destroy();
	}
	StageCamera = nullptr;
}

void UCleanSoftTissueBattleFlowComponent::SpawnStageCamera()
{
	if (IsValid(StageCamera))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParameters.ObjectFlags |= RF_Transient;
	StageCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CleanSoftTissueBattleRule::StageCameraLocation, CleanSoftTissueBattleRule::StageCameraRotation, SpawnParameters);
	if (!StageCamera)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnStageCamera spawn failed"));
		return;
	}
	if (UCameraComponent* CameraComponent = StageCamera->GetCameraComponent())
	{
		CameraComponent->SetProjectionMode(ECameraProjectionMode::Orthographic);
		CameraComponent->SetOrthoWidth(FMath::Max(100.0f, CleanSoftTissueBattleRule::StageCameraOrthoWidth));
		CameraComponent->bConstrainAspectRatio = false;
	}
}

bool UCleanSoftTissueBattleFlowComponent::TryBindStageCamera()
{
	UWorld* World = GetWorld();
	if (!World || !IsValid(StageCamera))
	{
		return false;
	}

	APlayerController* PlayerController = World->GetFirstPlayerController();
	if (!PlayerController)
	{
		return false;
	}

	PlayerController->bAutoManageActiveCameraTarget = false;
	PlayerController->SetViewTarget(StageCamera);
	return PlayerController->GetViewTarget() == StageCamera;
}
//摄像机逻辑

//GameplayTag-->类,未配置时向上回退
TSubclassOf<ACleanSoftTissueUnit> UCleanSoftTissueBattleFlowComponent::ResolveBattleUnitClass(const FGameplayTag& UnitTag) const
{
	FGameplayTag CurrentTag = UnitTag;
	while (CurrentTag.IsValid())
	{
		if (const TSubclassOf<ACleanSoftTissueUnit>* FoundClass = BattleUnitClasses.Find(CurrentTag))
		{
			if (*FoundClass)
			{
				return *FoundClass;
			}
		}
		CurrentTag = CurrentTag.RequestDirectParent();
	}
	return nullptr;
}

//精确查找unit
ACleanSoftTissueUnit* UCleanSoftTissueBattleFlowComponent::FindBattleUnit(const FGameplayTag& UnitTag) const
{
	if (!UnitTag.IsValid())
	{
		return nullptr;
	}
	const TObjectPtr<ACleanSoftTissueUnit>* FoundUnit = BattleUnits.Find(UnitTag);
	if (!FoundUnit || !IsValid(*FoundUnit))
	{
		return nullptr;
	}
	return FoundUnit->Get();
}

//找某个GamePlayTag下所有unit
void UCleanSoftTissueBattleFlowComponent::FindBattleUnitsByTag(const FGameplayTag& UnitRootTag, TArray<ACleanSoftTissueUnit*>& OutUnits) const
{
	OutUnits.Reset();
	if (!UnitRootTag.IsValid())
	{
		return;
	}
	for (const TPair<FGameplayTag, TObjectPtr<ACleanSoftTissueUnit>>& UnitEntry : BattleUnits)
	{
		if (UnitEntry.Key.MatchesTag(UnitRootTag) && IsValid(UnitEntry.Value))
		{
			OutUnits.Add(UnitEntry.Value.Get());
		}
	}
}


//开始战斗
void UCleanSoftTissueBattleFlowComponent::TryStartBattle(const FStartBattleData& InStartBattleData)
{
	if (bBattleStart)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattle battle already running"));
		return;
	}

	//上一场残留单位在这里统一销毁, 终局期间单位保留展示
	ClearPreviousBattle();

	if (InStartBattleData.TeamDatas.Num() != CleanSoftTissueBattleRule::BattleTeamCount)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattle requires exactly two sides"));
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return;
	}

	if (!SpawnBattleUnits(InStartBattleData))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattle battle initialization failed"));
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return;
	}

	bBattleStart = true;
	CurrentDistance = 0.0f;
	CurrentRound = 1;
	MaxRound = FMath::Clamp(InStartBattleData.RoundCap, 1, CleanSoftTissueBattleRule::MaxRoundLimit);
	print(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattle started CurrentRound=%d,maxRound=%d"), CurrentRound, MaxRound);

	OnBattleStarted.Broadcast();
	//第1回合广播: 各单位组件在订阅回调中自主处理开场触发器, 回合Buff结算与间隔灵宠入队
	OnBattleRoundChanged.Broadcast(CurrentRound, MaxRound);

	if (bBattleStart)
	{
		ExecuteNextActionQueue();
	}
}

//停止战斗, 主动中断只在尚未结算时回传一次异常结果
void UCleanSoftTissueBattleFlowComponent::TryStopBattle(const FString& InAbortReason, EBattleEndReason Reason,EBattleTeam Winner)
{
	if (!bBattleStart)
	{
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::TryStopBattle battle already stopped"));
		return;
	}

	print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::TryStopBattle battle aborted reason=%s"), *InAbortReason);
	ReturnBattleResult(Reason, Winner);
}

//加入队列: Flow只负责校验单位归属与标签合法性并维护时间排序队列
bool UCleanSoftTissueBattleFlowComponent::AddActionQueue(EBattleTeam BattleTeam, ACleanSoftTissueUnit* BattleUnit, const FGameplayTag& ActionTag, bool bImmediately, float ActionSpeed)
{
	if (!BattleUnit)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::AddActionQueue invalid battle unit"));
		return false;
	}
	if (BattleTeam == EBattleTeam::Invalid || !ActionTag.IsValid())
	{
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::AddActionQueue invalid team or action tag"));
		return false;
	}

	//只限制同一单位的同一行动不重复排队
	for (const FBattleActionQueueEntry& QueueEntry : ActionQueue)
	{
		if (QueueEntry.BattleUnit == BattleUnit && QueueEntry.ActionTag == ActionTag)
		{
			return false;
		}
	}

	float RemainingTime = 0.0f;
	if (!bImmediately)
	{
		if (!FMath::IsFinite(ActionSpeed) || ActionSpeed <= 0.0f)
		{
			return false;
		}
		RemainingTime = CleanSoftTissueBattleRule::RoundDistance / ActionSpeed;
	}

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

//推进到下一次行动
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

	const float ActionTime = ActionQueue[NextActionIndex].RemainingTime;
	const float ActionSpeed = ActionQueue[NextActionIndex].ActionSpeed;
	if (!FMath::IsFinite(ActionTime) || ActionTime < 0.0f || !FMath::IsFinite(ActionSpeed) || ActionSpeed < 0.0f
		|| (ActionTime > 0.0f && ActionSpeed <= 0.0f))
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

	//跨过回合边界时推进回合并广播回合事件, 由各单位自主处理Buff/DoT与灵宠入队
	CurrentDistance += ActionDistance;
	bool bRoundAdvanced = false;
	while (CurrentDistance > CurrentRound * CleanSoftTissueBattleRule::RoundDistance + BattleTimeEpsilon)
	{
		++CurrentRound;
		if (CurrentRound > MaxRound)
		{
			print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue round limit reached round=%d"), CurrentRound);
			ReturnBattleResult(EBattleEndReason::Timeout, EBattleTeam::Enemy);
			return false;
		}
		bRoundAdvanced = true;
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue round=%d"), CurrentRound);
		OnBattleRoundChanged.Broadcast(CurrentRound, MaxRound);
		if (!bBattleStart)
		{
			return false;
		}
	}

	//更新其他条目的剩余时间
	for (int32 QueueIndex = 0; QueueIndex < ActionQueue.Num(); ++QueueIndex)
	{
		if (QueueIndex != NextActionIndex)
		{
			ActionQueue[QueueIndex].RemainingTime = FMath::Max(0.0f, ActionQueue[QueueIndex].RemainingTime - ActionTime);
		}
	}

	FBattleActionQueueEntry ExecutingEntry = ActionQueue[NextActionIndex];
	ActionQueue.RemoveAt(NextActionIndex);

	const FGameplayTag ExecutingTag = ExecutingEntry.ActionTag;
	CurrentActiveActionTag = ExecutingTag;
	CurrentActiveBattleTeam = ExecutingEntry.BattleTeam;
	CurrentActiveUnit = ExecutingEntry.BattleUnit;

	ACleanSoftTissueUnit* BattleUnit = ExecutingEntry.BattleUnit;
	if (!IsValid(BattleUnit))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue invalid battle unit"));
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return false;
	}

	const FName ActorName(*BattleUnit->GetUnitDisplayName());
	OnBattleActionStarted.Broadcast(ExecutingEntry.BattleTeam, ActorName, ExecutingTag);

	//流程只负责把ActionTag交给单位执行
	if (!BattleUnit->ExecuteActionByTag(ExecutingTag))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue execute action failed unit=%s tag=%s"), *BattleUnit->GetName(), *ExecutingTag.ToString());
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return false;
	}
	return true;
}

//状态
void UCleanSoftTissueBattleFlowComponent::ClearPreviousBattle()
{
	for (const TPair<FGameplayTag, TObjectPtr<ACleanSoftTissueUnit>>& UnitEntry : BattleUnits)
	{
		if (IsValid(UnitEntry.Value))
		{
			UnitEntry.Value->Destroy();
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
}

//查找排序最优的行动
bool UCleanSoftTissueBattleFlowComponent::FindNextAction(int32& OutActionIndex) const
{
	OutActionIndex = INDEX_NONE;
	for (int32 ActionIndex = 0; ActionIndex < ActionQueue.Num(); ++ActionIndex)
	{
		const FBattleActionQueueEntry& ActionEntry = ActionQueue[ActionIndex];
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
		print(Battle,Error,	TEXT("UCleanSoftTissueBattleFlowComponent::BattleActionFinished Error"));
		return;
	}

	CurrentActiveActionTag = FGameplayTag();
	CurrentActiveUnit = nullptr;
	CurrentActiveBattleTeam = EBattleTeam::Invalid;
	ExecuteNextActionQueue();
}

//结算并广播战斗结果, 场上单位保留供死亡动作定格展示
void UCleanSoftTissueBattleFlowComponent::ReturnBattleResult(EBattleEndReason Reason, EBattleTeam Winner)
{
	FBattleResult BattleResult;
	BattleResult.Reason = Reason;
	BattleResult.Winner = Winner;
	BattleResult.EndRound = CurrentRound;
	BattleResult.MaxRound = MaxRound;
	print(Battle, Display,
		TEXT("UCleanSoftTissueBattleFlowComponent::ReturnBattleResult reason=%d winner=%d round=%d maxRound=%d"),
		static_cast<int32>(Reason), static_cast<int32>(Winner), BattleResult.EndRound, BattleResult.MaxRound);

	ClearPreviousBattle();

	OnBattleResultReturned.Broadcast(BattleResult);
}

//按FStartBattleData的阵营与Battle.Unit.*标签树查找单位类, 生成单位并直接存入BattleUnits
bool UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits(const FStartBattleData& InStartBattleData)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits invalid world"));
		return false;
	}

	const EBattleTeam BattleTeams[] = { EBattleTeam::Myself, EBattleTeam::Enemy };

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	//遍历双方阵营下的全部单位标签, 统一查BattleUnitClasses生成并写入BattleUnits
	for (EBattleTeam BattleTeam : BattleTeams)
	{
		const FBattleTeamData* TeamData = InStartBattleData.TeamDatas.Find(BattleTeam);
		if (!TeamData || TeamData->Units.IsEmpty())
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits missing team units battleTeam=%d"), static_cast<int32>(BattleTeam));
			ClearPreviousBattle();
			return false;
		}
		for (const TPair<FGameplayTag, FBattleUnitData>& UnitEntry : TeamData->Units)
		{
			const FGameplayTag& UnitTag = UnitEntry.Key;
			const FBattleUnitData& UnitData = UnitEntry.Value;

			//校验标签有效且未在场上重复占位
			if (!UnitTag.IsValid() || BattleUnits.Contains(UnitTag))
			{
				print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits invalid or duplicate unit tag=%s battleTeam=%d"), *UnitTag.ToString(), static_cast<int32>(BattleTeam));
				ClearPreviousBattle();
				return false;
			}

			//沿父级链从BattleUnitClasses解析单位类, 统一只需TSubclassOf<ACleanSoftTissueUnit>
			TSubclassOf<ACleanSoftTissueUnit> BattleUnitClass = ResolveBattleUnitClass(UnitTag);
			if (!BattleUnitClass)
			{
				print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits missing unit class tag=%s"), *UnitTag.ToString());
				ClearPreviousBattle();
				return false;
			}

			ACleanSoftTissueUnit* SpawnedUnit = World->SpawnActor<ACleanSoftTissueUnit>(BattleUnitClass, SpawnParameters);
			if (!SpawnedUnit)
			{
				print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits spawn failed tag=%s"), *UnitTag.ToString());
				ClearPreviousBattle();
				return false;
			}

			//生成后立即写入BattleUnits, 既供后期按标签查找, 也确保后续初始化失败时能被ClearPreviousBattle统一销毁
			BattleUnits.Add(UnitTag, SpawnedUnit);

			//给战斗单位挂载战斗组件
			UCleanSoftTissueBattleComponent* BattleComponent = NewObject<UCleanSoftTissueBattleComponent>(SpawnedUnit, TEXT("BattleComponent"));
			if (!BattleComponent)
			{
				ClearPreviousBattle();
				return false;
			}
			SpawnedUnit->AddInstanceComponent(BattleComponent);
			BattleComponent->RegisterComponent();

			if (!BattleComponent->InitializeBattleUnit(BattleTeam, UnitTag, UnitData, this))
			{
				print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits unit init failed tag=%s"), *UnitTag.ToString());
				ClearPreviousBattle();
				return false;
			}

			SpawnedUnit->SetFacing(BattleTeam == EBattleTeam::Myself ? ECleanSoftTissueUnitFacing::Right : ECleanSoftTissueUnitFacing::Left);
		}
	}

	return true;
}
