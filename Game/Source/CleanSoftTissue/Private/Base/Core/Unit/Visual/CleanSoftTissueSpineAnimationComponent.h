#pragma once

#include "CoreMinimal.h"
#include "SpineSkeletonAnimationComponent.h"
#include "CleanSoftTissueSpineAnimationComponent.generated.h"

class UCleanSoftTissueUnitVisualComponent;

//私有Spine动画组件子类: 仅被Private实现包含, 直接承接自身三个动态委托并转发为纯FName语义通知
//省去独立的事件桥UObject, 同时保持Public头文件零Spine反射类型
UCLASS()
class UCleanSoftTissueSpineAnimationComponent : public USpineSkeletonAnimationComponent
{
	GENERATED_BODY()

public:

	//绑定目标视觉组件并订阅自身三个动态委托
	void BindVisualOwner(UCleanSoftTissueUnitVisualComponent* InVisualComponent);

	//解绑自身动态委托并清空目标视觉组件引用
	void UnbindVisualOwner();

protected:

	//组件结束时兜底解绑动态委托, 防止宿主直接销毁时残留绑定
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	//动画正常播完
	UFUNCTION() void HandleAnimationComplete(UTrackEntry* TrackEntry);

	//动画被其他轨道顶掉
	UFUNCTION() void HandleAnimationInterrupt(UTrackEntry* TrackEntry);

	//Spine内嵌事件
	UFUNCTION() void HandleAnimationEvent(UTrackEntry* TrackEntry, FSpineEvent Event);

	//取轨道条目对应的动画名
	static FName ResolveTrackAnimationName(UTrackEntry* TrackEntry);

	TWeakObjectPtr<UCleanSoftTissueUnitVisualComponent> VisualComponent = nullptr; //目标视觉组件
};
