#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "SpineAtlasAsset.h"
#include "SpineSkeletonAnimationComponent.h"
#include "SpineSkeletonRendererComponent.h"

namespace
{
	constexpr int32 DefaultAnimationTrackIndex = 0; //默认主动画轨道下标
	constexpr float MinimumPlaybackRate = 0.01f; //播放速率下限，避免除零与倒放

	//标准动画名，导入管线会把各骨骼的原始动画名统一洗成这六个
	const FName IdleAnimationName(TEXT("idle"));
	const FName AttackAnimationName(TEXT("attack"));
	const FName SkillAnimationName(TEXT("skill"));
	const FName HitAnimationName(TEXT("hit"));
	const FName DeathAnimationName(TEXT("death"));
	const FName RunAnimationName(TEXT("run"));

	//槽位--->标准动画名
	FName GetStandardAnimationName(ECleanSoftTissueUnitAnimSlot Slot)
	{
		switch (Slot)
		{
		case ECleanSoftTissueUnitAnimSlot::Attack: return AttackAnimationName;
		case ECleanSoftTissueUnitAnimSlot::Skill:  return SkillAnimationName;
		case ECleanSoftTissueUnitAnimSlot::Hit:    return HitAnimationName;
		case ECleanSoftTissueUnitAnimSlot::Death:  return DeathAnimationName;
		case ECleanSoftTissueUnitAnimSlot::Run:    return RunAnimationName;
		case ECleanSoftTissueUnitAnimSlot::Idle:   return IdleAnimationName;
		default: return IdleAnimationName;
		}
	}
}

//*******************************************************************生命周期*******************************************************************//
UCleanSoftTissueUnitVisualComponent::UCleanSoftTissueUnitVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCleanSoftTissueUnitVisualComponent::BeginPlay()
{
	Super::BeginPlay();
	SetFacing(DefaultFacing);
}

void UCleanSoftTissueUnitVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USpineSkeletonAnimationComponent* AnimComp = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent))
	{
		AnimComp->OnNativeAnimationFinished.RemoveAll(this);
		AnimComp->OnNativeAnimationEvent.RemoveAll(this);
		AnimComp->DestroyComponent();
	}
	if (SpineRendererComponent)
	{
		SpineRendererComponent->DestroyComponent();
	}
	SpineAnimationComponent = nullptr;
	SpineRendererComponent = nullptr;
	bHasLoadedSpine = false;
	bHoldActiveAnimationEndFrame = false;
	Super::EndPlay(EndPlayReason);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************骨骼加载*******************************************************************//
bool UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady missing owner actor"));
		return false;
	}

	USpineSkeletonAnimationComponent* AnimComp = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!AnimComp)
	{
		//用MakeUniqueObjectName避免ResetVisual销毁后同帧重建时固定名与pending kill对象重名冲突
		AnimComp = NewObject<USpineSkeletonAnimationComponent>(
			OwnerActor,
			MakeUniqueObjectName(OwnerActor, USpineSkeletonAnimationComponent::StaticClass(), TEXT("UnitSpineAnimationComponent")));
		if (!AnimComp)
		{
			print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady create animation component failed"));
			return false;
		}
		AnimComp->OnNativeAnimationFinished.AddUObject(this, &UCleanSoftTissueUnitVisualComponent::HandleNativeTrackFinished);
		AnimComp->OnNativeAnimationEvent.AddUObject(this, &UCleanSoftTissueUnitVisualComponent::HandleNativeTrackEvent);
		OwnerActor->AddInstanceComponent(AnimComp);
		AnimComp->RegisterComponent();
		if (!AnimComp->HasBegunPlay())
		{
			AnimComp->BeginPlay();
		}
		SpineAnimationComponent = AnimComp;
	}

	USpineSkeletonRendererComponent* RendererComp = Cast<USpineSkeletonRendererComponent>(SpineRendererComponent);
	if (!RendererComp)
	{
		RendererComp = NewObject<USpineSkeletonRendererComponent>(
			OwnerActor,
			MakeUniqueObjectName(OwnerActor, USpineSkeletonRendererComponent::StaticClass(), TEXT("UnitSpineRendererComponent")));
		if (!RendererComp)
		{
			print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady create renderer component failed"));
			return false;
		}
		RendererComp->SetupAttachment(this);
		OwnerActor->AddInstanceComponent(RendererComp);
		RendererComp->RegisterComponent();
		SpineRendererComponent = RendererComp;
	}

	return true;
}

