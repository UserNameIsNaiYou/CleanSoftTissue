#include "Gameplay/Default/CleanSoftTissueScenarioDefault.h"

#include "Base/Core/Unit/Character/CleanSoftTissueFriendlyCharacter.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Support/GM/CleanSoftTissueGMLibrary.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/UI/CleanSoftTissueUISubsystem.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "Base/Support/UI/CleanSoftTissueReturnLobbyOverlay.h"

namespace
{
	const TCHAR* DefaultShowcaseUnitBlueprintPath =
		TEXT("/Game/Blueprints/Unit/BP_CleanSoftTissueFriendlyCharacter.BP_CleanSoftTissueFriendlyCharacter_C"); //默认友方配置蓝图路径
	const FName DefaultShowcasePlayAnimName(TEXT("attack")); //GM未传动作名时的默认非循环测试动作，走导入管线洗出的标准名
	const FRotator StageCameraLookAtXZRotation(0.0f, -90.0f, 0.0f); //沿-Y方向正视Spine所在的XZ平面
	const FName MainShellUIKey(TEXT("MainShell")); //主壳界面在UIList中的主键
	const FName ReturnLobbyUIKey(TEXT("ReturnLobby")); //右上角返回大厅浮标主键
}

//*******************************************************************生命周期*******************************************************************//
//构造默认展示玩法并设置默认角色蓝图与Spine标签
ACleanSoftTissueScenarioDefault::ACleanSoftTissueScenarioDefault()
{
	ShowcaseUnitClass = TSoftClassPtr<ACleanSoftTissueUnit>(FSoftObjectPath(DefaultShowcaseUnitBlueprintPath));
	ShowcaseSpineTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Unit.Spine.Character.Friendly")), false);
}

//进入默认玩法：生成正交相机，生成展示角色并尝试绑定视角与GM命令
void ACleanSoftTissueScenarioDefault::OnEnter()
{
	Super::OnEnter();
	bCameraBound = false;
	bGMCommandsRegistered = false;

	SpawnStageCamera();
	SpawnShowcaseUnit();
	bCameraBound = TryBindStageCamera();

	if (UWorld* World = GetWorld(); World && World->GetGameInstance())
	{
		ShowUI(MainShellUIKey);
		if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
		{
			UISub->ShowNativeUI(ReturnLobbyUIKey, UCleanSoftTissueReturnLobbyOverlay::StaticClass(), 50);
		}
	}

#if WITH_EDITOR
	if (UCleanSoftTissueGMLibrary::GetGMCheatManager(this))
	{
		SetupGMCommands();
		bGMCommandsRegistered = true;
	}
#endif

	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioDefault::OnEnter ready cameraBound=%d gmReady=%d"),
		bCameraBound ? 1 : 0, bGMCommandsRegistered ? 1 : 0);
}

//在PlayerController完成BeginPlay与Possess后补齐相机锁定与GM注册
void ACleanSoftTissueScenarioDefault::OnTick(float DeltaSeconds)
{
	Super::OnTick(DeltaSeconds);

	if (!bCameraBound)
	{
		bCameraBound = TryBindStageCamera();
	}

#if WITH_EDITOR
	if (!bGMCommandsRegistered && UCleanSoftTissueGMLibrary::GetGMCheatManager(this))
	{
		SetupGMCommands();
		bGMCommandsRegistered = true;
	}
#endif
}

//退出默认玩法：注销GM命令，解绑动画通知并销毁临时角色与相机
void ACleanSoftTissueScenarioDefault::OnExit(const FString& Reason)
{
	HideUI(MainShellUIKey);
	if (UCleanSoftTissueUISubsystem* UISub = UCleanSoftTissueUISubsystem::Get(this))
	{
		UISub->HideUI(ReturnLobbyUIKey);
	}
#if WITH_EDITOR
	if (bGMCommandsRegistered)
	{
		UCleanSoftTissueGMLibrary::UnregisterAllGMCommands(this);
		bGMCommandsRegistered = false;
	}
#endif

	if (IsValid(ShowcaseUnit))
	{
		if (UCleanSoftTissueUnitVisualComponent* VisualComponent = ShowcaseUnit->GetVisualComponent())
		{
			VisualComponent->OnAnimationFinished.RemoveAll(this);
		}
		ShowcaseUnit->Destroy();
	}
	ShowcaseUnit = nullptr;

	RestoreStageCamera();

	if (IsValid(StageCamera))
	{
		StageCamera->Destroy();
	}
	StageCamera = nullptr;
	bCameraBound = false;

	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioDefault::OnExit reason=%s"), *Reason);
	Super::OnExit(Reason);
}

