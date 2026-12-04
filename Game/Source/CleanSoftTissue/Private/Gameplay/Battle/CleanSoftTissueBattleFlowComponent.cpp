#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UnrealClient.h"

namespace
{
	constexpr float BattleTimeEpsilon = 0.0001f; //剩余时间比较时能接受的误差
	const TCHAR* DefaultSpineRegistryPath = TEXT("/Game/Data/DA_BattleSpineRegistry.DA_BattleSpineRegistry"); //默认骨骼总表路径
	const TCHAR* DefaultTrickTablePath = TEXT("/Game/Data/DT_Trick.DT_Trick"); //默认招式配置表路径
	const TCHAR* DefaultOccultismTablePath = TEXT("/Game/Data/DT_Occultism.DT_Occultism"); //默认秘术配置表路径
	const TCHAR* StageBackdropMeshPath = TEXT("/Engine/BasicShapes/Plane.Plane"); //舞台背景面片网格
	const TCHAR* StageBackdropMaterialPath = TEXT("/Game/Maps/Test/Shared/Scene/M_BattleQuad.M_BattleQuad"); //舞台背景Unlit材质
	const TCHAR* StageBackdropTexturePath = TEXT("/Game/Art/ui/ui_bg_qianli.ui_bg_qianli"); //水墨千里江山背景纹理
	const FName StageBackdropTextureParam(TEXT("QuadTex")); //M_BattleQuad的纹理参数名
	constexpr float StageBackdropDepthY = -180.0f; //背景板位于角色身后，避免遮挡Spine2D实体
	constexpr float StageBackdropDesignAspect = 16.0f / 9.0f; //水墨背景纹理原生宽高比（2560x1440）
	constexpr float StageBackdropPlaneUnitSize = 100.0f; //Engine/BasicShapes/Plane默认边长（cm）
	constexpr float StageBackdropCoverBleed = 1.01f; //边缘留1%余量，避免亚像素黑边

	//判断队列优先级：剩余时间优先，同时间立即插队优先于普通到期，同为立即插队死亡最优先，其余按入队序号
	bool IsHigherPriorityEntry(const FBattleActionQueueEntry& Candidate, const FBattleActionQueueEntry& Reference)
	{
		if (FMath::Abs(Candidate.RemainingTime - Reference.RemainingTime) > BattleTimeEpsilon)
		{
			return Candidate.RemainingTime < Reference.RemainingTime;
		}
		if (Candidate.bImmediate != Reference.bImmediate)
		{
			return Candidate.bImmediate;
		}
		if (Candidate.bImmediate && Reference.bImmediate)
		{
			const bool bCandidateDeath = CleanSoftTissueBattleGameplayTags::IsDeathTag(Candidate.ActionTag);
			const bool bReferenceDeath = CleanSoftTissueBattleGameplayTags::IsDeathTag(Reference.ActionTag);
			if (bCandidateDeath != bReferenceDeath)
			{
				return bCandidateDeath;
			}
		}
		return Candidate.Sequence < Reference.Sequence;
	}

	//按单位标签解析2D舞台默认站位
	FVector ResolveUnitStageLocation(const FGameplayTag& UnitTag)
	{
		using namespace CleanSoftTissueBattleGameplayTags;
		if (UnitTag == BattleUnitMyselfCharacter)
		{
			return CleanSoftTissueBattleRule::MyselfCharacterSlotLocation;
		}
		if (UnitTag == BattleUnitMyselfPet)
		{
			return CleanSoftTissueBattleRule::MyselfPetSlotLocation;
		}
		if (UnitTag == BattleUnitEnemyCharacter)
		{
			return CleanSoftTissueBattleRule::EnemyCharacterSlotLocation;
		}
		if (UnitTag == BattleUnitEnemyPet)
		{
			return CleanSoftTissueBattleRule::EnemyPetSlotLocation;
		}
		const bool bEnemySide = UnitTag.MatchesTag(BattleUnitEnemyRoot);
		const bool bPet = IsPetUnitTag(UnitTag);
		if (bEnemySide)
		{
			return bPet ? CleanSoftTissueBattleRule::EnemyPetSlotLocation : CleanSoftTissueBattleRule::EnemyCharacterSlotLocation;
		}
		return bPet ? CleanSoftTissueBattleRule::MyselfPetSlotLocation : CleanSoftTissueBattleRule::MyselfCharacterSlotLocation;
	}
}

//*******************************************************************生命周期*******************************************************************//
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
	ClearBattleStage();
	ShutdownStage();
	Super::EndPlay(EndPlayReason);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************舞台相机与清理控制*******************************************************************//
