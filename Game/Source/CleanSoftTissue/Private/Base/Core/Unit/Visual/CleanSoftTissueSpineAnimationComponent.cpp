#include "Base/Core/Unit/Visual/CleanSoftTissueSpineAnimationComponent.h"

#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"

//绑定目标视觉组件并订阅自身三个动态委托
void UCleanSoftTissueSpineAnimationComponent::BindVisualOwner(UCleanSoftTissueUnitVisualComponent* InVisualComponent)
{
	UnbindVisualOwner();
	VisualComponent = InVisualComponent;
	if (!InVisualComponent)
	{
		return;
	}

	AnimationComplete.AddDynamic(this, &UCleanSoftTissueSpineAnimationComponent::HandleAnimationComplete);
	AnimationInterrupt.AddDynamic(this, &UCleanSoftTissueSpineAnimationComponent::HandleAnimationInterrupt);
	AnimationEvent.AddDynamic(this, &UCleanSoftTissueSpineAnimationComponent::HandleAnimationEvent);
}

//解绑自身动态委托并清空目标视觉组件引用
void UCleanSoftTissueSpineAnimationComponent::UnbindVisualOwner()
{
	AnimationComplete.RemoveDynamic(this, &UCleanSoftTissueSpineAnimationComponent::HandleAnimationComplete);
	AnimationInterrupt.RemoveDynamic(this, &UCleanSoftTissueSpineAnimationComponent::HandleAnimationInterrupt);
	AnimationEvent.RemoveDynamic(this, &UCleanSoftTissueSpineAnimationComponent::HandleAnimationEvent);
	VisualComponent = nullptr;
}

//组件结束时兜底解绑动态委托, 防止宿主直接销毁时残留绑定
void UCleanSoftTissueSpineAnimationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindVisualOwner();
	Super::EndPlay(EndPlayReason);
}

//动画正常播完
void UCleanSoftTissueSpineAnimationComponent::HandleAnimationComplete(UTrackEntry* TrackEntry)
{
	if (UCleanSoftTissueUnitVisualComponent* TargetComponent = VisualComponent.Get())
	{
		TargetComponent->NotifySpineAnimationFinished(ResolveTrackAnimationName(TrackEntry), false);
	}
}

//动画被其他轨道顶掉
void UCleanSoftTissueSpineAnimationComponent::HandleAnimationInterrupt(UTrackEntry* TrackEntry)
{
	if (UCleanSoftTissueUnitVisualComponent* TargetComponent = VisualComponent.Get())
	{
		TargetComponent->NotifySpineAnimationFinished(ResolveTrackAnimationName(TrackEntry), true);
	}
}

//Spine内嵌事件
void UCleanSoftTissueSpineAnimationComponent::HandleAnimationEvent(UTrackEntry* TrackEntry, FSpineEvent Event)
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
FName UCleanSoftTissueSpineAnimationComponent::ResolveTrackAnimationName(UTrackEntry* TrackEntry)
{
	if (!TrackEntry || !TrackEntry->isValidAnimation())
	{
		return NAME_None;
	}
	const FString AnimationName = TrackEntry->getAnimationName();
	return FName(*AnimationName);
}
