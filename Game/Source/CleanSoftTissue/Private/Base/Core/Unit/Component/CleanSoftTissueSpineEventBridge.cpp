#include "Base/Core/Unit/Component/CleanSoftTissueSpineEventBridge.h"

#include "Base/Core/Unit/Component/CleanSoftTissueUnitVisualComponent.h"

//绑定到指定Spine动画组件的三个动态委托
void UCleanSoftTissueSpineEventBridge::BindTo(UCleanSoftTissueUnitVisualComponent* InVisualComponent,
	USpineSkeletonAnimationComponent* AnimationComponent)
{
	UnbindFrom(BoundAnimationComponent.Get());
	VisualComponent = InVisualComponent;
	BoundAnimationComponent = AnimationComponent;
	if (!AnimationComponent)
	{
		return;
	}

	AnimationComponent->AnimationComplete.AddDynamic(this, &UCleanSoftTissueSpineEventBridge::HandleAnimationComplete);
	AnimationComponent->AnimationInterrupt.AddDynamic(this, &UCleanSoftTissueSpineEventBridge::HandleAnimationInterrupt);
	AnimationComponent->AnimationEvent.AddDynamic(this, &UCleanSoftTissueSpineEventBridge::HandleAnimationEvent);
}

//解绑并释放对动画组件的引用
void UCleanSoftTissueSpineEventBridge::UnbindFrom(USpineSkeletonAnimationComponent* AnimationComponent)
{
	if (!AnimationComponent)
	{
		BoundAnimationComponent = nullptr;
		return;
	}

	AnimationComponent->AnimationComplete.RemoveDynamic(this, &UCleanSoftTissueSpineEventBridge::HandleAnimationComplete);
	AnimationComponent->AnimationInterrupt.RemoveDynamic(this, &UCleanSoftTissueSpineEventBridge::HandleAnimationInterrupt);
	AnimationComponent->AnimationEvent.RemoveDynamic(this, &UCleanSoftTissueSpineEventBridge::HandleAnimationEvent);
	if (BoundAnimationComponent.Get() == AnimationComponent)
	{
		BoundAnimationComponent = nullptr;
	}
}

//动画正常播完
void UCleanSoftTissueSpineEventBridge::HandleAnimationComplete(UTrackEntry* TrackEntry)
{
	if (UCleanSoftTissueUnitVisualComponent* TargetComponent = VisualComponent.Get())
	{
		TargetComponent->NotifySpineAnimationFinished(ResolveTrackAnimationName(TrackEntry), false);
	}
}

//动画被其他轨道顶掉
void UCleanSoftTissueSpineEventBridge::HandleAnimationInterrupt(UTrackEntry* TrackEntry)
{
	if (UCleanSoftTissueUnitVisualComponent* TargetComponent = VisualComponent.Get())
	{
		TargetComponent->NotifySpineAnimationFinished(ResolveTrackAnimationName(TrackEntry), true);
	}
}

//Spine内嵌事件
void UCleanSoftTissueSpineEventBridge::HandleAnimationEvent(UTrackEntry* TrackEntry, FSpineEvent Event)
{
	if (!TrackEntry || Event.Name.IsEmpty())
	{
		return;
	}
	if (UCleanSoftTissueUnitVisualComponent* TargetComponent = VisualComponent.Get())
	{
		TargetComponent->NotifySpineAnimationEvent(FName(*Event.Name));
	}
}

//取轨道条目对应的动画名
FName UCleanSoftTissueSpineEventBridge::ResolveTrackAnimationName(UTrackEntry* TrackEntry)
{
	if (!TrackEntry || !TrackEntry->isValidAnimation())
	{
		return NAME_None;
	}
	const FString AnimationName = TrackEntry->getAnimationName();
	return FName(*AnimationName);
}
