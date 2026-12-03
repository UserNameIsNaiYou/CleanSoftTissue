#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "CleanSoftTissueBattleEffectActor.generated.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueBattleFlowComponent;
class UCleanSoftTissueUnitVisualComponent;

//轻量战斗特效承载Actor: 按需查表生成Spine特效并监听开战清理, 完全解耦玩法与流程层
UCLASS()
class CLEANSOFTTISSUE_API ACleanSoftTissueBattleEffectActor : public AActor
{
	GENERATED_BODY()

public:

	ACleanSoftTissueBattleEffectActor();

	//按特效Tag按需读取DT_BattleEffect与DA_BattleSpineRegistry并生成舞台特效Actor
	static ACleanSoftTissueBattleEffectActor* SpawnBattleEffectByTag(UObject* WorldContextObject,
		const FGameplayTag& EffectTag, ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent = nullptr);

	//按特效ID按需读取DT_BattleEffect与DA_BattleSpineRegistry并生成舞台特效Actor
	static ACleanSoftTissueBattleEffectActor* SpawnBattleEffectById(UObject* WorldContextObject, int32 EffectId,
		ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent = nullptr);

	//绑定战斗流程以响应重开清理
	void BindBattleLifecycle(UCleanSoftTissueBattleFlowComponent* FlowComponent);

	//按骨骼配对初始化特效, bLoop为真表示常驻表现, LifetimeSeconds大于0时按寿命兜底销毁
	void InitializeEffect(const FUnitSpineAssetEntry& SpineEntry, float InVisualScale, bool bLoop,
		float LifetimeSeconds, FName RequestedAnimationName = NAME_None);

	//按弹道方式初始化: 从起点直线飞向终点, 到达即销毁
	void InitializeProjectile(const FUnitSpineAssetEntry& SpineEntry, const FVector& StartLocation,
		const FVector& EndLocation, float MoveSpeed, float InVisualScale,
		FName RequestedAnimationName = NAME_None);

	//每帧推进弹道位移
	virtual void Tick(float DeltaSeconds) override;

protected:

	//销毁前解绑流程委托与定时器
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	//响应战斗重开, 自动清理残留特效
	UFUNCTION() void HandleBattleStarted();

	//特效播放完毕后自毁
	void HandleEffectAnimationFinished(FName AnimationName);

	//寿命兜底自毁
	void HandleEffectLifetimeElapsed();

	UPROPERTY(VisibleAnywhere, Category = "Battle|Effect") TObjectPtr<UCleanSoftTissueUnitVisualComponent> VisualComponent = nullptr; //复用单位视觉组件
	TWeakObjectPtr<UCleanSoftTissueBattleFlowComponent> ObservedFlowComponent; //监听重开清理的流程组件弱引用
	FTimerHandle LifetimeTimerHandle; //寿命兜底定时器
	FVector ProjectileTargetLocation = FVector::ZeroVector; //弹道终点
	float ProjectileMoveSpeed = 0.0f; //弹道飞行速度, 单位cm每秒
	bool bProjectileActive = false; //是否处于弹道飞行中
};
