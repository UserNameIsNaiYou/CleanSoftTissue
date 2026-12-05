#include "Gameplay/Battle/CleanSoftTissueBattleStageComponent.h"

#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UnrealClient.h"

namespace
{
	const TCHAR* DefaultSpineRegistryPath = TEXT("/Game/Data/DA_BattleSpineRegistry.DA_BattleSpineRegistry"); //默认骨骼总表路径
	const TCHAR* StageBackdropMeshPath = TEXT("/Engine/BasicShapes/Plane.Plane"); //舞台背景面片网格
	const TCHAR* StageBackdropMaterialPath = TEXT("/Game/Maps/Test/Shared/Scene/M_BattleQuad.M_BattleQuad"); //舞台背景Unlit材质
	const TCHAR* StageBackdropTexturePath = TEXT("/Game/Art/ui/ui_bg_qianli.ui_bg_qianli"); //水墨千里江山背景纹理
	const FName StageBackdropTextureParam(TEXT("QuadTex")); //M_BattleQuad的纹理参数名
	constexpr float StageBackdropDepthY = -180.0f; //背景板位于角色身后，避免遮挡Spine2D实体
	constexpr float StageBackdropDesignAspect = 16.0f / 9.0f; //水墨背景纹理原生宽高比（2560x1440）
	constexpr float StageBackdropPlaneUnitSize = 100.0f; //Engine/BasicShapes/Plane默认边长（cm）
	constexpr float StageBackdropCoverBleed = 1.01f; //边缘留1%余量，避免亚像素黑边
}

//*******************************************************************生命周期*******************************************************************//
//构造无Tick的舞台组件
UCleanSoftTissueBattleStageComponent::UCleanSoftTissueBattleStageComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

//进入场景时生成舞台相机并锁定视角
void UCleanSoftTissueBattleStageComponent::BeginPlay()
{
	Super::BeginPlay();
	InitializeStage();
}

//退出时清场并销毁舞台相机
void UCleanSoftTissueBattleStageComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearStage();
	ShutdownStage();
	Super::EndPlay(EndPlayReason);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************舞台控制*******************************************************************//
//生成正交舞台相机，水墨背景并锁定视角
void UCleanSoftTissueBattleStageComponent::InitializeStage()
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

//销毁舞台相机与背景
void UCleanSoftTissueBattleStageComponent::ShutdownStage()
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

	RestoreStageCamera();

	if (IsValid(StageCamera))
	{
		StageCamera->Destroy();
	}
	StageCamera = nullptr;
}

//销毁场上单位并广播舞台重置
void UCleanSoftTissueBattleStageComponent::ClearStage()
{
	for (TPair<FName, TObjectPtr<ACleanSoftTissueUnit>>& UnitEntry : StageUnits)
	{
		if (IsValid(UnitEntry.Value))
		{
			UnitEntry.Value->Destroy();
		}
	}
	StageUnits.Reset();
	OnStageReset.Broadcast();
}

//按战报开场快照生成双方单位
bool UCleanSoftTissueBattleStageComponent::BuildStageFromPacket(const FBattleReplayPacket& Packet)
{
	ClearStage();

	bool bSpawnedAny = false;
	for (const FBattleReplaySide* Side : { &Packet.InitialSides.Myself, &Packet.InitialSides.Enemy })
	{
		if (Side->bHasCharacter && SpawnStageUnit(Side->Character))
		{
			bSpawnedAny = true;
		}
		if (Side->bHasPet && SpawnStageUnit(Side->Pet))
		{
			bSpawnedAny = true;
		}
	}

	if (!bSpawnedAny)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleStageComponent::BuildStageFromPacket no unit spawned"));
		return false;
	}
	print(Battle, Display, TEXT("UCleanSoftTissueBattleStageComponent::BuildStageFromPacket units=%d"), StageUnits.Num());
	return true;
}
//*******************************************************************舞台控制*******************************************************************//


