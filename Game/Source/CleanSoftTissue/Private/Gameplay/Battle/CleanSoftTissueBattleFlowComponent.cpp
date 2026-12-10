#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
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
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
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

	//技能表现参数：震屏受前庭安全上限约束，顿帧只压个体时间
	constexpr float MaxCameraTrauma = 0.35f; //单次震屏创伤上限
	constexpr float MaxCameraShakeOffset = 26.0f; //满创伤时的最大相机偏移（cm）
	constexpr float HitStopTimeDilation = 0.05f; //顿帧期间参战单位的个体时间倍率
	constexpr float MaxHitStopSeconds = 0.12f; //顿帧最长时长
	const FLinearColor HitFlashColor = FLinearColor(2.2f, 2.2f, 2.4f, 1.0f); //闪白顶点色
	const TArray<float> HitStopSecondsByTier = { 0.0f, 0.04f, 0.06f, 0.09f }; //按档位的顿帧时长

	//分层音效：起手、命中体、尾音三段，素材缺失时静默跳过
	const TCHAR* SkillSfxPaths[] = {
		TEXT("/Game/Sound/SFX/sfx_skill_attack.sfx_skill_attack"),
		TEXT("/Game/Sound/SFX/sfx_skill_hit.sfx_skill_hit"),
		TEXT("/Game/Sound/SFX/sfx_skill_tail.sfx_skill_tail")
	};

	//按路径取音效并缓存，避免每次命中都重新加载
	USoundBase* ResolveSkillSfx(int32 Index)
	{
		static TMap<int32, TWeakObjectPtr<USoundBase>> SfxCache;
		if (const TWeakObjectPtr<USoundBase>* Cached = SfxCache.Find(Index))
		{
			if (Cached->IsValid())
			{
				return Cached->Get();
			}
		}
		if (!SkillSfxPaths[Index])
		{
			return nullptr;
		}
		USoundBase* Loaded = LoadObject<USoundBase>(nullptr, SkillSfxPaths[Index]);
		SfxCache.Add(Index, Loaded);
		return Loaded;
	}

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
	PrimaryComponentTick.bCanEverTick = true;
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

	//战报状态必须逐场清零，否则第二场起伤害占比与死因是累计值
	AllyDamageByName.Reset();
	HeroDamageTaken = 0.0;
	RecordedKillerName.Reset();
	RecordedLethalSkillName.Reset();

	//表现状态同样逐场归零，避免上一场的震屏与闪白带进新一场
	CameraTrauma = 0.0;
	HitStopRemainingSeconds = 0.0;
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
			ACleanSoftTissueUnit* SpawnedUnit = SpawnFormationUnit(BattleTeam, UnitEntry.Value, UnitEntry.Key, MAX_int32);
			if (!SpawnedUnit)
			{
				ClearPreviousBattle();
				return false;
			}
		}
	}

	RefreshSlotLocations();
	return true;
}

//生成一个编队单位并写入槽位，SlotIndex为MAX_int32表示追加到队尾
ACleanSoftTissueUnit* UCleanSoftTissueBattleFlowComponent::SpawnFormationUnit(EBattleTeam BattleTeam,
	const FBattleUnitData& UnitData, const FGameplayTag& UnitTag, int32 SlotIndex)
{
	UWorld* World = GetWorld();
	if (!World || !UnitTag.IsValid() || BattleUnits.Contains(UnitTag))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnFormationUnit invalid unit tag=%s"), *UnitTag.ToString());
		return nullptr;
	}

	TSubclassOf<ACleanSoftTissueUnit> BattleUnitClass = ResolveBattleUnitClass(UnitTag);
	if (!BattleUnitClass)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnFormationUnit missing unit class tag=%s"), *UnitTag.ToString());
		return nullptr;
	}

	const FVector SpawnLocation = CleanSoftTissueBattleRule::MyselfCharacterSlotLocation;
	const FTransform SpawnTransform(FRotator::ZeroRotator, SpawnLocation);
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACleanSoftTissueUnit* SpawnedUnit = World->SpawnActor<ACleanSoftTissueUnit>(BattleUnitClass, SpawnTransform, SpawnParameters);
	if (!SpawnedUnit)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnFormationUnit spawn failed tag=%s"), *UnitTag.ToString());
		return nullptr;
	}

	BattleUnits.Add(UnitTag, SpawnedUnit);

	TArray<TObjectPtr<ACleanSoftTissueUnit>>& Slots = GetSlotArray(BattleTeam);
	const int32 InsertIndex = (SlotIndex == MAX_int32) ? Slots.Num() : FMath::Clamp(SlotIndex, 0, Slots.Num());
	Slots.Insert(SpawnedUnit, InsertIndex);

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

	UCleanSoftTissueBattleComponent* BattleComponent = NewObject<UCleanSoftTissueBattleComponent>(SpawnedUnit, TEXT("BattleComponent"));
	if (!BattleComponent)
	{
		return nullptr;
	}
	SpawnedUnit->AddInstanceComponent(BattleComponent);
	BattleComponent->RegisterComponent();
	if (!BattleComponent->InitializeBattleUnit(BattleTeam, UnitTag, UnitData, this))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::SpawnFormationUnit unit init failed tag=%s"), *UnitTag.ToString());
		return nullptr;
	}

	if (VisualComponent)
	{
		VisualComponent->SetFacing(BattleTeam == EBattleTeam::Myself ? ECleanSoftTissueUnitFacing::Right : ECleanSoftTissueUnitFacing::Left);
		VisualComponent->PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot::Idle, true);
	}
	return SpawnedUnit;
}

