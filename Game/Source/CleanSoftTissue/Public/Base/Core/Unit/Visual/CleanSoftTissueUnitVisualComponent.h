#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameplayTagContainer.h"
#include "Templates/PimplPtr.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "CleanSoftTissueUnitVisualComponent.generated.h"

class UCleanSoftTissueSpineRegistryAsset;
class FCleanSoftTissueSpineVisualDriver; //私有Spine驱动层前向声明, 完整定义仅存在于cpp

//2D单位视觉朝向
UENUM(BlueprintType)
enum class ECleanSoftTissueUnitFacing : uint8
{
	Left,
	Right
};

//非循环动画播完通知, 参数为播完的动画名
DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueUnitAnimationFinished, FName);

//Spine内嵌事件通知, 只透出事件名(如show), 上层无需认识任何Spine类型
DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueUnitAnimationEvent, FName);

//2D单位视觉表现组件: 工程内唯一与SpinePlugin交互的边界, 对外只暴露语义动画, 事件与朝向控制
//Spine实现全部收敛在Private cpp内的FCleanSoftTissueSpineVisualDriver(纯C++ PIMPL驱动器), 本头文件零Spine类型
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
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unit|Visual") TObjectPtr<UCleanSoftTissueSpineRegistryAsset> SpineRegistry = nullptr; //GameplayTag到Spine骨骼DA
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual") bool ApplySpineByTag(const FGameplayTag& InSpineTag); //按GameplayTag从DA找到一条骨骼并应用
	bool ApplySpineAsset(const FUnitSpineAssetEntry& SpineEntry); //应用一条Spine骨骼
	//骨骼加载

	//动画播放
	bool PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot Slot, bool bLoop); //播放语义动画
	bool PlayAnimationByName(FName AnimationName, bool bLoop); //按统一约定的动画名播放, 缺失动作时回退待机并保底通知完成
	//动画播放

	//朝向
	void SetFacing(ECleanSoftTissueUnitFacing InFacing); //切换2D朝向, 内部走Spine骨骼ScaleX翻转
	ECleanSoftTissueUnitFacing GetFacing() const; //查询当前2D朝向
	void SetDefaultFacing(ECleanSoftTissueUnitFacing InDefaultFacing); //设置默认2D朝向并立即同步当前朝向
	ECleanSoftTissueUnitFacing GetDefaultFacing() const; //查询默认2D朝向
	//朝向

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

	//清理
	void ResetVisual(); //清理当前挂接的Spine运行组件
	//清理

	//动画通知
	FCleanSoftTissueUnitAnimationFinished OnAnimationFinished; //非循环动画播完通知
	FCleanSoftTissueUnitAnimationEvent OnAnimationEvent; //Spine内嵌事件通知
	//动画通知

private:

	//私有Spine驱动器
	FCleanSoftTissueSpineVisualDriver& GetOrCreateSpineDriver(); //确保私有Spine驱动器已创建并绑定回调
	void SyncDriverTimeScale(); //把当前倍速与暂停状态同步到底层驱动器
	void PlayIdleFallbackIfAvailable(); //骨骼含idle时切回待机循环, 避免无idle的特效骨骼触发递归
	void HandleDriverTrackFinished(FName AnimationName, bool bInterrupted, bool bHoldEndFrame); //接收驱动器派发的单次非循环轨道结束通知
	void HandleDriverTrackEvent(FName EventName); //接收驱动器派发的Spine内嵌关键帧事件
	TPimplPtr<FCleanSoftTissueSpineVisualDriver> SpineDriver; //独占私有Spine驱动器, 删除器类型擦除, 头文件无需完整类型
	//私有Spine驱动器

	//播放状态
	float PlaybackRate = 1.0f; //当前播放速率
	bool bAnimationPaused = false; //是否处于暂停冻结状态
	//播放状态

	//朝向
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unit|Visual", meta = (AllowPrivateAccess = true)) ECleanSoftTissueUnitFacing DefaultFacing = ECleanSoftTissueUnitFacing::Right; //该单位类型的默认2D朝向, 蓝图按外观配置
	ECleanSoftTissueUnitFacing CurrentFacing = ECleanSoftTissueUnitFacing::Right; //当前2D朝向
	bool bHasExplicitFacing = false; //是否被外部显式设置过当前朝向
	//朝向
};
