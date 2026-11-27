#include "Base/Core/Unit/Component/CleanSoftTissueUnitVisualComponent.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "GameFramework/Actor.h"
#include "SpineAtlasAsset.h"
#include "SpineSkeletonAnimationComponent.h"
#include "SpineSkeletonDataAsset.h"
#include "SpineSkeletonRendererComponent.h"

namespace
{
	const FName DefaultIdleAnimationName(TEXT("idle")); //全项目约定的默认待机动画名
	const FName FallbackStandAnimationName(TEXT("stand")); //部分灵宠骨骼使用的待机动画名兜底
	const FName DeathHoldAnimationName(TEXT("dead")); //死亡动画播完后定格末帧, 不自动切回待机
	constexpr int32 DefaultAnimationTrackIndex = 0; //默认主动画轨道下标
}

//构造无Tick的2D视觉封装组件
UCleanSoftTissueUnitVisualComponent::UCleanSoftTissueUnitVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

//组件入场时应用默认朝向, 保证骨骼加载前查询到的朝向也正确
void UCleanSoftTissueUnitVisualComponent::BeginPlay()
{
	Super::BeginPlay();
	SetFacing(DefaultFacing);
}

//组件销毁前释放内部Spine组件与回调绑定
void UCleanSoftTissueUnitVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ResetVisual();
	Super::EndPlay(EndPlayReason);
}

//确保宿主Actor上已创建并注册Spine动画与渲染组件
bool UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady missing owner actor"));
		return false;
	}

	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!AnimationComponent)
	{
		//USpineSkeletonRendererComponent::TickComponent通过GetOwner()->GetComponentByClass查找骨骼组件,
		//因此动画与渲染组件均必须挂在宿主Actor实例组件表上
		AnimationComponent = NewObject<USpineSkeletonAnimationComponent>(OwnerActor, TEXT("UnitSpineAnimationComponent"));
		if (!AnimationComponent)
		{
			print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady create animation component failed"));
			return false;
		}
		OwnerActor->AddInstanceComponent(AnimationComponent);
		AnimationComponent->RegisterComponent();
		//USpineSkeletonAnimationComponent::BeginPlay会清空trackEntries并抹空回调指针,
		//提前在轨道为空时完成一次BeginPlay, 防止后续宿主BeginPlay误清已播放动作的完成委托
		if (!AnimationComponent->HasBegunPlay())
		{
			AnimationComponent->BeginPlay();
		}
		SpineAnimationComponent = AnimationComponent;

		//动态多播委托只能绑定UObject上的UFUNCTION, 故直接绑到组件自身的私有处理器
		AnimationComponent->AnimationComplete.AddDynamic(this, &UCleanSoftTissueUnitVisualComponent::HandleSpineAnimationComplete);
		AnimationComponent->AnimationInterrupt.AddDynamic(this, &UCleanSoftTissueUnitVisualComponent::HandleSpineAnimationInterrupt);
	}

	USpineSkeletonRendererComponent* RendererComponent = Cast<USpineSkeletonRendererComponent>(SpineRendererComponent);
	if (!RendererComponent)
	{
		RendererComponent = NewObject<USpineSkeletonRendererComponent>(OwnerActor, TEXT("UnitSpineRendererComponent"));
		if (!RendererComponent)
		{
			print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady create renderer component failed"));
			return false;
		}
		RendererComponent->SetupAttachment(this);
		OwnerActor->AddInstanceComponent(RendererComponent);
		RendererComponent->RegisterComponent();
		SpineRendererComponent = RendererComponent;
	}

	return true;
}

