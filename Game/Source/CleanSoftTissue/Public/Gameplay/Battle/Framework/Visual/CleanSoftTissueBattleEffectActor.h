#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "CleanSoftTissueBattleEffectActor.generated.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueBattleStageComponent;
class UCleanSoftTissueUnitVisualComponent;

//轻量战斗特效承载Actor：按需查表生成Spine特效并监听舞台重置，完全解耦玩法与流程层
UCLASS()
class CLEANSOFTTISSUE_API ACleanSoftTissueBattleEffectActor : public AActor
{
	GENERATED_BODY()

public:

	//生命周期
	ACleanSoftTissueBattleEffectActor(); //构造
	virtual void Tick(float DeltaSeconds) override; //每帧推进弹道位移
	//生命周期

	//特效生成
	static ACleanSoftTissueBattleEffectActor* SpawnBattleEffectByTag(UObject* WorldContextObject,
		const FGameplayTag& EffectTag, ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit,
		UCleanSoftTissueBattleStageComponent* StageComponent = nullptr); //按特效Tag读取配置并生成舞台特效Actor
	static ACleanSoftTissueBattleEffectActor* SpawnBattleEffectById(UObject* WorldContextObject, int32 EffectId,
		ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit,
		UCleanSoftTissueBattleStageComponent* StageComponent = nullptr); //按特效ID读取配置并生成舞台特效Actor
	//特效生成

	//特效初始化
	void InitializeEffect(const FUnitSpineAssetEntry& SpineEntry, float InVisualScale, bool bLoop,
		float LifetimeSeconds, FName RequestedAnimationName = NAME_None); //按骨骼配对初始化特效
	void InitializeProjectile(const FUnitSpineAssetEntry& SpineEntry, const FVector& StartLocation,
		const FVector& EndLocation, float MoveSpeed, float InVisualScale,
		FName RequestedAnimationName = NAME_None); //按弹道方式初始化，从起点直线飞向终点
	//特效初始化

	//演出同步
	void SetEffectSpeedMultiplier(float InMultiplier); //统一倍速，作用于骨骼播放速率与弹道飞行速度
	void SetEffectPaused(bool bInPaused); //暂停或恢复特效表现
	//演出同步

	//舞台绑定
	void BindBattleLifecycle(UCleanSoftTissueBattleStageComponent* StageComponent); //绑定舞台组件以响应重开清理
	//舞台绑定

protected:

	//生命周期
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override; //销毁前解绑舞台委托与定时器
	//生命周期

private:

	//自毁与清理
	UFUNCTION() void HandleStageReset(); //响应舞台重置，清理特效
	void HandleEffectAnimationFinished(FName AnimationName); //特效播放完毕后自毁
	void HandleEffectLifetimeElapsed(); //寿命到期自毁
	//自毁与清理

	//运行时状态
	UPROPERTY(VisibleAnywhere, Category = "Battle|Effect") TObjectPtr<UCleanSoftTissueUnitVisualComponent> VisualComponent = nullptr; //复用单位视觉组件
	TWeakObjectPtr<UCleanSoftTissueBattleStageComponent> ObservedStageComponent = nullptr; //监听重开清理的舞台组件弱引用
	FTimerHandle LifetimeTimerHandle = FTimerHandle(); //寿命定时器
	FVector ProjectileTargetLocation = FVector::ZeroVector; //弹道终点
	float ProjectileMoveSpeed = 0.0f; //弹道飞行速度，单位cm每秒
	float SpeedMultiplier = 1.0f; //演出倍速
	bool bProjectileActive = false; //是否处于弹道飞行中
	bool bEffectPaused = false; //是否处于暂停状态
	//运行时状态
};
