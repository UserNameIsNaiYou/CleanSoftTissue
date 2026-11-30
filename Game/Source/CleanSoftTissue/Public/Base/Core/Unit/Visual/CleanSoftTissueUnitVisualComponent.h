#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "CleanSoftTissueUnitVisualComponent.generated.h"

class UCleanSoftTissueSpineRegistryAsset;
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

	//按语义槽位播放动画, 命中任一候选动画名即播; 全部缺失时保底广播完成并返回false
	bool PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot Slot, bool bLoop);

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

	//设置播放速率, 与战斗倍速同步
	void SetPlaybackRate(float InPlaybackRate);

	//查询当前播放速率
	float GetPlaybackRate() const;

	//暂停或恢复骨骼动画, 战斗暂停即冻结表现时间轴
	void SetAnimationPaused(bool bInPaused);

	//判断当前是否已成功加载可用Spine骨骼
	bool HasLoadedSpineAsset() const;

	//判断骨骼内是否存在指定动画
	bool HasAnimationName(FName AnimationName) const;

	//查询当前已加载Spine骨骼内的全部动画名称
	void GetAvailableAnimationNames(TArray<FName>& OutAnimationNames) const;

	//清理当前挂接的Spine运行组件
	void ResetVisual();

	FCleanSoftTissueUnitAnimationFinished OnAnimationFinished; //非循环动画播完通知
	FCleanSoftTissueUnitAnimationEvent OnAnimationEvent; //Spine内嵌事件通知

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unit|Visual") TObjectPtr<UCleanSoftTissueSpineRegistryAsset> SpineRegistry = nullptr; //GameplayTag到Spine骨骼DA
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual") bool ApplySpineByTag(const FGameplayTag& InSpineTag); //按GameplayTag找到并应用Spine骨骼

private:

	//确保宿主Actor上已创建并注册Spine动画与渲染组件
	bool EnsureSpineComponentsReady();

	//按候选动画名列表依次探测并播放, 返回是否真正开始播放骨骼动画
	bool PlayFirstAvailableAnimation(const TArray<FName>& CandidateNames, bool bLoop);

	//Spine事件桥转发入口: 动画播完或被顶掉
	void NotifySpineAnimationFinished(FName AnimationName, bool bInterrupted);

	//Spine事件桥转发入口: 内嵌事件名
	void NotifySpineAnimationEvent(FName EventName);

	//Spine事件桥需要调用上述入口, 但其类型不得出现在Public头文件里
	friend class UCleanSoftTissueSpineEventBridge;

	//按需创建并返回Spine事件桥实例(以UObject不透明返回)
	UObject* ResolveSpineEventBridge();

	UPROPERTY(Transient) TObjectPtr<UActorComponent> SpineAnimationComponent = nullptr; //不透明指针隔离Spine动画组件
	UPROPERTY(Transient) TObjectPtr<USceneComponent> SpineRendererComponent = nullptr; //不透明指针隔离Spine渲染组件
	UPROPERTY(Transient) TObjectPtr<UObject> SpineEventBridge = nullptr; //不透明指针隔离Spine动态委托桥
	FName ActiveAnimationName = NAME_None; //当前播放中的非循环动作名
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unit|Visual", meta = (AllowPrivateAccess = true)) ECleanSoftTissueUnitFacing DefaultFacing = ECleanSoftTissueUnitFacing::Right; //该单位类型的默认2D朝向, 蓝图按外观配置
	ECleanSoftTissueUnitFacing CurrentFacing = ECleanSoftTissueUnitFacing::Right; //当前2D朝向
	float PlaybackRate = 1.0f; //当前播放速率
	bool bHasLoadedSpine = false; //是否已成功加载骨骼
};
