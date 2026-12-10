#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "CleanSoftTissueUnitVisualComponent.generated.h"

class UActorComponent;
class UCleanSoftTissueSpineRegistryAsset;

//2D单位视觉朝向
UENUM(BlueprintType)
enum class ECleanSoftTissueUnitFacing : uint8
{
	Left,
	Right
};

DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueUnitAnimationFinished, FName); //非循环动画播完通知，参数为播完的动画名
DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueUnitAnimationEvent, FName); //Spine内嵌事件通知，只透出事件名（如show），上层无需认识任何Spine类型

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
	bool ApplySpineAsset(const FUnitSpineAssetEntry& SpineEntry); //应用一条Spine骨骼
	//骨骼加载

	//朝向
	void SetFacing(ECleanSoftTissueUnitFacing InFacing); //设置2D朝向
	void SetDefaultFacing(ECleanSoftTissueUnitFacing InDefaultFacing); //设置默认2D朝向并立即同步当前朝向
	ECleanSoftTissueUnitFacing GetDefaultFacing() const; //查询默认2D朝向
	ECleanSoftTissueUnitFacing GetCurrentFacing() const; //查询当前2D朝向
	//朝向

	//动画播放
	bool PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot Slot, bool bLoop); //播放语义动画
	bool PlayAnimationByName(FName AnimationName, bool bLoop); //按统一约定的动画名播放
	//动画播放

	//播放速率与暂停
	void SetPlaybackRate(float InPlaybackRate); //设置播放速率，与战斗倍速同步
	float GetPlaybackRate() const; //查询当前播放速率
	void SetAnimationPaused(bool bInPaused); //暂停或恢复骨骼动画，战斗暂停即冻结表现时间轴
	//播放速率与暂停

	//顶点色
	void SetUnitTint(const FLinearColor& InTint); //设置骨骼顶点色，用于受击闪白与死亡褪色
	FLinearColor GetUnitTint() const { return CurrentTint; } //取当前顶点色
	//顶点色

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

	bool EnsureSpineComponentsReady(); //懒创建并注册Spine动画与渲染组件
	void SyncSpineTimeScale(); //将播放速度同步到Spine动画组件
	void PlayIdleAnimationLoop(); //骨骼含idle时切回待机循环
	void HandleNativeTrackFinished(FName AnimationName, bool bInterrupted); //接收插件原生完成回调
	void HandleNativeTrackEvent(FName EventName); //接收插件原生关键帧事件

	UPROPERTY(Transient) TObjectPtr<UActorComponent> SpineAnimationComponent = nullptr; //不透明持有USpineSkeletonAnimationComponent
	UPROPERTY(Transient) TObjectPtr<USceneComponent> SpineRendererComponent = nullptr; //不透明持有USpineSkeletonRendererComponent
	bool bHasLoadedSpine = false; //是否已成功应用骨骼与图集
	bool bHoldActiveAnimationEndFrame = false; //当前动作播完后是否定格末帧（death）
	float PlaybackRate = 1.0f; //当前播放速率
	bool bAnimationPaused = false; //是否处于暂停冻结状态
	UPROPERTY(EditDefaultsOnly) ECleanSoftTissueUnitFacing DefaultFacing = ECleanSoftTissueUnitFacing::Right; //默认2D朝向
	FLinearColor CurrentTint = FLinearColor::White; //当前骨骼顶点色
	ECleanSoftTissueUnitFacing CurrentFacing = ECleanSoftTissueUnitFacing::Right; //当前2D朝向

};
