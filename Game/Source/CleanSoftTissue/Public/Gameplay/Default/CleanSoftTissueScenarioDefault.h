#pragma once

#include "CoreMinimal.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueScenarioDefault.generated.h"

class ACameraActor;
class ACleanSoftTissueUnit;

//默认展示玩法: 负责在主场景生成通用2D单位, 绑定正交展示相机并驱动Spine动作验证
UCLASS(Blueprintable, BlueprintType)
class CLEANSOFTTISSUE_API ACleanSoftTissueScenarioDefault : public ACleanSoftTissueScenarioBase
{
	GENERATED_BODY()

public:

	ACleanSoftTissueScenarioDefault();

	//进入默认玩法并生成展示相机与角色
	virtual void OnEnter() override;

	//首帧补齐相机视角与GM命令注册(避开GameMode与PlayerController的BeginPlay时序差)
	virtual void OnTick(float DeltaSeconds) override;

	//退出默认玩法并回收展示角色, 相机与GM命令
	virtual void OnExit(const FString& Reason) override;

	//注册默认玩法的Spine动画调试GM命令
	virtual void SetupGMCommands() override;

	//在展示角色上按统一名称播放2D动作
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Default")
	bool PlayShowcaseAnimation(FName AnimationName, bool bLoop);

	//翻转展示角色的2D左右朝向
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Default")
	void FlipShowcaseFacing();

	//获取当前展示角色实例
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Default")
	ACleanSoftTissueUnit* GetShowcaseUnit() const;

	//展示用角色蓝图壳(默认指向已配置DA_BattleSpineRegistry的BP_CleanSoftTissueFriendlyCharacter)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CleanSoftTissue|Default")
	TSoftClassPtr<ACleanSoftTissueUnit> ShowcaseUnitClass;

	//展示角色使用的Spine骨骼标签
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CleanSoftTissue|Default")
	FGameplayTag ShowcaseSpineTag;

	//展示角色在2D舞台上的生成坐标
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CleanSoftTissue|Default")
	FVector StageUnitLocation = FVector(0.0, 0.0, 0.0);

	//2D正交展示相机位置(位于+Y侧朝-Y观看XZ平面)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CleanSoftTissue|Default")
	FVector StageCameraLocation = FVector(0.0, 500.0, 110.0);

	//2D正交相机视口宽度(单位cm)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CleanSoftTissue|Default")
	float StageCameraOrthoWidth = 640.0f;

private:

	//生成2D正交舞台相机
	void SpawnStageCamera();

	//将本地PlayerController视角绑定到舞台相机
	bool TryBindStageCamera();

	//生成展示角色并按Spine标签应用骨骼与默认待机动画
	void SpawnShowcaseUnit();

	//接收展示角色非循环动画播完通知并输出日志
	void HandleShowcaseAnimationFinished(FName FinishedAnimationName);

	//GM命令回调: 播放指定名称的动作(参数: AnimName, bLoop)
	UFUNCTION()
	void HandleGMPlayAnimation(const TArray<FString>& Args);

	//GM命令回调: 翻转展示角色朝向
	UFUNCTION()
	void HandleGMFlipFacing(const TArray<FString>& Args);

	UPROPERTY(Transient) TObjectPtr<ACleanSoftTissueUnit> ShowcaseUnit = nullptr; //当前展示角色
	UPROPERTY(Transient) TObjectPtr<ACameraActor> StageCamera = nullptr; //当前舞台正交相机
	bool bCameraBound = false; //是否已把PlayerController视角锁定到舞台相机
	bool bGMCommandsRegistered = false; //是否已注册本玩法GM命令
};