//*******************************************************************单位查询*******************************************************************//
//按身份标签精确查找场上单位
ACleanSoftTissueUnit* UCleanSoftTissueBattleStageComponent::FindStageUnit(FName UnitTag) const
{
	const TObjectPtr<ACleanSoftTissueUnit>* FoundUnit = StageUnits.Find(UnitTag);
	if (!FoundUnit || !IsValid(*FoundUnit))
	{
		return nullptr;
	}
	return FoundUnit->Get();
}

//获取场上全部单位
TArray<ACleanSoftTissueUnit*> UCleanSoftTissueBattleStageComponent::GetStageUnits() const
{
	TArray<ACleanSoftTissueUnit*> Units;
	Units.Reserve(StageUnits.Num());
	for (const TPair<FName, TObjectPtr<ACleanSoftTissueUnit>>& UnitEntry : StageUnits)
	{
		if (IsValid(UnitEntry.Value))
		{
			Units.Add(UnitEntry.Value.Get());
		}
	}
	return Units;
}
//*******************************************************************单位查询*******************************************************************//


//*******************************************************************舞台搭建*******************************************************************//
//生成正视XZ平面的2D正交舞台相机
void UCleanSoftTissueBattleStageComponent::SpawnStageCamera()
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
	StageCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CleanSoftTissueBattleRule::StageCameraLocation,
		CleanSoftTissueBattleRule::StageCameraRotation, SpawnParameters);
	if (!StageCamera)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleStageComponent::SpawnStageCamera spawn failed"));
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
void UCleanSoftTissueBattleStageComponent::SpawnStageBackdrop()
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
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleStageComponent::SpawnStageBackdrop missing backdrop asset"));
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
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleStageComponent::SpawnStageBackdrop spawn failed"));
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
void UCleanSoftTissueBattleStageComponent::UpdateStageBackdropScale()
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
void UCleanSoftTissueBattleStageComponent::HideDefaultStagePawns()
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

//锁定本地玩家视角到舞台相机
bool UCleanSoftTissueBattleStageComponent::TryBindStageCamera()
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

	if (!bSavedCameraState)
	{
		BoundPlayerController = PlayerController;
		bPreviousAutoManageCamera = PlayerController->bAutoManageActiveCameraTarget;
		AActor* CurrentTarget = PlayerController->GetViewTarget();
		PreviousViewTarget = (CurrentTarget && CurrentTarget != StageCamera) ? CurrentTarget : nullptr;
		bSavedCameraState = true;
	}

	PlayerController->bAutoManageActiveCameraTarget = false;
	PlayerController->SetViewTarget(StageCamera);
	return PlayerController->GetViewTarget() == StageCamera;
}

//退出舞台时归还原视角目标与自动相机开关
void UCleanSoftTissueBattleStageComponent::RestoreStageCamera()
{
	if (!bSavedCameraState)
	{
		return;
	}

	APlayerController* PlayerController = BoundPlayerController.Get();
	if (!IsValid(PlayerController))
	{
		if (UWorld* World = GetWorld())
		{
			PlayerController = World->GetFirstPlayerController();
		}
	}

	if (IsValid(PlayerController))
	{
		PlayerController->bAutoManageActiveCameraTarget = bPreviousAutoManageCamera;
		if (!IsValid(StageCamera) || PlayerController->GetViewTarget() == StageCamera)
		{
			AActor* TargetToRestore = PreviousViewTarget.IsValid() ? PreviousViewTarget.Get() : static_cast<AActor*>(PlayerController->GetPawn());
			if (IsValid(TargetToRestore))
			{
				PlayerController->SetViewTarget(TargetToRestore);
			}
			else
			{
				PlayerController->SetViewTarget(PlayerController);
			}
		}
	}

	BoundPlayerController = nullptr;
	PreviousViewTarget = nullptr;
	bPreviousAutoManageCamera = true;
	bSavedCameraState = false;
}
//*******************************************************************舞台搭建*******************************************************************//