//按前后顺序开战：先销毁上一场单位，再逐槽生成双方编队并启动第1回合
void UCleanSoftTissueBattleFlowComponent::TryStartBattleWithFormation(const TArray<FBattleUnitData>& AllyUnitsFrontToBack,
	const TArray<FBattleUnitData>& EnemyUnitsFrontToBack, int32 InRoundCap)
{
	if (bBattleStart)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattleWithFormation battle already running"));
		return;
	}

	ClearPreviousBattle();

	if (AllyUnitsFrontToBack.IsEmpty() || EnemyUnitsFrontToBack.IsEmpty() ||
		AllyUnitsFrontToBack.Num() > 5 || EnemyUnitsFrontToBack.Num() > 5)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattleWithFormation invalid formation ally=%d enemy=%d"),
			AllyUnitsFrontToBack.Num(), EnemyUnitsFrontToBack.Num());
		ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
		return;
	}

	for (int32 SlotIndex = 0; SlotIndex < AllyUnitsFrontToBack.Num(); ++SlotIndex)
	{
		const FGameplayTag UnitTag = CleanSoftTissueBattleGameplayTags::GetSlotUnitTag(EBattleTeam::Myself, SlotIndex);
		if (!SpawnFormationUnit(EBattleTeam::Myself, AllyUnitsFrontToBack[SlotIndex], UnitTag, SlotIndex))
		{
			ClearPreviousBattle();
			ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
			return;
		}
	}
	for (int32 SlotIndex = 0; SlotIndex < EnemyUnitsFrontToBack.Num(); ++SlotIndex)
	{
		const FGameplayTag UnitTag = CleanSoftTissueBattleGameplayTags::GetSlotUnitTag(EBattleTeam::Enemy, SlotIndex);
		if (!SpawnFormationUnit(EBattleTeam::Enemy, EnemyUnitsFrontToBack[SlotIndex], UnitTag, SlotIndex))
		{
			ClearPreviousBattle();
			ReturnBattleResult(EBattleEndReason::Error, EBattleTeam::Invalid);
			return;
		}
	}

	RefreshSlotLocations();

	bBattleStart = true;
	CurrentDistance = 0.0f;
	CurrentRound = 1;
	MaxRound = FMath::Clamp(InRoundCap, 1, CleanSoftTissueBattleRule::MaxRoundLimit);
	NextSummonIndex = 0;
	print(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::TryStartBattleWithFormation started ally=%d enemy=%d maxRound=%d"),
		AllySlots.Num(), EnemySlots.Num(), MaxRound);

	OnBattleStarted.Broadcast();
	OnBattleRoundChanged.Broadcast(CurrentRound, MaxRound);
	if (bBattleStart)
	{
		ExecuteNextActionQueue();
	}
}

//取阵营槽位数组
TArray<TObjectPtr<ACleanSoftTissueUnit>>& UCleanSoftTissueBattleFlowComponent::GetSlotArray(EBattleTeam BattleTeam)
{
	return BattleTeam == EBattleTeam::Myself ? AllySlots : EnemySlots;
}

//取阵营槽位数组只读
const TArray<TObjectPtr<ACleanSoftTissueUnit>>& UCleanSoftTissueBattleFlowComponent::GetSlotArray(EBattleTeam BattleTeam) const
{
	return BattleTeam == EBattleTeam::Myself ? AllySlots : EnemySlots;
}