//注册默认玩法的Spine动作测试GM命令
void ACleanSoftTissueScenarioDefault::SetupGMCommands()
{
#if WITH_EDITOR
	const FGameplayTag PlayAnimTag = FGameplayTag::RequestGameplayTag(FName(TEXT("GM.Default.PlayAnim")), false);
	if (PlayAnimTag.IsValid())
	{
		FGMCommandDesc PlayAnimDesc;
		PlayAnimDesc.GMGamePlayTag = PlayAnimTag;
		PlayAnimDesc.DisplayName = FText::FromString(TEXT("Play Showcase Anim"));

		FGMParamDefinition AnimNameParam;
		AnimNameParam.Name = FName(TEXT("AnimName"));
		AnimNameParam.Type = EGMParamType::String;
		AnimNameParam.bRequired = false;
		AnimNameParam.DefaultValue = DefaultShowcasePlayAnimName.ToString();
		PlayAnimDesc.ParamDefinitionTArray.Add(AnimNameParam);

		FGMParamDefinition LoopParam;
		LoopParam.Name = FName(TEXT("Loop"));
		LoopParam.Type = EGMParamType::Bool;
		LoopParam.bRequired = false;
		LoopParam.DefaultValue = TEXT("false");
		PlayAnimDesc.ParamDefinitionTArray.Add(LoopParam);

		UCleanSoftTissueGMLibrary::RegisterGMCommand(this, PlayAnimDesc, this,
			GET_FUNCTION_NAME_CHECKED(ACleanSoftTissueScenarioDefault, HandleGMPlayAnimation));
	}

	const FGameplayTag FlipTag = FGameplayTag::RequestGameplayTag(FName(TEXT("GM.Default.FlipFacing")), false);
	if (FlipTag.IsValid())
	{
		FGMCommandDesc FlipDesc;
		FlipDesc.GMGamePlayTag = FlipTag;
		FlipDesc.DisplayName = FText::FromString(TEXT("Flip Showcase Facing"));
		UCleanSoftTissueGMLibrary::RegisterGMCommand(this, FlipDesc, this,
			GET_FUNCTION_NAME_CHECKED(ACleanSoftTissueScenarioDefault, HandleGMFlipFacing));
	}
#endif
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************展示操作*******************************************************************//
//在展示角色上按约定名称播放动作
bool ACleanSoftTissueScenarioDefault::PlayShowcaseAnimation(FName AnimationName, bool bLoop)
{
	UCleanSoftTissueUnitVisualComponent* VisualComponent = IsValid(ShowcaseUnit) ? ShowcaseUnit->GetVisualComponent() : nullptr;
	if (!VisualComponent)
	{
		print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioDefault::PlayShowcaseAnimation missing showcase visual component"));
		return false;
	}
	return VisualComponent->PlayAnimationByName(AnimationName, bLoop);
}

//翻转展示角色的2D朝向
void ACleanSoftTissueScenarioDefault::FlipShowcaseFacing()
{
	UCleanSoftTissueUnitVisualComponent* VisualComponent = IsValid(ShowcaseUnit) ? ShowcaseUnit->GetVisualComponent() : nullptr;
	if (!VisualComponent)
	{
		return;
	}
	const ECleanSoftTissueUnitFacing NewFacing =
		(VisualComponent->GetCurrentFacing() == ECleanSoftTissueUnitFacing::Right)
		? ECleanSoftTissueUnitFacing::Left
		: ECleanSoftTissueUnitFacing::Right;
	VisualComponent->SetFacing(NewFacing);
	print_dev(Scenario, Display, TEXT("ACleanSoftTissueScenarioDefault::FlipShowcaseFacing facingRight=%d"),
		NewFacing == ECleanSoftTissueUnitFacing::Right ? 1 : 0);
}

//返回当前展示角色实例
ACleanSoftTissueUnit* ACleanSoftTissueScenarioDefault::GetShowcaseUnit() const
{
	return ShowcaseUnit;
}
//*******************************************************************展示操作*******************************************************************//


//*******************************************************************舞台搭建*******************************************************************//
//生成用于2D展示的正交相机（避免空地图默认相机沿+X侧视看不到XZ平面的Spine网格）
void ACleanSoftTissueScenarioDefault::SpawnStageCamera()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParameters.ObjectFlags |= RF_Transient;
	StageCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(),
		StageCameraLocation, StageCameraLookAtXZRotation, SpawnParameters);
	if (!StageCamera)
	{
		print(Scenario, Error, TEXT("ACleanSoftTissueScenarioDefault::SpawnStageCamera spawn failed"));
		return;
	}

	if (UCameraComponent* CameraComponent = StageCamera->GetCameraComponent())
	{
		CameraComponent->SetProjectionMode(ECameraProjectionMode::Orthographic);
		CameraComponent->SetOrthoWidth(FMath::Max(100.0f, StageCameraOrthoWidth));
		CameraComponent->bConstrainAspectRatio = false;
	}
}

