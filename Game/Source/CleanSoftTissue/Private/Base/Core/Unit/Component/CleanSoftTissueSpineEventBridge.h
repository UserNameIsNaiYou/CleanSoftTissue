#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SpineSkeletonAnimationComponent.h"
#include "CleanSoftTissueSpineEventBridge.generated.h"

class UCleanSoftTissueUnitVisualComponent;

//Spine动态委托桥: 只被Private实现包含, 把Spine类型事件转换为纯语义通知
//这样Public/Base下所有头文件都不再依赖SpinePlugin, 同时保留动态委托必需的UFUNCTION身份
UCLASS()
class UCleanSoftTissueSpineEventBridge : public UObject
{
	GENERATED_BODY()

public:

	//绑定到指定Spine动画组件的三个动态委托
	void BindTo(UCleanSoftTissueUnitVisualComponent* InVisualComponent,
		USpineSkeletonAnimationComponent* AnimationComponent);

	//解绑并释放对动画组件的引用
	void UnbindFrom(USpineSkeletonAnimationComponent* AnimationComponent);

private:

	//动画正常播完
	UFUNCTION() void HandleAnimationComplete(UTrackEntry* TrackEntry);

	//动画被其他轨道顶掉
	UFUNCTION() void HandleAnimationInterrupt(UTrackEntry* TrackEntry);

	//Spine内嵌事件
	UFUNCTION() void HandleAnimationEvent(UTrackEntry* TrackEntry, FSpineEvent Event);

	//取轨道条目对应的动画名
	static FName ResolveTrackAnimationName(UTrackEntry* TrackEntry);

	UPROPERTY(Transient) TWeakObjectPtr<UCleanSoftTissueUnitVisualComponent> VisualComponent = nullptr; //目标视觉组件
	TWeakObjectPtr<USpineSkeletonAnimationComponent> BoundAnimationComponent = nullptr; //已绑定的Spine动画组件
};