bool UCleanSoftTissueUnitVisualComponent::FindOneSpineByTag(const FGameplayTag& InSpineTag)
{
	const FString OwnerName = GetOwner() ? GetOwner()->GetName() : GetName();
	if (!InSpineTag.IsValid())
	{
		print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::FindOneSpineByTag empty spine tag skipped owner=%s"), *OwnerName);
		return false;
	}

	if (!SpineRegistry)
	{
		print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::FindOneSpineByTag registry not configured tag=%s"), *InSpineTag.ToString());
		return false;
	}

	FUnitSpineAssetEntry ResolvedEntry;
	FGameplayTag MatchedTag;
	if (!SpineRegistry->ResolveSpineAssetByTag(InSpineTag, ResolvedEntry, MatchedTag)) //用GameplayTag向上查找一条可用Spine骨骼
	{
		print(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::FindOneSpineByTag no spine asset matched tag=%s"), *InSpineTag.ToString());
		return false;
	}

	print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::FindOneSpineByTag resolved requestTag=%s matchedTag=%s"), *InSpineTag.ToString(), *MatchedTag.ToString());
	return ApplySpineAsset(ResolvedEntry);
}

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

	USpineSkeletonAnimationComponent* AnimComp = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!AnimComp)
	{
		return false;
	}

	AnimComp->Atlas = LoadedAtlasData;
	AnimComp->SkeletonData = LoadedSkeletonData;

	//GetSkeleton与GetAnimationState内部CheckState会立即重建spine::Skeleton与spine::AnimationState，用以校验资产可用
	if (!AnimComp->GetSkeleton() || !AnimComp->GetAnimationState())
	{
		bHasLoadedSpine = false;
		bHoldActiveAnimationEndFrame = false;
		print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineAsset spine runtime state rebuild failed"));
		return false;
	}

	bHasLoadedSpine = true;
	bHoldActiveAnimationEndFrame = false;

	const float ClampedScale = FMath::Max(0.01f, SpineEntry.VisualScale);
	SetRelativeScale3D(FVector(ClampedScale)); //大小
	SyncSpineTimeScale(); //速度
	SetFacing(CurrentFacing); //朝向
	PlayIdleAnimationLoop(); //动画
	print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineAsset applied scale=%.2f"), ClampedScale);
	return true;
}
//*******************************************************************骨骼加载*******************************************************************//


//*******************************************************************朝向*******************************************************************//
void UCleanSoftTissueUnitVisualComponent::SetFacing(ECleanSoftTissueUnitFacing InFacing)
{
	CurrentFacing = InFacing;
	if (!HasLoadedSpineAsset())
	{
		return;
	}
	if (USpineSkeletonAnimationComponent* AnimComp = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent))
	{
		//Spine原生美术统一朝左（-X），朝右时取ScaleX=-1翻转
		AnimComp->SetScaleX(CurrentFacing == ECleanSoftTissueUnitFacing::Right ? -1.0f : 1.0f);
	}
}

void UCleanSoftTissueUnitVisualComponent::SetDefaultFacing(ECleanSoftTissueUnitFacing InDefaultFacing)
{
	DefaultFacing = InDefaultFacing;
	SetFacing(InDefaultFacing);
}

ECleanSoftTissueUnitFacing UCleanSoftTissueUnitVisualComponent::GetCurrentFacing() const
{
	return CurrentFacing;
}

ECleanSoftTissueUnitFacing UCleanSoftTissueUnitVisualComponent::GetDefaultFacing() const
{
	return DefaultFacing;
}
//*******************************************************************朝向*******************************************************************//