//*******************************************************************单位生成*******************************************************************//
//按快照生成单个单位并套用骨骼与朝向
ACleanSoftTissueUnit* UCleanSoftTissueBattleStageComponent::SpawnStageUnit(const FBattleReplayUnitSnapshot& Snapshot)
{
	UWorld* World = GetWorld();
	if (!World || Snapshot.UnitTag.IsNone())
	{
		return nullptr;
	}
	if (StageUnits.Contains(Snapshot.UnitTag))
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleStageComponent::SpawnStageUnit duplicate unit tag=%s"), *Snapshot.UnitTag.ToString());
		return nullptr;
	}

	const bool bIsPet = Snapshot.UnitTag.ToString().EndsWith(TEXT(".Pet"));
	TSubclassOf<ACleanSoftTissueUnit> UnitClass = bIsPet
		? CleanSoftTissueBattleRule::GetDefaultPetUnitClass()
		: (Snapshot.Team == EBattleTeam::Enemy
			? CleanSoftTissueBattleRule::GetDefaultEnemyUnitClass()
			: CleanSoftTissueBattleRule::GetDefaultFriendlyUnitClass());
	if (!UnitClass)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleStageComponent::SpawnStageUnit missing unit class tag=%s"), *Snapshot.UnitTag.ToString());
		return nullptr;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform SpawnTransform(FRotator::ZeroRotator, ResolveUnitStageLocation(Snapshot.Team, bIsPet));
	ACleanSoftTissueUnit* SpawnedUnit = World->SpawnActor<ACleanSoftTissueUnit>(UnitClass, SpawnTransform, SpawnParameters);
	if (!SpawnedUnit)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleStageComponent::SpawnStageUnit spawn failed tag=%s"), *Snapshot.UnitTag.ToString());
		return nullptr;
	}

	StageUnits.Add(Snapshot.UnitTag, SpawnedUnit);
	SpawnedUnit->SetUnitDisplayName(Snapshot.DisplayName);
	if (Snapshot.Scale > 0.0f && !FMath::IsNearlyEqual(Snapshot.Scale, 1.0f))
	{
		SpawnedUnit->SetActorScale3D(FVector(Snapshot.Scale));
	}

	if (UCleanSoftTissueUnitVisualComponent* VisualComponent = SpawnedUnit->GetVisualComponent())
	{
		if (!VisualComponent->SpineRegistry)
		{
			VisualComponent->SpineRegistry = LoadObject<UCleanSoftTissueSpineRegistryAsset>(nullptr, DefaultSpineRegistryPath);
		}
		const FGameplayTag SpineTag = FGameplayTag::RequestGameplayTag(Snapshot.SpineTag, false);
		if (SpineTag.IsValid())
		{
			VisualComponent->FindOneSpineByTag(SpineTag);
		}
		else
		{
			print(Battle, Warning, TEXT("UCleanSoftTissueBattleStageComponent::SpawnStageUnit unregistered spine tag=%s"), *Snapshot.SpineTag.ToString());
		}
		VisualComponent->SetFacing(Snapshot.Team == EBattleTeam::Enemy
			? ECleanSoftTissueUnitFacing::Left
			: ECleanSoftTissueUnitFacing::Right);
		VisualComponent->PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot::Idle, true);
	}
	return SpawnedUnit;
}

//按阵营与身份解析2D舞台默认站位
FVector UCleanSoftTissueBattleStageComponent::ResolveUnitStageLocation(EBattleTeam Team, bool bIsPet)
{
	if (Team == EBattleTeam::Enemy)
	{
		return bIsPet ? CleanSoftTissueBattleRule::EnemyPetSlotLocation : CleanSoftTissueBattleRule::EnemyCharacterSlotLocation;
	}
	return bIsPet ? CleanSoftTissueBattleRule::MyselfPetSlotLocation : CleanSoftTissueBattleRule::MyselfCharacterSlotLocation;
}
//*******************************************************************单位生成*******************************************************************//