//把阵亡单位移出槽位并保持存活单位连续占据0到N-1
void UCleanSoftTissueBattleFlowComponent::PruneDeadSlots()
{
	bool bChanged = false;
	for (EBattleTeam BattleTeam : { EBattleTeam::Myself, EBattleTeam::Enemy })
	{
		TArray<TObjectPtr<ACleanSoftTissueUnit>>& Slots = GetSlotArray(BattleTeam);
		const int32 BeforeCount = Slots.Num();

		//保序过滤：存活单位仍按从前到后连续排列，顺序不得被打乱
		TArray<TObjectPtr<ACleanSoftTissueUnit>> SurvivingSlots;
		SurvivingSlots.Reserve(BeforeCount);
		for (const TObjectPtr<ACleanSoftTissueUnit>& CandidateUnit : Slots)
		{
			if (IsValid(CandidateUnit) && CleanSoftTissueBattleHelper::IsUnitAlive(CandidateUnit))
			{
				SurvivingSlots.Add(CandidateUnit);
			}
		}
		Slots = MoveTemp(SurvivingSlots);
		if (Slots.Num() != BeforeCount)
		{
			bChanged = true;
		}
	}
	if (bChanged)
	{
		RefreshSlotLocations();
		OnFormationUpdated.Broadcast();
	}
}

//按槽位顺序刷新2D站位坐标，前排靠中线并靠下，后排依次后退并抬高避免遮挡
void UCleanSoftTissueBattleFlowComponent::RefreshSlotLocations()
{
	for (EBattleTeam BattleTeam : { EBattleTeam::Myself, EBattleTeam::Enemy })
	{
		const TArray<TObjectPtr<ACleanSoftTissueUnit>>& Slots = GetSlotArray(BattleTeam);
		const float DirectionSign = (BattleTeam == EBattleTeam::Myself) ? -1.0f : 1.0f;
		for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
		{
			ACleanSoftTissueUnit* SlotUnit = Slots[SlotIndex];
			if (!IsValid(SlotUnit))
			{
				continue;
			}
			const FVector SlotLocation(
				DirectionSign * (320.0f + SlotIndex * 110.0f),
				0.0f,
				SlotIndex * 95.0f);
			//记录权威槽位站位，击退以加性偏移叠加，不回写基准
			SlotBaseLocations.Add(SlotUnit, SlotLocation);
			const FVector* KnockbackOffset = KnockbackOffsets.Find(SlotUnit);
			SlotUnit->SetActorLocation(SlotLocation + (KnockbackOffset ? *KnockbackOffset : FVector::ZeroVector));
		}
	}
}

//取该阵营最前排存活单位
ACleanSoftTissueUnit* UCleanSoftTissueBattleFlowComponent::GetFrontAliveUnit(EBattleTeam BattleTeam) const
{
	const TArray<TObjectPtr<ACleanSoftTissueUnit>>& Slots = GetSlotArray(BattleTeam);
	for (const TObjectPtr<ACleanSoftTissueUnit>& SlotUnit : Slots)
	{
		if (IsValid(SlotUnit) && CleanSoftTissueBattleHelper::IsUnitAlive(SlotUnit))
		{
			return SlotUnit;
		}
	}
	return nullptr;
}

//取该阵营主角
ACleanSoftTissueUnit* UCleanSoftTissueBattleFlowComponent::GetHeroUnit(EBattleTeam BattleTeam) const
{
	const TArray<TObjectPtr<ACleanSoftTissueUnit>>& Slots = GetSlotArray(BattleTeam);
	for (const TObjectPtr<ACleanSoftTissueUnit>& SlotUnit : Slots)
	{
		if (IsValid(SlotUnit) && IsHeroUnit(SlotUnit))
		{
			return SlotUnit;
		}
	}
	return nullptr;
}

//取该阵营存活单位数
int32 UCleanSoftTissueBattleFlowComponent::GetAliveUnitCount(EBattleTeam BattleTeam) const
{
	int32 AliveCount = 0;
	for (const TObjectPtr<ACleanSoftTissueUnit>& SlotUnit : GetSlotArray(BattleTeam))
	{
		if (IsValid(SlotUnit) && CleanSoftTissueBattleHelper::IsUnitAlive(SlotUnit))
		{
			++AliveCount;
		}
	}
	return AliveCount;
}

