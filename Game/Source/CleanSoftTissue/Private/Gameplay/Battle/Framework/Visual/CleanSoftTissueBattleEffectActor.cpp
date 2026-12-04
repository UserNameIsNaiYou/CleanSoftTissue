#include "Gameplay/Battle/Framework/Visual/CleanSoftTissueBattleEffectActor.h"

#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Components/SceneComponent.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Gameplay/Battle/CleanSoftTissueBattleStageComponent.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"
#include "TimerManager.h"

namespace
{
	const FName EffectAnimationName(TEXT("idle")); //特效骨骼默认播放的动画名
	const TCHAR* BattleEffectTableAssetPath = TEXT("/Game/Data/DT_BattleEffect.DT_BattleEffect"); //战斗特效数据表路径
	const TCHAR* BattleSpineRegistryAssetPath = TEXT("/Game/Data/DA_BattleSpineRegistry.DA_BattleSpineRegistry"); //骨骼总表路径

	//按解析出的特效配置行在舞台生成特效Actor
	ACleanSoftTissueBattleEffectActor* SpawnBattleEffectFromRow(UWorld* World, const FBattleEffectConfigRow* EffectRow,
		ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit,
		UCleanSoftTissueBattleStageComponent* StageComponent)
	{
		if (!World || !EffectRow || !EffectRow->SpineTag.IsValid())
		{
			return nullptr;
		}

		UCleanSoftTissueSpineRegistryAsset* SpineRegistryAsset = LoadObject<UCleanSoftTissueSpineRegistryAsset>(nullptr,
			BattleSpineRegistryAssetPath);
		if (!SpineRegistryAsset)
		{
			print_dev(Battle, Display, TEXT("ACleanSoftTissueBattleEffectActor::SpawnBattleEffectFromRow spine registry not configured"));
			return nullptr;
		}

		FUnitSpineAssetEntry ResolvedEntry;
		FGameplayTag MatchedTag;
		if (!SpineRegistryAsset->ResolveSpineAssetByTag(EffectRow->SpineTag, ResolvedEntry, MatchedTag))
		{
			print(Battle, Warning, TEXT("ACleanSoftTissueBattleEffectActor::SpawnBattleEffectFromRow no spine asset matched tag=%s"),
				*EffectRow->SpineTag.ToString());
			return nullptr;
		}

		//挂接位置：受击与状态类挂目标，施法与弹道起手挂施法者，全屏固定在舞台中央
		FVector AnchorLocation = FVector(0.0, 50.0, 130.0);
		if (EffectRow->AttachType != EBattleEffectAttachType::FullScreen)
		{
			ACleanSoftTissueUnit* AnchorUnit = EffectRow->AttachType == EBattleEffectAttachType::Caster
				|| EffectRow->AttachType == EBattleEffectAttachType::Projectile ? CasterUnit : TargetUnit;
			AnchorLocation = AnchorUnit ? AnchorUnit->GetActorLocation() : FVector::ZeroVector;
		}
		const FVector SpawnLocation = AnchorLocation + FVector(EffectRow->Offset.X, 0.0, EffectRow->Offset.Y);

		FActorSpawnParameters SpawnParameters;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACleanSoftTissueBattleEffectActor* EffectActor = World->SpawnActor<ACleanSoftTissueBattleEffectActor>(
			ACleanSoftTissueBattleEffectActor::StaticClass(), SpawnLocation, FRotator::ZeroRotator, SpawnParameters);
		if (!EffectActor)
		{
			return nullptr;
		}

		EffectActor->BindBattleLifecycle(StageComponent);
		const bool bLoopEffect = EffectRow->AttachType == EBattleEffectAttachType::BuffLoop;

		if (EffectRow->AttachType == EBattleEffectAttachType::Projectile && TargetUnit)
		{
			const FVector TargetLocation = TargetUnit->GetActorLocation()
				+ FVector(EffectRow->Offset.X, 0.0, EffectRow->Offset.Y);
			EffectActor->InitializeProjectile(ResolvedEntry, SpawnLocation, TargetLocation, EffectRow->MoveSpeed,
				EffectRow->Scale, EffectRow->AnimationName);
		}
		else
		{
			EffectActor->InitializeEffect(ResolvedEntry, EffectRow->Scale, bLoopEffect, EffectRow->DurationSeconds,
				EffectRow->AnimationName);
		}
		return EffectActor;
	}
}