void UCleanSoftTissueBattleFlowComponent::InitializeStage()
{
	SpawnStageCamera();
	SpawnStageBackdrop();
	UpdateStageBackdropScale();
	HideDefaultStagePawns();
	TryBindStageCamera();

	if (!ViewportResizedHandle.IsValid())
	{
		ViewportResizedHandle = FViewport::ViewportResizedEvent.AddWeakLambda(this, [this](FViewport*, uint32)
		{
			UpdateStageBackdropScale();
		});
	}
}

void UCleanSoftTissueBattleFlowComponent::ShutdownStage()
{
	if (ViewportResizedHandle.IsValid())
	{
		FViewport::ViewportResizedEvent.Remove(ViewportResizedHandle);
		ViewportResizedHandle.Reset();
	}

	if (IsValid(StageBackdropActor))
	{
		StageBackdropActor->Destroy();
	}
	StageBackdropActor = nullptr;

	if (IsValid(StageCamera))
	{
		StageCamera->Destroy();
	}
	StageCamera = nullptr;
}

//销毁场上单位并重置运行状态，供离场或显式清场调用
void UCleanSoftTissueBattleFlowComponent::ClearBattleStage()
{
	ClearPreviousBattle();
}
//*******************************************************************舞台相机与清理控制*******************************************************************//


//*******************************************************************舞台搭建*******************************************************************//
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
		//锁定MaintainYFOV，使OrthoWidth固定对应垂直高度900cm（16:9视口水平宽度1600cm）
		CameraComponent->bOverrideAspectRatioAxisConstraint = true;
		CameraComponent->AspectRatioAxisConstraint = EAspectRatioAxisConstraint::AspectRatio_MaintainYFOV;
	}
}

//在2D单位身后生成水墨背景板，避免纯空世界黑底并让Spine角色位于背景与HUD之间
void UCleanSoftTissueBattleFlowComponent::SpawnStageBackdrop()
{
	if (IsValid(StageBackdropActor))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UStaticMesh* PlaneMesh = LoadObject<UStaticMesh>(nullptr, StageBackdropMeshPath);
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, StageBackdropMaterialPath);
	UTexture2D* BackdropTexture = LoadObject<UTexture2D>(nullptr, StageBackdropTexturePath);
	if (!PlaneMesh || !BaseMaterial || !BackdropTexture)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnStageBackdrop missing backdrop asset"));
		return;
	}

	//AActor没有默认RootComponent，先将位置与旋转赋给作为Root的MeshComponent再挂载，否则平面会留在原点平躺成黑底
	//Roll=-90使Plane局部+X（U:0->1）朝+X（屏幕左->右），局部+Y（V:1->0）朝+Z（上）
	const FVector BackdropLocation(
		CleanSoftTissueBattleRule::StageCameraLocation.X,
		StageBackdropDepthY,
		CleanSoftTissueBattleRule::StageCameraLocation.Z);
	const FRotator BackdropRotation(0.0f, 0.0f, -90.0f);

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParameters.ObjectFlags |= RF_Transient;
	AActor* BackdropActor = World->SpawnActor<AActor>(AActor::StaticClass(), BackdropLocation, BackdropRotation, SpawnParameters);
	if (!BackdropActor)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnStageBackdrop spawn failed"));
		return;
	}

	UStaticMeshComponent* MeshComponent = NewObject<UStaticMeshComponent>(BackdropActor, TEXT("StageBackdropMesh"));
	if (!MeshComponent)
	{
		BackdropActor->Destroy();
		return;
	}

	MeshComponent->SetStaticMesh(PlaneMesh);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetCastShadow(false);
	MeshComponent->SetRelativeLocation(BackdropLocation);
	MeshComponent->SetRelativeRotation(BackdropRotation);
	BackdropActor->SetRootComponent(MeshComponent);
	BackdropActor->AddInstanceComponent(MeshComponent);
	MeshComponent->RegisterComponent();

	if (UMaterialInstanceDynamic* DynamicMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, MeshComponent))
	{
		DynamicMaterial->SetTextureParameterValue(StageBackdropTextureParam, BackdropTexture);
		DynamicMaterial->SetScalarParameterValue(TEXT("Fade"), 1.0f);
		MeshComponent->SetMaterial(0, DynamicMaterial);
	}
	StageBackdropActor = BackdropActor;
	UpdateStageBackdropScale();
}