//按前后顺序取存活单位
void UCleanSoftTissueBattleFlowComponent::GetAliveUnits(EBattleTeam BattleTeam, TArray<ACleanSoftTissueUnit*>& OutUnits) const
{
	OutUnits.Reset();
	for (const TObjectPtr<ACleanSoftTissueUnit>& SlotUnit : GetSlotArray(BattleTeam))
	{
		if (IsValid(SlotUnit) && CleanSoftTissueBattleHelper::IsUnitAlive(SlotUnit))
		{
			OutUnits.Add(SlotUnit);
		}
	}
}

//按插入策略生成召唤物，己方存活已满5单位时忽略本次召唤
ACleanSoftTissueUnit* UCleanSoftTissueBattleFlowComponent::SummonUnit(EBattleTeam BattleTeam,
	const FBattleUnitData& UnitData, EXunDaoSummonInsert InsertPosition)
{
	if (GetAliveUnitCount(BattleTeam) >= 5)
	{
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::SummonUnit ally full, summon ignored"));
		return nullptr;
	}

	int32 InsertIndex = 0;
	const int32 AliveCount = GetAliveUnitCount(BattleTeam);
	switch (InsertPosition)
	{
	case EXunDaoSummonInsert::Front:
		InsertIndex = 0;
		break;
	case EXunDaoSummonInsert::Middle:
		InsertIndex = AliveCount / 2;
		break;
	case EXunDaoSummonInsert::Back:
	default:
		InsertIndex = AliveCount;
		break;
	}

	FGameplayTag SummonTag = CleanSoftTissueBattleGameplayTags::GetSummonUnitTag(BattleTeam, NextSummonIndex);
	int32 RetryCount = 0;
	while (BattleUnits.Contains(SummonTag) && RetryCount < 4)
	{
		NextSummonIndex = (NextSummonIndex + 1) % 4;
		SummonTag = CleanSoftTissueBattleGameplayTags::GetSummonUnitTag(BattleTeam, NextSummonIndex);
		++RetryCount;
	}
	if (BattleUnits.Contains(SummonTag))
	{
		return nullptr;
	}
	NextSummonIndex = (NextSummonIndex + 1) % 4;

	FBattleUnitData SummonData = UnitData;
	SummonData.bIsHero = false;
	SummonData.bIsSummon = true;
	SummonData.bIsCompanion = true;
	ACleanSoftTissueUnit* SummonedUnit = SpawnFormationUnit(BattleTeam, SummonData, SummonTag, InsertIndex);
	if (SummonedUnit)
	{
		RefreshSlotLocations();
		OnFormationUpdated.Broadcast();
	}
	return SummonedUnit;
}

//按角色表行键组装召唤物输入并生成，用于招式与秘法配置的召唤
ACleanSoftTissueUnit* UCleanSoftTissueBattleFlowComponent::SummonUnitByConfigID(EBattleTeam BattleTeam, FName SummonConfigID,
	EXunDaoSummonInsert InsertPosition)
{
	if (SummonConfigID.IsNone())
	{
		return nullptr;
	}

	if (!CharacterTable)
	{
		CharacterTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Character.DT_Character"));
	}
	if (!CharacterTable)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::SummonUnitByConfigID missing character table"));
		return nullptr;
	}

	const FCharacterConfigRow* SummonRow = CharacterTable->FindRow<FCharacterConfigRow>(
		SummonConfigID, TEXT("UCleanSoftTissueBattleFlowComponent::SummonUnitByConfigID"), false);
	if (!SummonRow)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleFlowComponent::SummonUnitByConfigID missing row=%s"), *SummonConfigID.ToString());
		return nullptr;
	}

	FBattleUnitData SummonData;
	SummonData.UnitName = FName(*SummonRow->DisplayName);
	SummonData.SpineTag = SummonRow->SpineTag;
	SummonData.VisualScale = FMath::Max(0.1f, SummonRow->VisualScale);
	SummonData.Attributes = SummonRow->Attributes;
	SummonData.bIsSummon = true;
	if (SummonRow->NormalAttackTrickTag.IsValid())
	{
		SummonData.BattleSkillTags.Add(SummonRow->NormalAttackTrickTag);
	}
	if (SummonRow->ActiveTrickTag.IsValid())
	{
		SummonData.BattleSkillTags.Add(SummonRow->ActiveTrickTag);
	}
	SummonData.BattleSkillTags.Append(SummonRow->OccultismTags);

	return SummonUnit(BattleTeam, SummonData, InsertPosition);
}