//*******************************************************************生命周期*******************************************************************//
//构造特效Actor并挂载视觉组件，Tick默认关闭，只有弹道才开启
ACleanSoftTissueBattleEffectActor::ACleanSoftTissueBattleEffectActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	USceneComponent* EffectRootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent"));
	SetRootComponent(EffectRootComponent);

	VisualComponent = CreateDefaultSubobject<UCleanSoftTissueUnitVisualComponent>(TEXT("VisualComponent"));
	if (VisualComponent)
	{
		VisualComponent->SetupAttachment(EffectRootComponent);
	}
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************特效生成*******************************************************************//
//按特效Tag按需查找数据表并生成特效Actor
ACleanSoftTissueBattleEffectActor* ACleanSoftTissueBattleEffectActor::SpawnBattleEffectByTag(
	UObject* WorldContextObject, const FGameplayTag& EffectTag, ACleanSoftTissueUnit* CasterUnit,
	ACleanSoftTissueUnit* TargetUnit, UCleanSoftTissueBattleStageComponent* StageComponent)
{
	if (!EffectTag.IsValid() || !WorldContextObject)
	{
		return nullptr;
	}

	UWorld* World = WorldContextObject->GetWorld();
	UDataTable* EffectTable = World ? LoadObject<UDataTable>(nullptr, BattleEffectTableAssetPath) : nullptr;
	if (!EffectTable)
	{
		return nullptr;
	}

	const FBattleEffectConfigRow* EffectRow = EffectTable->FindRow<FBattleEffectConfigRow>(
		EffectTag.GetTagName(), TEXT("ACleanSoftTissueBattleEffectActor::SpawnBattleEffectByTag"), false);
	if (!EffectRow)
	{
		for (const TPair<FName, uint8*>& RowEntry : EffectTable->GetRowMap())
		{
			const FBattleEffectConfigRow* CandidateRow = reinterpret_cast<const FBattleEffectConfigRow*>(RowEntry.Value);
			if (CandidateRow && CandidateRow->EffectTag == EffectTag)
			{
				EffectRow = CandidateRow;
				break;
			}
		}
	}
	return SpawnBattleEffectFromRow(World, EffectRow, CasterUnit, TargetUnit, StageComponent);
}

//按特效ID按需查找数据表并生成特效Actor
ACleanSoftTissueBattleEffectActor* ACleanSoftTissueBattleEffectActor::SpawnBattleEffectById(
	UObject* WorldContextObject, int32 EffectId, ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit,
	UCleanSoftTissueBattleStageComponent* StageComponent)
{
	if (EffectId <= 0 || !WorldContextObject)
	{
		return nullptr;
	}

	UWorld* World = WorldContextObject->GetWorld();
	UDataTable* EffectTable = World ? LoadObject<UDataTable>(nullptr, BattleEffectTableAssetPath) : nullptr;
	if (!EffectTable)
	{
		return nullptr;
	}

	const FName RowKey(*FString::FromInt(EffectId));
	const FBattleEffectConfigRow* EffectRow = EffectTable->FindRow<FBattleEffectConfigRow>(RowKey,
		TEXT("ACleanSoftTissueBattleEffectActor::SpawnBattleEffectById"), false);
	if (!EffectRow)
	{
		for (const TPair<FName, uint8*>& RowEntry : EffectTable->GetRowMap())
		{
			const FBattleEffectConfigRow* CandidateRow = reinterpret_cast<const FBattleEffectConfigRow*>(RowEntry.Value);
			if (CandidateRow && CandidateRow->EffectID == EffectId)
			{
				EffectRow = CandidateRow;
				break;
			}
		}
	}
	return SpawnBattleEffectFromRow(World, EffectRow, CasterUnit, TargetUnit, StageComponent);
}
//*******************************************************************特效生成*******************************************************************//


//*******************************************************************演出同步*******************************************************************//
//统一倍速，作用于骨骼播放速率与弹道飞行速度
void ACleanSoftTissueBattleEffectActor::SetEffectSpeedMultiplier(float InMultiplier)
{
	SpeedMultiplier = FMath::Clamp(InMultiplier, 0.25f, 8.0f);
	if (VisualComponent)
	{
		VisualComponent->SetPlaybackRate(SpeedMultiplier);
	}
}

//暂停或恢复特效表现
void ACleanSoftTissueBattleEffectActor::SetEffectPaused(bool bInPaused)
{
	bEffectPaused = bInPaused;
	if (VisualComponent)
	{
		VisualComponent->SetAnimationPaused(bInPaused);
	}
	if (UWorld* World = GetWorld(); World && LifetimeTimerHandle.IsValid())
	{
		if (bInPaused)
		{
			World->GetTimerManager().PauseTimer(LifetimeTimerHandle);
		}
		else
		{
			World->GetTimerManager().UnPauseTimer(LifetimeTimerHandle);
		}
	}
}
//*******************************************************************演出同步*******************************************************************//


//*******************************************************************舞台绑定*******************************************************************//
//绑定舞台组件以响应重开清理
void ACleanSoftTissueBattleEffectActor::BindBattleLifecycle(UCleanSoftTissueBattleStageComponent* StageComponent)
{
	if (UCleanSoftTissueBattleStageComponent* PreviousStage = ObservedStageComponent.Get())
	{
		PreviousStage->OnStageReset.RemoveDynamic(this, &ACleanSoftTissueBattleEffectActor::HandleStageReset);
	}
	ObservedStageComponent = StageComponent;

	if (StageComponent)
	{
		StageComponent->OnStageReset.AddDynamic(this, &ACleanSoftTissueBattleEffectActor::HandleStageReset);
	}
}
//*******************************************************************舞台绑定*******************************************************************//