//应用一条Spine骨骼与图集配对并自动进入待机动画
bool UCleanSoftTissueUnitVisualComponent::ApplySpineAsset(const FUnitSpineAssetEntry& SpineEntry)
{
	if (!SpineEntry.IsConfigured())
	{
		print_dev(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineAsset empty spine asset entry"));
		return false;
	}

	USpineSkeletonDataAsset* LoadedSkeletonData = Cast<USpineSkeletonDataAsset>(SpineEntry.SkeletonDataAsset.LoadSynchronous());
	USpineAtlasAsset* LoadedAtlasData = Cast<USpineAtlasAsset>(SpineEntry.AtlasDataAsset.LoadSynchronous());
	if (!LoadedSkeletonData || !LoadedAtlasData)
	{
		print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineAsset load skeleton or atlas failed"));
		return false;
	}

	if (!EnsureSpineComponentsReady())
	{
		return false;
	}

	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!AnimationComponent)
	{
		return false;
	}

	AnimationComponent->Atlas = LoadedAtlasData;
	AnimationComponent->SkeletonData = LoadedSkeletonData;
	const float ClampedScale = FMath::Max(0.01f, SpineEntry.VisualScale);
	SetRelativeScale3D(FVector(ClampedScale));
	bHasLoadedSpine = true;
	ActiveAnimationName = NAME_None;

	//应用新骨骼后回到该单位类型的默认朝向并进入默认待机循环
	SetFacing(DefaultFacing);
	PlayIdleAnimation();
	print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineAsset applied scale=%.2f"), ClampedScale);
	return true;
}

//按统一约定的动画名播放动作, 缺失动作时回退待机并保底通知完成
bool UCleanSoftTissueUnitVisualComponent::PlayAnimationByName(FName AnimationName, bool bLoop)
{
	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!bHasLoadedSpine || !AnimationComponent || AnimationName.IsNone())
	{
		if (!bLoop)
		{
			OnAnimationFinished.Broadcast(AnimationName);
		}
		return false;
	}

	const FString AnimationNameString = AnimationName.ToString();
	if (!AnimationComponent->HasAnimation(AnimationNameString))
	{
		print_dev(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::PlayAnimationByName missing animation=%s"), *AnimationNameString);
		PlayIdleAnimation();
		if (!bLoop)
		{
			OnAnimationFinished.Broadcast(AnimationName);
		}
		return false;
	}

	const FName InterruptedAnimationName = ActiveAnimationName;
	ActiveAnimationName = bLoop ? NAME_None : AnimationName;
	AnimationComponent->SetAnimation(DefaultAnimationTrackIndex, AnimationNameString, bLoop);
	//新动作顶掉尚未播完的旧非循环动作时立即通知旧动作结束, 避免等待方永久挂起
	if (!InterruptedAnimationName.IsNone())
	{
		OnAnimationFinished.Broadcast(InterruptedAnimationName);
	}
	return true;
}

//播放默认待机循环动画, 优先idle其次stand
void UCleanSoftTissueUnitVisualComponent::PlayIdleAnimation()
{
	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!bHasLoadedSpine || !AnimationComponent)
	{
		return;
	}

	const FString IdleNameString = DefaultIdleAnimationName.ToString();
	if (AnimationComponent->HasAnimation(IdleNameString))
	{
		ActiveAnimationName = NAME_None;
		AnimationComponent->SetAnimation(DefaultAnimationTrackIndex, IdleNameString, true);
		return;
	}

	const FString StandNameString = FallbackStandAnimationName.ToString();
	if (AnimationComponent->HasAnimation(StandNameString))
	{
		ActiveAnimationName = NAME_None;
		AnimationComponent->SetAnimation(DefaultAnimationTrackIndex, StandNameString, true);
	}
}

//切换2D朝向, 内部使用Spine骨骼ScaleX翻转
void UCleanSoftTissueUnitVisualComponent::SetFacing(ECleanSoftTissueUnitFacing InFacing)
{
	CurrentFacing = InFacing;
	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!bHasLoadedSpine || !AnimationComponent)
	{
		return;
	}

	AnimationComponent->SetScaleX(CurrentFacing == ECleanSoftTissueUnitFacing::Right ? 1.0f : -1.0f);
}