//按MaintainYFOV正交相机与视口实时比例缩放背景板，确保四边全屏无黑边且不拉伸纹理
void UCleanSoftTissueBattleFlowComponent::UpdateStageBackdropScale()
{
	if (!IsValid(StageBackdropActor))
	{
		return;
	}

	UStaticMeshComponent* MeshComponent = Cast<UStaticMeshComponent>(StageBackdropActor->GetRootComponent());
	if (!MeshComponent)
	{
		return;
	}

	const UWorld* World = GetWorld();
	float ViewportAspect = StageBackdropDesignAspect;
	if (World)
	{
		if (UGameViewportClient* GameViewport = World->GetGameViewport())
		{
			FVector2D ViewportSize = FVector2D::ZeroVector;
			GameViewport->GetViewportSize(ViewportSize);
			if (ViewportSize.X > 1.0 && ViewportSize.Y > 1.0)
			{
				ViewportAspect = static_cast<float>(ViewportSize.X / ViewportSize.Y);
			}
		}
		else if (const APlayerController* PlayerController = World->GetFirstPlayerController())
		{
			int32 SizeX = 0;
			int32 SizeY = 0;
			PlayerController->GetViewportSize(SizeX, SizeY);
			if (SizeX > 1 && SizeY > 1)
			{
				ViewportAspect = static_cast<float>(SizeX) / static_cast<float>(SizeY);
			}
		}
	}

	//MaintainYFOV下StageCameraOrthoWidth实为垂直可见高度（900cm），水平宽度随视口比例展开
	const float VisibleHeight = FMath::Max(100.0f, CleanSoftTissueBattleRule::StageCameraOrthoWidth);
	const float VisibleWidth = VisibleHeight * ViewportAspect;
	const float TargetWidth = FMath::Max(VisibleWidth, VisibleHeight * StageBackdropDesignAspect) * StageBackdropCoverBleed;
	const float TargetHeight = TargetWidth / StageBackdropDesignAspect;
	MeshComponent->SetRelativeScale3D(FVector(
		TargetWidth / StageBackdropPlaneUnitSize,
		TargetHeight / StageBackdropPlaneUnitSize,
		1.0f));
}

//GameMode默认在（0,0,0）生成带球体网格的DefaultPawn，无光照场景下会正交投成中央黑圆，进入舞台时统一隐藏
void UCleanSoftTissueBattleFlowComponent::HideDefaultStagePawns()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<ADefaultPawn> Iterator(World); Iterator; ++Iterator)
	{
		if (ADefaultPawn* DefaultPawn = *Iterator)
		{
			DefaultPawn->SetActorHiddenInGame(true);
			DefaultPawn->SetActorEnableCollision(false);
		}
	}
}