//*******************************************************************动画播放*******************************************************************//
bool UCleanSoftTissueUnitVisualComponent::PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot Slot, bool bLoop)
{
	const FName AnimationName = GetStandardAnimationName(Slot);
	if (HasLoadedSpineAsset() && !HasAnimationName(AnimationName))
	{
		const FString OwnerName = GetOwner() ? GetOwner()->GetName() : GetName();
		print_dev(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::PlaySemanticAnimation missing animation slot=%d animation=%s owner=%s"), static_cast<int32>(Slot), *AnimationName.ToString(), *OwnerName);
	}
	return PlayAnimationByName(AnimationName, bLoop);
}

bool UCleanSoftTissueUnitVisualComponent::PlayAnimationByName(FName AnimationName, bool bLoop)
{
	USpineSkeletonAnimationComponent* AnimComp = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!HasLoadedSpineAsset() || !AnimComp || AnimationName.IsNone())
	{
		if (!bLoop)
		{
			OnAnimationFinished.Broadcast(AnimationName);
		}
		return false;
	}

	if (!AnimComp->HasLoadedAnimation(AnimationName))
	{
		print_dev(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::PlayAnimationByName missing animation=%s"), *AnimationName.ToString());
		if (AnimationName != IdleAnimationName)
		{
			PlayIdleAnimationLoop();
		}
		if (!bLoop)
		{
			OnAnimationFinished.Broadcast(AnimationName);
		}
		return false;
	}

	//先清旧定格标记再换轨，防止同步打断回调把新动作标记清掉
	bHoldActiveAnimationEndFrame = false;
	if (!AnimComp->PlayNativeAnimation(DefaultAnimationTrackIndex, AnimationName, bLoop))
	{
		if (!bLoop)
		{
			OnAnimationFinished.Broadcast(AnimationName);
		}
		return false;
	}

	//非循环死亡动作播完后定格末帧，其余动作正常回退待机
	bHoldActiveAnimationEndFrame = !bLoop && AnimationName == DeathAnimationName;
	return true;
}
//*******************************************************************动画播放*******************************************************************//


//*******************************************************************播放速率与暂停*******************************************************************//
void UCleanSoftTissueUnitVisualComponent::SetPlaybackRate(float InPlaybackRate)
{
	PlaybackRate = FMath::Max(MinimumPlaybackRate, InPlaybackRate);
	SyncSpineTimeScale();
}

float UCleanSoftTissueUnitVisualComponent::GetPlaybackRate() const
{
	return PlaybackRate;
}

void UCleanSoftTissueUnitVisualComponent::SetAnimationPaused(bool bInPaused)
{
	bAnimationPaused = bInPaused;
	SyncSpineTimeScale();
}

void UCleanSoftTissueUnitVisualComponent::SetUnitTint(const FLinearColor& InTint)
{
	CurrentTint = InTint;
	if (USpineSkeletonRendererComponent* RendererComp = Cast<USpineSkeletonRendererComponent>(SpineRendererComponent))
	{
		RendererComp->Color = InTint;
	}
}

void UCleanSoftTissueUnitVisualComponent::SyncSpineTimeScale()
{
	if (USpineSkeletonAnimationComponent* AnimComp = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent))
	{
		AnimComp->SetTimeScale(bAnimationPaused ? 0.0f : PlaybackRate);
	}
}

void UCleanSoftTissueUnitVisualComponent::PlayIdleAnimationLoop()
{
	if (HasLoadedSpineAsset() && HasAnimationName(IdleAnimationName))
	{
		PlayAnimationByName(IdleAnimationName, true);
	}
}

void UCleanSoftTissueUnitVisualComponent::HandleNativeTrackFinished(FName AnimationName, bool bInterrupted)
{
	const bool bHoldEndFrame = bHoldActiveAnimationEndFrame;
	bHoldActiveAnimationEndFrame = false;
	if (!bInterrupted && !bHoldEndFrame)
	{
		PlayIdleAnimationLoop();
	}
	OnAnimationFinished.Broadcast(AnimationName);
}

void UCleanSoftTissueUnitVisualComponent::HandleNativeTrackEvent(FName EventName)
{
	if (EventName.IsNone())
	{
		return;
	}
	OnAnimationEvent.Broadcast(EventName);
}
//*******************************************************************播放速率与暂停*******************************************************************//


//*******************************************************************状态查询*******************************************************************//
bool UCleanSoftTissueUnitVisualComponent::HasLoadedSpineAsset() const
{
	return bHasLoadedSpine && SpineAnimationComponent != nullptr;
}

//判断骨骼内是否存在指定动画
bool UCleanSoftTissueUnitVisualComponent::HasAnimationName(FName AnimationName) const
{
	if (!HasLoadedSpineAsset() || AnimationName.IsNone())
	{
		return false;
	}
	USpineSkeletonAnimationComponent* AnimComp = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	return AnimComp && AnimComp->HasLoadedAnimation(AnimationName);
}

//查询当前已加载Spine骨骼内的全部动画名称
void UCleanSoftTissueUnitVisualComponent::GetAvailableAnimationNames(TArray<FName>& OutAnimationNames) const
{
	OutAnimationNames.Reset();
	if (!HasLoadedSpineAsset())
	{
		return;
	}
	USpineSkeletonAnimationComponent* AnimComp = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!AnimComp)
	{
		return;
	}
	TArray<FString> RawAnimations;
	AnimComp->GetAnimations(RawAnimations);
	OutAnimationNames.Reserve(RawAnimations.Num());
	for (const FString& RawAnimation : RawAnimations)
	{
		OutAnimationNames.Add(FName(*RawAnimation));
	}
}
//*******************************************************************状态查询*******************************************************************//