//单位死亡：出列前补，主角死亡判负，敌方全灭判胜，否则继续排程
//*******************************************************************技能表现*******************************************************************//
void UCleanSoftTissueBattleFlowComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	//震屏：创伤值按平方衰减，偏移只加在相机的横向与纵向，深度不动
	if (CameraTrauma > 0.0f)
	{
		CameraTrauma = FMath::Max(0.0f, CameraTrauma - DeltaTime * 1.6f);
	}
	if (IsValid(StageCamera))
	{
		const float ShakeAmount = bCameraShakeEnabled ? FMath::Min(1.0f, CameraTrauma) : 0.0f;
		const float ShakePower = ShakeAmount * ShakeAmount * MaxCameraShakeOffset;
		const FVector ShakeOffset(
			FMath::FRandRange(-ShakePower, ShakePower),
			0.0f,
			FMath::FRandRange(-ShakePower, ShakePower));
		StageCamera->SetActorLocation(CleanSoftTissueBattleRule::StageCameraLocation + ShakeOffset);
	}

	//击退：沿记录方向回弹到槽位基准点
	for (auto It = KnockbackRemainingSeconds.CreateIterator(); It; ++It)
	{
		ACleanSoftTissueUnit* Unit = It.Key();
		const float Remaining = It.Value() - DeltaTime;
		if (!IsValid(Unit) || Remaining <= 0.0f)
		{
			if (IsValid(Unit))
			{
				KnockbackOffsets.Remove(Unit);
				if (const FVector* BaseLocation = SlotBaseLocations.Find(Unit))
				{
					Unit->SetActorLocation(*BaseLocation);
				}
			}
			It.RemoveCurrent();
			continue;
		}
		It.Value() = Remaining;
		const float Alpha = Remaining / FMath::Max(0.01f, KnockbackTotalSeconds);
		if (const FVector* BaseLocation = SlotBaseLocations.Find(Unit))
		{
			const FVector* Offset = KnockbackOffsets.Find(Unit);
			Unit->SetActorLocation(*BaseLocation + (Offset ? *Offset * Alpha : FVector::ZeroVector));
		}
	}

	//伤害数字：持续上浮，失效后从列表摘除（销毁由寿命控制）
	for (int32 TextIndex = FloatingTextActors.Num() - 1; TextIndex >= 0; --TextIndex)
	{
		AActor* TextActor = FloatingTextActors[TextIndex];
		if (!IsValid(TextActor))
		{
			FloatingTextActors.RemoveAt(TextIndex);
			continue;
		}
		TextActor->AddActorWorldOffset(FVector(0.0f, 0.0f, 70.0f * DeltaTime));
	}

	//闪白：末期线性回落到原色
	for (auto It = FlashRemainingSeconds.CreateIterator(); It; ++It)
	{
		ACleanSoftTissueUnit* Unit = It.Key();
		const float Remaining = It.Value() - DeltaTime;
		if (!IsValid(Unit))
		{
			It.RemoveCurrent();
			continue;
		}
		UCleanSoftTissueUnitVisualComponent* Visual = Unit->GetVisualComponent();
		if (!Visual)
		{
			It.RemoveCurrent();
			continue;
		}
		if (Remaining <= 0.0f)
		{
			Visual->SetUnitTint(FLinearColor::White);
			It.RemoveCurrent();
			continue;
		}
		It.Value() = Remaining;
		const float Alpha = FMath::Clamp(Remaining / FMath::Max(0.01f, HitFlashTotalSeconds), 0.0f, 1.0f);
		Visual->SetUnitTint(FLinearColor::LerpUsingHSV(FLinearColor::White, HitFlashColor, Alpha));
	}
}

void UCleanSoftTissueBattleFlowComponent::AddCameraTrauma(float Amount)
{
	//单次与一秒累计都受前庭安全上限约束
	CameraTrauma = FMath::Min(MaxCameraTrauma, CameraTrauma + FMath::Max(0.0f, Amount));
}

void UCleanSoftTissueBattleFlowComponent::SetCameraShakeEnabled(bool bEnabled)
{
	bCameraShakeEnabled = bEnabled;
	if (!bEnabled)
	{
		CameraTrauma = 0.0f;
		if (IsValid(StageCamera))
		{
			StageCamera->SetActorLocation(CleanSoftTissueBattleRule::StageCameraLocation);
		}
	}
}

