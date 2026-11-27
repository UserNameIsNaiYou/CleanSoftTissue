#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "CleanSoftTissueUnitVisualComponent.generated.h"

class UTrackEntry; //Spine轨道条目, 仅前向声明, 避免把插件头扩散到公共层

//2D单位视觉朝向
UENUM(BlueprintType)
enum class ECleanSoftTissueUnitFacing : uint8
{
	Left,
	Right
};

//非循环动画播完通知, 参数为播完的动画名
DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueUnitAnimationFinished, FName);

//2D单位视觉表现组件: 工程内唯一与SpinePlugin交互的边界, 对外只暴露资产应用, 动画播放与朝向控制
UCLASS(ClassGroup = (Unit), meta = (BlueprintSpawnableComponent))
class CLEANSOFTTISSUE_API UCleanSoftTissueUnitVisualComponent : public USceneComponent
{
	GENERATED_BODY()

public:

	UCleanSoftTissueUnitVisualComponent();

	//组件入场时应用默认朝向, 保证骨骼加载前查询到的朝向也正确
	virtual void BeginPlay() override;

	//组件销毁前解绑Spine动态委托并清理动态创建的运行组件
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//应用一条Spine骨骼与图集配对并自动进入待机动画
	bool ApplySpineAsset(const FUnitSpineAssetEntry& SpineEntry);

	//按统一约定的动画名播放动作, 缺失动作时回退待机并保底通知完成以防上层流程卡死
	bool PlayAnimationByName(FName AnimationName, bool bLoop);

	//播放默认待机循环动画
	void PlayIdleAnimation();

	//切换2D朝向, 内部走Spine骨骼ScaleX翻转以避免负Actor缩放破坏渲染与碰撞
	void SetFacing(ECleanSoftTissueUnitFacing InFacing);

	//查询当前2D朝向
	ECleanSoftTissueUnitFacing GetFacing() const;

	//设置默认2D朝向并立即同步当前朝向
	void SetDefaultFacing(ECleanSoftTissueUnitFacing InDefaultFacing);

	//查询默认2D朝向
	ECleanSoftTissueUnitFacing GetDefaultFacing() const;

	//判断当前是否已成功加载可用Spine骨骼
	bool HasLoadedSpineAsset() const;

	//查询当前已加载Spine骨骼内的全部动画名称
	void GetAvailableAnimationNames(TArray<FName>& OutAnimationNames) const;

	//清理当前挂接的Spine运行组件
	void ResetVisual();

	FCleanSoftTissueUnitAnimationFinished OnAnimationFinished; //非循环动画播完通知

private:

	//确保宿主Actor上已创建并注册Spine动画与渲染组件
	bool EnsureSpineComponentsReady();

	//直接承接Spine的AnimationComplete动态委托, 参数为刚播完的轨道条目
	UFUNCTION() void HandleSpineAnimationComplete(UTrackEntry* TrackEntry);

	//直接承接Spine的AnimationInterrupt动态委托, 参数为被顶掉的轨道条目
	UFUNCTION() void HandleSpineAnimationInterrupt(UTrackEntry* TrackEntry);

	UPROPERTY(Transient) TObjectPtr<UActorComponent> SpineAnimationComponent = nullptr; //不透明指针隔离Spine动画组件
	UPROPERTY(Transient) TObjectPtr<USceneComponent> SpineRendererComponent = nullptr; //不透明指针隔离Spine渲染组件
	FName ActiveAnimationName = NAME_None; //当前播放中的非循环动作名
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unit|Visual", meta = (AllowPrivateAccess = true)) ECleanSoftTissueUnitFacing DefaultFacing = ECleanSoftTissueUnitFacing::Right; //该单位类型的默认2D朝向, 蓝图按外观配置
	ECleanSoftTissueUnitFacing CurrentFacing = ECleanSoftTissueUnitFacing::Right; //当前2D朝向
	bool bHasLoadedSpine = false; //是否已成功加载骨骼
};