bool UCleanSoftTissueBattleFlowComponent::TryBindStageCamera()
{
	UWorld* World = GetWorld();
	if (!World || !IsValid(StageCamera))
	{
		return false;
	}

	HideDefaultStagePawns();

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
//*******************************************************************舞台搭建*******************************************************************//


//*******************************************************************Unit与技能配置*******************************************************************//
//按SkillTag以原生O（1）哈希先查DT_Trick再查DT_Occultism，未配置表指针时延迟加载默认资产
const FSkillConfigRow* UCleanSoftTissueBattleFlowComponent::FindSkillRowByTag(const FGameplayTag& SkillTag) const
{
	if (!SkillTag.IsValid())
	{
		return nullptr;
	}

	auto LookupInTable = [&SkillTag](TObjectPtr<UDataTable>& TableSlot, const TCHAR* DefaultAssetPath) -> const FSkillConfigRow*
	{
		const UDataTable* ResolvedTable = TableSlot.Get();
		if (!ResolvedTable)
		{
			UDataTable* LoadedTable = LoadObject<UDataTable>(nullptr, DefaultAssetPath);
			TableSlot = LoadedTable;
			ResolvedTable = LoadedTable;
		}
		if (!ResolvedTable || !ResolvedTable->RowStruct)
		{
			return nullptr;
		}

		const FName RowKey = SkillTag.GetTagName();
		if (ResolvedTable->RowStruct->IsChildOf(FTrickConfigRow::StaticStruct()))
		{
			if (const FTrickConfigRow* FoundRow = ResolvedTable->FindRow<FTrickConfigRow>(
				RowKey, TEXT("UCleanSoftTissueBattleFlowComponent::FindSkillRowByTag"), false))
			{
				return FoundRow;
			}
		}
		else if (ResolvedTable->RowStruct->IsChildOf(FOccultismConfigRow::StaticStruct()))
		{
			if (const FOccultismConfigRow* FoundRow = ResolvedTable->FindRow<FOccultismConfigRow>(
				RowKey, TEXT("UCleanSoftTissueBattleFlowComponent::FindSkillRowByTag"), false))
			{
				return FoundRow;
			}
		}
		else if (ResolvedTable->RowStruct->IsChildOf(FSkillConfigRow::StaticStruct()))
		{
			if (const FSkillConfigRow* FoundRow = ResolvedTable->FindRow<FSkillConfigRow>(
				RowKey, TEXT("UCleanSoftTissueBattleFlowComponent::FindSkillRowByTag"), false))
			{
				return FoundRow;
			}
		}

		for (const TPair<FName, uint8*>& RowEntry : ResolvedTable->GetRowMap())
		{
			const FSkillConfigRow* CandidateRow = reinterpret_cast<const FSkillConfigRow*>(RowEntry.Value);
			if (CandidateRow && CandidateRow->SkillTag == SkillTag)
			{
				return CandidateRow;
			}
		}
		return nullptr;
	};

	UCleanSoftTissueBattleFlowComponent* MutableSelf = const_cast<UCleanSoftTissueBattleFlowComponent*>(this);
	if (const FSkillConfigRow* TrickRow = LookupInTable(MutableSelf->TrickTable, DefaultTrickTablePath))
	{
		return TrickRow;
	}
	return LookupInTable(MutableSelf->OccultismTable, DefaultOccultismTablePath);
}

//GameplayTag-->类，未配置时先沿父级回退再按单位角色兜底默认C++类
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

	if (CleanSoftTissueBattleGameplayTags::IsPetUnitTag(UnitTag))
	{
		return CleanSoftTissueBattleRule::GetDefaultPetUnitClass();
	}
	if (UnitTag.MatchesTag(CleanSoftTissueBattleGameplayTags::BattleUnitEnemyRoot))
	{
		return CleanSoftTissueBattleRule::GetDefaultEnemyUnitClass();
	}
	if (UnitTag.MatchesTag(CleanSoftTissueBattleGameplayTags::BattleUnitMyselfRoot))
	{
		return CleanSoftTissueBattleRule::GetDefaultFriendlyUnitClass();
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
//*******************************************************************Unit与技能配置*******************************************************************//


//*******************************************************************外部接口*******************************************************************//
//开始战斗
void UCleanSoftTissueBattleFlowComponent::TryStartBattle(const FStartBattleData& InStartBattleData)
{
	if (bBattleStart)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattle battle already running"));
		return;
	}

	//上一场残留单位在这里统一销毁，终局期间单位保留展示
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
	//第1回合广播：各单位组件在订阅回调中自主处理开场触发器，回合Buff结算与间隔灵宠入队
	OnBattleRoundChanged.Broadcast(CurrentRound, MaxRound);

	if (bBattleStart)
	{
		ExecuteNextActionQueue();
	}
}

//停止战斗，主动中断只在尚未结算时回传一次异常结果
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

//加入队列：Flow只负责校验单位归属与标签合法性并维护时间排序队列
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
	QueueEntry.bImmediate = bImmediately;
	ActionQueue.Add(QueueEntry);
	return true;
}
//*******************************************************************外部接口*******************************************************************//


//*******************************************************************流程推进*******************************************************************//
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

	//先对既有队列条目扣除本次推进时间，避免后面回合广播新插队的行动被误扣时间
	for (int32 QueueIndex = 0; QueueIndex < ActionQueue.Num(); ++QueueIndex)
	{
		ActionQueue[QueueIndex].RemainingTime = (QueueIndex == NextActionIndex)
			? 0.0f
			: FMath::Max(0.0f, ActionQueue[QueueIndex].RemainingTime - ActionTime);
	}

	//跨过回合边界时推进回合并广播回合事件，由各单位自主处理Buff/DoT与灵宠入队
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
		if (CurrentRound > 1)
		{
			//先在当前回合广播前推进存活单位的RoundStart周期Effect，避免DoT致死与灵宠插队产生时序竞态
			AdvanceRoundStartTurnEffects();
			if (!bBattleStart)
			{
				return false;
			}
		}
		OnBattleRoundChanged.Broadcast(CurrentRound, MaxRound);
		if (!bBattleStart)
		{
			return false;
		}
	}

	//回合广播可能通过Buff/DoT或灵宠插入立即行动，重新选出最高优先级条目
	if (bRoundAdvanced)
	{
		if (!FindNextAction(NextActionIndex))
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::ExecuteNextActionQueue action queue empty after round broadcast"));
			ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
			return false;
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

	//流程只负责把ActionTag交给单位的战斗组件激活对应GA
	UCleanSoftTissueBattleComponent* BattleComponent = BattleUnit->FindComponentByClass<UCleanSoftTissueBattleComponent>();
	if (!BattleComponent || !BattleComponent->TryActivateBattleAbilityByTag(ExecutingTag))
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

//结算并广播战斗结果，场上单位保留供死亡动作定格展示（下次开战或离场时由ClearBattleStage清理）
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

	bBattleStart = false;
	ActionQueue.Reset();
	CurrentActiveActionTag = FGameplayTag();
	CurrentActiveUnit = nullptr;
	CurrentActiveBattleTeam = EBattleTeam::Invalid;

	OnBattleResultReturned.Broadcast(BattleResult);
}