void UCleanSoftTissueBattleFlowComponent::RequestHitStop(float Seconds)
{
	if (Seconds <= 0.0f || !bBattleStart)
	{
		return;
	}
	HitStopRemainingSeconds = FMath::Max(HitStopRemainingSeconds, FMath::Min(Seconds, MaxHitStopSeconds));

	//只压参战单位的个体时间，不动全局，否则界面倒计时会被一起拖慢
	for (const TPair<FGameplayTag, TObjectPtr<ACleanSoftTissueUnit>>& UnitEntry : BattleUnits)
	{
		if (IsValid(UnitEntry.Value))
		{
			UnitEntry.Value->CustomTimeDilation = HitStopTimeDilation;
		}
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitStopTimerHandle);
		World->GetTimerManager().SetTimer(HitStopTimerHandle, this,
			&UCleanSoftTissueBattleFlowComponent::EndHitStop, HitStopRemainingSeconds, false);
	}
}

void UCleanSoftTissueBattleFlowComponent::EndHitStop()
{
	HitStopRemainingSeconds = 0.0f;
	for (const TPair<FGameplayTag, TObjectPtr<ACleanSoftTissueUnit>>& UnitEntry : BattleUnits)
	{
		if (IsValid(UnitEntry.Value))
		{
			UnitEntry.Value->CustomTimeDilation = 1.0f;
		}
	}
}

void UCleanSoftTissueBattleFlowComponent::ApplyHitFlash(ACleanSoftTissueUnit* TargetUnit, float Seconds)
{
	if (!IsValid(TargetUnit))
	{
		return;
	}
	UCleanSoftTissueUnitVisualComponent* Visual = TargetUnit->GetVisualComponent();
	if (!Visual)
	{
		return;
	}
	HitFlashTotalSeconds = FMath::Max(0.01f, Seconds);
	FlashRemainingSeconds.Add(TargetUnit, HitFlashTotalSeconds);
	Visual->SetUnitTint(HitFlashColor);
}

void UCleanSoftTissueBattleFlowComponent::ApplyKnockback(ACleanSoftTissueUnit* TargetUnit, const FVector& Direction,
	float Distance, float Seconds)
{
	if (!IsValid(TargetUnit) || Distance <= 0.0f)
	{
		return;
	}
	KnockbackTotalSeconds = FMath::Max(0.01f, Seconds);
	KnockbackOffsets.Add(TargetUnit, Direction.GetSafeNormal() * Distance);
	KnockbackRemainingSeconds.Add(TargetUnit, KnockbackTotalSeconds);
}

//按档位播放一整套技能表现：档位越高，震屏与顿帧越强
void UCleanSoftTissueBattleFlowComponent::PlaySkillPresentation(ACleanSoftTissueUnit* CasterUnit,
	ACleanSoftTissueUnit* TargetUnit, int32 Tier, double DamageAmount)
{
	if (!IsValid(TargetUnit))
	{
		return;
	}

	//击退方向由施法者指向受击者
	FVector KnockbackDirection = FVector::ZeroVector;
	if (IsValid(CasterUnit))
	{
		KnockbackDirection = (TargetUnit->GetActorLocation() - CasterUnit->GetActorLocation()).GetSafeNormal();
	}
	if (KnockbackDirection.IsNearlyZero())
	{
		KnockbackDirection = FVector(1.0f, 0.0f, 0.0f);
	}

	//变体池：同档位轮换三套轻微差异，避免同一表现看五十次后失效
	const int32 VariantIndex = PresentationVariantCounter % 3;
	++PresentationVariantCounter;
	const float VariantDistanceScale = 1.0f + (VariantIndex - 1) * 0.12f;
	const float VariantTraumaScale = 1.0f + (VariantIndex - 1) * 0.08f;

	//分层音效：起手与命中体同时播，高冲击档补一条尾音
	if (USoundBase* AttackSfx = ResolveSkillSfx(0))
	{
		UGameplayStatics::PlaySound2D(this, AttackSfx, 0.7f);
	}
	if (USoundBase* HitSfx = ResolveSkillSfx(1))
	{
		UGameplayStatics::PlaySound2D(this, HitSfx, FMath::Clamp(0.6f + Tier * 0.15f, 0.6f, 1.0f));
	}
	if (Tier >= 2)
	{
		if (USoundBase* TailSfx = ResolveSkillSfx(2))
		{
			UGameplayStatics::PlaySound2D(this, TailSfx, 0.5f);
		}
	}

	switch (FMath::Clamp(Tier, 0, 3))
	{
	case 0:
		AddCameraTrauma(0.10f * VariantTraumaScale);
		ApplyHitFlash(TargetUnit, 0.06f);
		ApplyKnockback(TargetUnit, KnockbackDirection, 12.0f * VariantDistanceScale, 0.08f);
		break;
	case 1:
		AddCameraTrauma(0.18f * VariantTraumaScale);
		ApplyHitFlash(TargetUnit, 0.08f);
		ApplyKnockback(TargetUnit, KnockbackDirection, 22.0f * VariantDistanceScale, 0.12f);
		RequestHitStop(HitStopSecondsByTier[1]);
		break;
	case 2:
		AddCameraTrauma(0.30f * VariantTraumaScale);
		ApplyHitFlash(TargetUnit, 0.10f);
		ApplyKnockback(TargetUnit, KnockbackDirection, 36.0f * VariantDistanceScale, 0.16f);
		RequestHitStop(HitStopSecondsByTier[2]);
		break;
	default:
		AddCameraTrauma(MaxCameraTrauma * VariantTraumaScale);
		ApplyHitFlash(TargetUnit, 0.14f);
		ApplyKnockback(TargetUnit, KnockbackDirection, 48.0f * VariantDistanceScale, 0.20f);
		RequestHitStop(HitStopSecondsByTier[3]);
		break;
	}

	//伤害数字：在受击者头顶弹出并上浮
	if (DamageAmount > 0.0)
	{
		SpawnFloatingDamageText(TargetUnit->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f),
			DamageAmount, Tier >= 2);
	}
}

