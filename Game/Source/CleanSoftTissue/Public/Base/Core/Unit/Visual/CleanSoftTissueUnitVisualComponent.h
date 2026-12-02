#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameplayTagContainer.h"
#include "Templates/PimplPtr.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "CleanSoftTissueUnitVisualComponent.generated.h"

class UCleanSoftTissueSpineRegistryAsset;
class FCleanSoftTissueSpineVisualDriver;

//2D单位视觉朝向
UENUM(BlueprintType)
enum class ECleanSoftTissueUnitFacing : uint8
{
	Left,
	Right
};

DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueUnitAnimationFinished, FName); //非循环动画播完通知, 参数为播完的动画名
DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueUnitAnimationEvent, FName); //Spine内嵌事件通知, 只透出事件名(如show), 上层无需认识任何Spine类型

//2D单位视觉表现组件
UCLASS(ClassGroup = (Unit), meta = (BlueprintSpawnableComponent))
class CLEANSOFTTISSUE_API UCleanSoftTissueUnitVisualComponent : public USceneComponent
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueUnitVisualComponent(); //构造
	virtual void BeginPlay() override; //入场应用默认朝向
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override; //销毁前清理Spine组件与回调绑定
	//生命周期

	//骨骼加载
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual") bool FindOneSpineByTag(const FGameplayTag& InSpineTag); //按GameplayTag从DA找到一条骨骼并应用
	//骨骼加载

	//朝向
	void SetFacing(ECleanSoftTissueUnitFacing InFacing); //设置2D朝向
	ECleanSoftTissueUnitFacing GetDefaultFacing() const; //查询默认2D朝向
	ECleanSoftTissueUnitFacing GetCurrentFacing() const; //查询当前2D朝向
	//朝向

	//动画播放
	bool PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot Slot, bool bLoop); //播放语义动画
	//动画播放

	//播放速率与暂停
	void SetPlaybackRate(float InPlaybackRate); //设置播放速率, 与战斗倍速同步
	float GetPlaybackRate() const; //查询当前播放速率
	void SetAnimationPaused(bool bInPaused); //暂停或恢复骨骼动画, 战斗暂停即冻结表现时间轴
	//播放速率与暂停

	//状态查询
	bool HasLoadedSpineAsset() const; //判断当前是否已成功加载可用Spine骨骼
	bool HasAnimationName(FName AnimationName) const; //判断骨骼内是否存在指定动画
	void GetAvailableAnimationNames(TArray<FName>& OutAnimationNames) const; //查询当前已加载Spine骨骼内的全部动画名称
	//状态查询

	//动画通知
	FCleanSoftTissueUnitAnimationFinished OnAnimationFinished; //非循环动画播完通知
	FCleanSoftTissueUnitAnimationEvent OnAnimationEvent; //Spine内嵌事件通知
	//动画通知

	UPROPERTY(EditDefaultsOnly, Category = "Unit|Visual") TObjectPtr<UCleanSoftTissueSpineRegistryAsset> SpineRegistry = nullptr; //GameplayTag到Spine骨骼DA

private:

	bool ApplySpineAsset(const FUnitSpineAssetEntry& SpineEntry); //应用一条Spine骨骼
	bool PlayAnimationByName(FName AnimationName, bool bLoop); //按统一约定的动画名播放
	void SyncDriverTimeScale(); //将播放速度同步到底层驱动器
	void PlayIdleAnimationLoop(); //骨骼含idle时切回待机循环

	FCleanSoftTissueSpineVisualDriver& GetOrCreateSpineDriver(); //确保私有Spine驱动器已创建并绑定回调
	void HandleDriverTrackFinished(FName AnimationName, bool bInterrupted, bool bHoldEndFrame); //接收驱动器派发的单次非循环轨道结束通知
	void HandleDriverTrackEvent(FName EventName); //接收驱动器派发的Spine内嵌关键帧事件

	float PlaybackRate = 1.0f; //当前播放速率
	bool bAnimationPaused = false; //是否处于暂停冻结状态
	UPROPERTY(EditDefaultsOnly) ECleanSoftTissueUnitFacing DefaultFacing = ECleanSoftTissueUnitFacing::Right; //默认2D朝向
	ECleanSoftTissueUnitFacing CurrentFacing = ECleanSoftTissueUnitFacing::Right; //当前2D朝向
	TPimplPtr<FCleanSoftTissueSpineVisualDriver> SpineDriver; //Spine驱动器

};