//按FStartBattleData的阵营与Battle.Unit.*标签树查找单位类，生成单位并直接存入BattleUnits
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

	//遍历双方阵营下的全部单位标签，统一查BattleUnitClasses生成并写入BattleUnits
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

			//沿父级链从BattleUnitClasses解析单位类，统一只需TSubclassOf<ACleanSoftTissueUnit>
			TSubclassOf<ACleanSoftTissueUnit> BattleUnitClass = ResolveBattleUnitClass(UnitTag);
			if (!BattleUnitClass)
			{
				print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits missing unit class tag=%s"), *UnitTag.ToString());
				ClearPreviousBattle();
				return false;
			}

			const FTransform SpawnTransform(FRotator::ZeroRotator, ResolveUnitStageLocation(UnitTag));
			ACleanSoftTissueUnit* SpawnedUnit = World->SpawnActor<ACleanSoftTissueUnit>(BattleUnitClass, SpawnTransform, SpawnParameters);
			if (!SpawnedUnit)
			{
				print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnBattleUnits spawn failed tag=%s"), *UnitTag.ToString());
				ClearPreviousBattle();
				return false;
			}

			//生成后立即写入BattleUnits，既供后期按标签查找，也确保后续初始化失败时能被ClearPreviousBattle统一销毁
			BattleUnits.Add(UnitTag, SpawnedUnit);

			//按需兜底默认骨骼总表并套用Spine骨骼与体型缩放
			UCleanSoftTissueUnitVisualComponent* VisualComponent = SpawnedUnit->GetVisualComponent();
			if (VisualComponent && UnitData.SpineTag.IsValid())
			{
				if (!VisualComponent->SpineRegistry)
				{
					VisualComponent->SpineRegistry = LoadObject<UCleanSoftTissueSpineRegistryAsset>(nullptr, DefaultSpineRegistryPath);
				}
				VisualComponent->FindOneSpineByTag(UnitData.SpineTag);
			}
			if (UnitData.VisualScale > 0.0f && !FMath::IsNearlyEqual(UnitData.VisualScale, 1.0f))
			{
				SpawnedUnit->SetActorScale3D(FVector(UnitData.VisualScale));
			}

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

			if (VisualComponent)
			{
				VisualComponent->SetFacing(BattleTeam == EBattleTeam::Myself ? ECleanSoftTissueUnitFacing::Right : ECleanSoftTissueUnitFacing::Left);
				VisualComponent->PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot::Idle, true);
			}
		}
	}

	return true;
}

//推进全部存活单位回合开始阶段的回合制GE与周期DoT结算
void UCleanSoftTissueBattleFlowComponent::AdvanceRoundStartTurnEffects()
{
	TArray<TWeakObjectPtr<ACleanSoftTissueUnit>> SnapshotUnits;
	SnapshotUnits.Reserve(BattleUnits.Num());
	for (const TPair<FGameplayTag, TObjectPtr<ACleanSoftTissueUnit>>& Pair : BattleUnits)
	{
		if (IsValid(Pair.Value) && CleanSoftTissueBattleHelper::IsUnitAlive(Pair.Value))
		{
			SnapshotUnits.Add(Pair.Value);
		}
	}

	for (const TWeakObjectPtr<ACleanSoftTissueUnit>& UnitPtr : SnapshotUnits)
	{
		if (!bBattleStart)
		{
			break;
		}
		ACleanSoftTissueUnit* Unit = UnitPtr.Get();
		if (!IsValid(Unit) || !CleanSoftTissueBattleHelper::IsUnitAlive(Unit))
		{
			continue;
		}
		if (UCleanSoftTissueBattleComponent* BattleComponent = Unit->FindComponentByClass<UCleanSoftTissueBattleComponent>())
		{
			BattleComponent->AdvanceTurnEffects(CleanSoftTissueBattleGameplayTags::BattleTickRoundStart);
		}
	}
}
//*******************************************************************流程推进*******************************************************************//