//在世界位置生成一个上浮后自动销毁的伤害数字
void UCleanSoftTissueBattleFlowComponent::SpawnFloatingDamageText(const FVector& WorldLocation,
	double DamageAmount, bool bCrit)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* TextActor = World->SpawnActor<AActor>(AActor::StaticClass(), WorldLocation,
		FRotator(0.0f, 90.0f, 0.0f), SpawnParameters);
	if (!TextActor)
	{
		return;
	}

	UTextRenderComponent* TextComponent = NewObject<UTextRenderComponent>(TextActor, TEXT("FloatingDamageText"));
	if (!TextComponent)
	{
		TextActor->Destroy();
		return;
	}
	TextComponent->RegisterComponent();
	TextActor->SetRootComponent(TextComponent);
	TextComponent->SetHorizontalAlignment(EHTA_Center);
	TextComponent->SetVerticalAlignment(EVRTA_TextCenter);
	TextComponent->SetWorldSize(bCrit ? 46.0f : 34.0f);
	TextComponent->SetTextRenderColor(bCrit ? FColor(0xF2, 0xC0, 0x4A) : FColor(0xFF, 0xFF, 0xFF));
	TextComponent->SetText(FText::FromString(FString::Printf(TEXT("%d"), FMath::RoundToInt(DamageAmount))));
	TextComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	FloatingTextActors.Add(TextActor);
	TextActor->SetLifeSpan(0.75f);
}
//*******************************************************************技能表现*******************************************************************//