//查询当前2D朝向
ECleanSoftTissueUnitFacing UCleanSoftTissueUnitVisualComponent::GetFacing() const
{
	return CurrentFacing;
}

//设置默认2D朝向并立即同步当前朝向
void UCleanSoftTissueUnitVisualComponent::SetDefaultFacing(ECleanSoftTissueUnitFacing InDefaultFacing)
{
	DefaultFacing = InDefaultFacing;
	SetFacing(DefaultFacing);
}

//查询默认2D朝向
ECleanSoftTissueUnitFacing UCleanSoftTissueUnitVisualComponent::GetDefaultFacing() const
{
	return DefaultFacing;
}

//判断当前是否已成功加载可用Spine骨骼
bool UCleanSoftTissueUnitVisualComponent::HasLoadedSpineAsset() const
{
	return bHasLoadedSpine;
}

//查询当前已加载Spine骨骼内的全部动画名称
void UCleanSoftTissueUnitVisualComponent::GetAvailableAnimationNames(TArray<FName>& OutAnimationNames) const
{
	OutAnimationNames.Reset();
	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!bHasLoadedSpine || !AnimationComponent)
	{
		return;
	}

	TArray<FString> RawAnimations;
	AnimationComponent->GetAnimations(RawAnimations);
	OutAnimationNames.Reserve(RawAnimations.Num());
	for (const FString& RawAnimation : RawAnimations)
	{
		OutAnimationNames.Add(FName(*RawAnimation));
	}
}

//清理当前挂接的Spine运行组件
void UCleanSoftTissueUnitVisualComponent::ResetVisual()
{
	if (USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent))
	{
		AnimationComponent->AnimationComplete.RemoveDynamic(this, &UCleanSoftTissueUnitVisualComponent::HandleSpineAnimationComplete);
		AnimationComponent->AnimationInterrupt.RemoveDynamic(this, &UCleanSoftTissueUnitVisualComponent::HandleSpineAnimationInterrupt);
		AnimationComponent->DestroyComponent();
	}
	if (USceneComponent* RendererComponent = SpineRendererComponent)
	{
		RendererComponent->DestroyComponent();
	}

	SpineAnimationComponent = nullptr;
	SpineRendererComponent = nullptr;
	ActiveAnimationName = NAME_None;
	bHasLoadedSpine = false;
}

//直接承接Spine的AnimationComplete动态委托, 非死亡动作自动回待机后再广播
void UCleanSoftTissueUnitVisualComponent::HandleSpineAnimationComplete(UTrackEntry* TrackEntry)
{
	if (!TrackEntry || !TrackEntry->isValidAnimation())
	{
		return;
	}

	const FName CompletedAnimationName(*TrackEntry->getAnimationName());
	if (ActiveAnimationName.IsNone() || CompletedAnimationName != ActiveAnimationName)
	{
		return;
	}

	const FName FinishedAnimationName = ActiveAnimationName;
	ActiveAnimationName = NAME_None;
	//先切回待机再广播完成, 若上层监听者在回调中立刻连播下一个动作, 新动作不会被待机覆盖
	if (FinishedAnimationName != DeathHoldAnimationName)
	{
		PlayIdleAnimation();
	}
	OnAnimationFinished.Broadcast(FinishedAnimationName);
}

//直接承接Spine的AnimationInterrupt动态委托, 动画被顶掉时立即通知完成防止上层永久等待
void UCleanSoftTissueUnitVisualComponent::HandleSpineAnimationInterrupt(UTrackEntry* TrackEntry)
{
	if (!TrackEntry || !TrackEntry->isValidAnimation())
	{
		return;
	}

	const FName InterruptedAnimationName(*TrackEntry->getAnimationName());
	if (ActiveAnimationName.IsNone() || InterruptedAnimationName != ActiveAnimationName)
	{
		return;
	}

	const FName FinishedAnimationName = ActiveAnimationName;
	ActiveAnimationName = NAME_None;
	OnAnimationFinished.Broadcast(FinishedAnimationName);
}