//锁定本地玩家视角到舞台相机，隐藏DefaultPawn并禁用自动切回Pawn以防Possess覆盖视角
bool ACleanSoftTissueScenarioDefault::TryBindStageCamera()
{
	UWorld* World = GetWorld();
	if (!World || !IsValid(StageCamera))
	{
		return false;
	}

	for (TActorIterator<ADefaultPawn> Iterator(World); Iterator; ++Iterator)
	{
		if (ADefaultPawn* DefaultPawn = *Iterator)
		{
			DefaultPawn->SetActorHiddenInGame(true);
			DefaultPawn->SetActorEnableCollision(false);
		}
	}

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

//退出默认玩法时归还原视角目标与自动相机开关
void ACleanSoftTissueScenarioDefault::RestoreStageCamera()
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

//生成展示角色，挂载Spine骨骼并订阅非循环动作播完通知
void ACleanSoftTissueScenarioDefault::SpawnShowcaseUnit()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		print(Scenario, Error, TEXT("ACleanSoftTissueScenarioDefault::SpawnShowcaseUnit invalid world"));
		return;
	}

	UClass* ResolvedUnitClass = ShowcaseUnitClass.LoadSynchronous();
	if (!ResolvedUnitClass || !ResolvedUnitClass->IsChildOf(ACleanSoftTissueUnit::StaticClass()))
	{
		ResolvedUnitClass = ACleanSoftTissueFriendlyCharacter::StaticClass();
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParameters.ObjectFlags |= RF_Transient;
	ShowcaseUnit = World->SpawnActor<ACleanSoftTissueUnit>(ResolvedUnitClass,
		StageUnitLocation, FRotator::ZeroRotator, SpawnParameters);
	if (!IsValid(ShowcaseUnit))
	{
		print(Scenario, Error, TEXT("ACleanSoftTissueScenarioDefault::SpawnShowcaseUnit spawn unit failed"));
		return;
	}

	ShowcaseUnit->SetUnitDisplayName(TEXT("ShowcaseHero"));
	UCleanSoftTissueUnitVisualComponent* VisualComponent = ShowcaseUnit->GetVisualComponent();
	if (VisualComponent)
	{
		VisualComponent->OnAnimationFinished.RemoveAll(this);
		VisualComponent->OnAnimationFinished.AddUObject(this, &ACleanSoftTissueScenarioDefault::HandleShowcaseAnimationFinished);
	}

	const FGameplayTag ResolvedSpineTag = ShowcaseSpineTag.IsValid()
		? ShowcaseSpineTag
		: FGameplayTag::RequestGameplayTag(FName(TEXT("Unit.Spine.Character.Friendly")), false);
	const bool bApplied = VisualComponent ? VisualComponent->FindOneSpineByTag(ResolvedSpineTag) : false;
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioDefault::SpawnShowcaseUnit applied=%d tag=%s"),
		bApplied ? 1 : 0, *ResolvedSpineTag.ToString());
}
//*******************************************************************舞台搭建*******************************************************************//


//*******************************************************************表现层回调*******************************************************************//
//记录展示角色非循环动作播完回调
void ACleanSoftTissueScenarioDefault::HandleShowcaseAnimationFinished(FName FinishedAnimationName)
{
	print_dev(Scenario, Display, TEXT("ACleanSoftTissueScenarioDefault::HandleShowcaseAnimationFinished anim=%s"),
		*FinishedAnimationName.ToString());
}
//*******************************************************************表现层回调*******************************************************************//


//*******************************************************************GM命令回调*******************************************************************//
//响应GM命令播放指定动作
void ACleanSoftTissueScenarioDefault::HandleGMPlayAnimation(const TArray<FString>& Args)
{
	const FName AnimationName = (Args.Num() >= 1 && !Args[0].IsEmpty())
		? FName(*Args[0])
		: DefaultShowcasePlayAnimName;
	const bool bLoop = (Args.Num() >= 2) && (Args[1].Equals(TEXT("true"), ESearchCase::IgnoreCase) || Args[1] == TEXT("1"));
	const bool bPlayed = PlayShowcaseAnimation(AnimationName, bLoop);
	print(GM, Display, TEXT("ACleanSoftTissueScenarioDefault::HandleGMPlayAnimation anim=%s loop=%d ok=%d"),
		*AnimationName.ToString(), bLoop ? 1 : 0, bPlayed ? 1 : 0);
}

//响应GM命令翻转角色朝向
void ACleanSoftTissueScenarioDefault::HandleGMFlipFacing(const TArray<FString>& Args)
{
	FlipShowcaseFacing();
}
//*******************************************************************GM命令回调*******************************************************************//