void UCleanSoftTissueBattleFlowComponent::NotifyBattleUnitDied(ACleanSoftTissueUnit* DeadUnit)
{
	if (!bBattleStart || !IsValid(DeadUnit))
	{
		return;
	}

	CurrentActiveActionTag = FGameplayTag();
	CurrentActiveUnit = nullptr;
	CurrentActiveBattleTeam = EBattleTeam::Invalid;

	PruneDeadSlots();

	//斩首制：任一方主角阵亡即刻终局，胜方为死者的对侧
	if (IsHeroUnit(DeadUnit))
	{
		const UCleanSoftTissueBattleComponent* DeadComponent = UCleanSoftTissueBattleComponent::FindBattleComponent(DeadUnit);
		const EBattleTeam DeadTeam = DeadComponent ? DeadComponent->GetBattleTeam() : EBattleTeam::Invalid;
		if (DeadTeam == EBattleTeam::Myself)
		{
			print(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::NotifyBattleUnitDied ally hero died, battle lost"));
			ReturnBattleResult(EBattleEndReason::Fail, EBattleTeam::Enemy);
			return;
		}
		if (DeadTeam == EBattleTeam::Enemy)
		{
			print(Battle, Display, TEXT("UCleanSoftTissueBattleFlowComponent::NotifyBattleUnitDied enemy hero died, battle won"));
			ReturnBattleResult(EBattleEndReason::Success, EBattleTeam::Myself);
			return;
		}
	}
	if (GetAliveUnitCount(EBattleTeam::Enemy) == 0)
	{
		ReturnBattleResult(EBattleEndReason::Success, EBattleTeam::Myself);
		return;
	}
	if (GetAliveUnitCount(EBattleTeam::Myself) == 0)
	{
		ReturnBattleResult(EBattleEndReason::Fail, EBattleTeam::Enemy);
		return;
	}

	ExecuteNextActionQueue();
}

//累计伤害与主角承伤，供失败战报使用
void UCleanSoftTissueBattleFlowComponent::RecordDamage(ACleanSoftTissueUnit* SourceUnit, ACleanSoftTissueUnit* TargetUnit, double Damage)
{
	if (Damage <= 0.0 || !IsValid(SourceUnit) || !IsValid(TargetUnit))
	{
		return;
	}

	if (UCleanSoftTissueBattleComponent* SourceComponent = SourceUnit->FindComponentByClass<UCleanSoftTissueBattleComponent>())
	{
		if (SourceComponent->GetBattleTeam() == EBattleTeam::Myself)
		{
			const FName SourceName = SourceUnit->GetFName();
			double& Accumulated = AllyDamageByName.FindOrAdd(SourceName);
			Accumulated += Damage;
		}
	}

	if (IsHeroUnit(TargetUnit))
	{
		HeroDamageTaken += Damage;
	}
}

//记录致命一击来源
void UCleanSoftTissueBattleFlowComponent::RecordLethalBlow(ACleanSoftTissueUnit* KillerUnit, ACleanSoftTissueUnit* VictimUnit,
	const FString& SkillName)
{
	if (!IsValid(KillerUnit) || !IsHeroUnit(VictimUnit))
	{
		return;
	}
	RecordedKillerName = KillerUnit->GetUnitDisplayName();
	RecordedLethalSkillName = SkillName;
}

//结算失败战报，只返回客观数据
FXunDaoBattleReport UCleanSoftTissueBattleFlowComponent::BuildBattleReport(int32 Floor) const
{
	FXunDaoBattleReport Report;
	Report.Floor = Floor;
	Report.EndRound = CurrentRound;
	Report.HeroDamageTaken = HeroDamageTaken;
	Report.KillerUnitName = RecordedKillerName;
	Report.LethalSkillName = RecordedLethalSkillName;

	double TotalDamage = 0.0;
	for (const TPair<FName, double>& DamageEntry : AllyDamageByName)
	{
		TotalDamage += DamageEntry.Value;
	}

	for (const TObjectPtr<ACleanSoftTissueUnit>& SlotUnit : AllySlots)
	{
		if (!IsValid(SlotUnit))
		{
			continue;
		}
		FXunDaoDamageShare Share;
		Share.UnitName = SlotUnit->GetUnitDisplayName();
		const double* FoundDamage = AllyDamageByName.Find(SlotUnit->GetFName());
		Share.Damage = FoundDamage ? *FoundDamage : 0.0;
		Share.Percent = TotalDamage > 0.0 ? Share.Damage / TotalDamage : 0.0;
		Report.DamageShares.Add(Share);
	}
	return Report;
}

//判断单位是否主角
bool UCleanSoftTissueBattleFlowComponent::IsHeroUnit(const ACleanSoftTissueUnit* BattleUnit) const
{
	if (!IsValid(BattleUnit))
	{
		return false;
	}
	const UCleanSoftTissueBattleComponent* UnitBattleComponent =
		BattleUnit->FindComponentByClass<UCleanSoftTissueBattleComponent>();
	return UnitBattleComponent ? UnitBattleComponent->IsHeroUnit() : false;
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
			//回合开始的回血属性按最大生命万分比结算
			const double HpRegen = CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(
				Unit, UCleanSoftTissueUnitAttributeSet::GetHPRegenAttribute());
			if (HpRegen > 0.0)
			{
				const double MaxHp = CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(
					Unit, UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute());
				CleanSoftTissueBattleHelper::ApplyResourceChange(Unit, MaxHp * HpRegen / CleanSoftTissueBattleRule::BasisPointScale,
					0.0, 0.0, 0.0);
			}
			BattleComponent->AdvanceTurnEffects(CleanSoftTissueBattleGameplayTags::BattleTickRoundStart);
		}
	}
}
//*******************************************************************流程推进*******************************************************************//