//*******************************************************************特效初始化*******************************************************************//
//按骨骼配对初始化特效
void ACleanSoftTissueBattleEffectActor::InitializeEffect(const FUnitSpineAssetEntry& SpineEntry,
	float InVisualScale, bool bLoop, float LifetimeSeconds, FName RequestedAnimationName)
{
	if (!VisualComponent)
	{
		print(Battle, Error, TEXT("ACleanSoftTissueBattleEffectActor::InitializeEffect missing visual component"));
		Destroy();
		return;
	}

	FUnitSpineAssetEntry ScaledEntry = SpineEntry;
	ScaledEntry.VisualScale = FMath::Max(0.01f, InVisualScale);
	if (!VisualComponent->ApplySpineAsset(ScaledEntry))
	{
		print_dev(Battle, Warning, TEXT("ACleanSoftTissueBattleEffectActor::InitializeEffect apply spine failed"));
		Destroy();
		return;
	}

	VisualComponent->SetAnimationPaused(false);
	VisualComponent->SetPlaybackRate(1.0f);
	if (!bLoop)
	{
		VisualComponent->OnAnimationFinished.RemoveAll(this);
		VisualComponent->OnAnimationFinished.AddUObject(this, &ACleanSoftTissueBattleEffectActor::HandleEffectAnimationFinished);
	}

	//优先使用数据表指定动画名，缺失时依次回退idle与骨骼第一条可用动画
	FName ResolvedAnimationName = !RequestedAnimationName.IsNone() && VisualComponent->HasAnimationName(RequestedAnimationName)
		? RequestedAnimationName
		: EffectAnimationName;
	if (!VisualComponent->HasAnimationName(ResolvedAnimationName))
	{
		TArray<FName> AvailableNames;
		VisualComponent->GetAvailableAnimationNames(AvailableNames);
		if (AvailableNames.Num() > 0)
		{
			ResolvedAnimationName = AvailableNames[0];
		}
	}
	VisualComponent->PlayAnimationByName(ResolvedAnimationName, bLoop);

	//按配置的最大寿命兜底，防止缺失完成事件的骨骼特效永久残留
	if (LifetimeSeconds > 0.0f)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(LifetimeTimerHandle, this,
				&ACleanSoftTissueBattleEffectActor::HandleEffectLifetimeElapsed, LifetimeSeconds, false);
		}
	}
}

//按弹道方式初始化：从起点直线飞向终点，到达即销毁
void ACleanSoftTissueBattleEffectActor::InitializeProjectile(const FUnitSpineAssetEntry& SpineEntry,
	const FVector& StartLocation, const FVector& EndLocation, float MoveSpeed, float InVisualScale,
	FName RequestedAnimationName)
{
	SetActorLocation(StartLocation);
	ProjectileTargetLocation = EndLocation;
	ProjectileMoveSpeed = FMath::Max(1.0f, MoveSpeed);
	bProjectileActive = true;
	SetActorTickEnabled(true);

	//弹道本体按循环播放，由到达判定收尾
	InitializeEffect(SpineEntry, InVisualScale, true, 0.0f, RequestedAnimationName);
}

//每帧推进弹道位移
void ACleanSoftTissueBattleEffectActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bProjectileActive || bEffectPaused)
	{
		return;
	}

	const FVector CurrentLocation = GetActorLocation();
	const FVector ToTarget = ProjectileTargetLocation - CurrentLocation;
	const float RemainingDistance = static_cast<float>(ToTarget.Size());
	const float StepDistance = ProjectileMoveSpeed * SpeedMultiplier * DeltaSeconds;
	if (RemainingDistance <= StepDistance || RemainingDistance <= KINDA_SMALL_NUMBER)
	{
		//到达目标点后立即销毁，命中特效由受击特效承载
		Destroy();
		return;
	}
	SetActorLocation(CurrentLocation + ToTarget.GetSafeNormal() * StepDistance);
}

//销毁前解绑舞台委托与定时器
void ACleanSoftTissueBattleEffectActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UCleanSoftTissueBattleStageComponent* PreviousStage = ObservedStageComponent.Get())
	{
		PreviousStage->OnStageReset.RemoveDynamic(this, &ACleanSoftTissueBattleEffectActor::HandleStageReset);
	}
	ObservedStageComponent.Reset();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LifetimeTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}
//*******************************************************************特效初始化*******************************************************************//


//*******************************************************************自毁与清理*******************************************************************//
//响应舞台重置，自动清理残留特效
void ACleanSoftTissueBattleEffectActor::HandleStageReset()
{
	Destroy();
}

//特效播放完毕后自毁
void ACleanSoftTissueBattleEffectActor::HandleEffectAnimationFinished(FName AnimationName)
{
	Destroy();
}

//寿命兜底自毁
void ACleanSoftTissueBattleEffectActor::HandleEffectLifetimeElapsed()
{
	Destroy();
}
//*******************************************************************自毁与清理*******************************************************************//
