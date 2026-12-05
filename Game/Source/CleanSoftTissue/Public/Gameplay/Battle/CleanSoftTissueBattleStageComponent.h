#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Gameplay/Battle/CleanSoftTissueBattleReplayTypes.h"
#include "CleanSoftTissueBattleStageComponent.generated.h"

class ACameraActor;
class ACleanSoftTissueUnit;
class APlayerController;

//舞台重置通知
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCleanSoftTissueBattleStageReset);

//纯舞台组件：负责2D正交相机，水墨背景与双方单位生成，不含任何战斗规则
UCLASS(ClassGroup = (Battle), meta = (BlueprintSpawnableComponent))
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleStageComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueBattleStageComponent(); //构造
	virtual void BeginPlay() override; //进入场景时生成舞台相机并锁定视角
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override; //退出时清场并销毁舞台相机
	//生命周期

	//舞台控制
	UFUNCTION(BlueprintCallable, Category = "Battle|Stage") void InitializeStage(); //生成正交舞台相机，水墨背景并锁定视角
	UFUNCTION(BlueprintCallable, Category = "Battle|Stage") void ShutdownStage(); //销毁舞台相机与背景
	UFUNCTION(BlueprintCallable, Category = "Battle|Stage") void ClearStage(); //销毁场上单位并广播舞台重置
	UFUNCTION(BlueprintCallable, Category = "Battle|Stage") bool BuildStageFromPacket(const FBattleReplayPacket& Packet); //按战报开场快照生成双方单位
	//舞台控制

	//单位查询
	UFUNCTION(BlueprintPure, Category = "Battle|Stage") ACleanSoftTissueUnit* FindStageUnit(FName UnitTag) const; //按身份标签精确查找场上单位
	UFUNCTION(BlueprintPure, Category = "Battle|Stage") TArray<ACleanSoftTissueUnit*> GetStageUnits() const; //获取场上全部单位
	//单位查询

	//舞台事件
	UPROPERTY(BlueprintAssignable, Category = "Battle|Stage") FCleanSoftTissueBattleStageReset OnStageReset; //舞台重置广播
	//舞台事件

private:

	//舞台搭建
	void SpawnStageCamera(); //生成正视XZ平面的2D正交舞台相机
	void SpawnStageBackdrop(); //生成位于角色身后的2D水墨舞台背景板
	void UpdateStageBackdropScale(); //按当前视口宽高比等比铺满水墨背景板
	void HideDefaultStagePawns(); //隐藏GameMode默认生成的DefaultPawn球体
	bool TryBindStageCamera(); //锁定本地玩家视角到舞台相机
	void RestoreStageCamera(); //退出舞台时归还原视角目标与自动相机开关
	//舞台搭建

	//单位生成
	ACleanSoftTissueUnit* SpawnStageUnit(const FBattleReplayUnitSnapshot& Snapshot); //按快照生成单个单位并套用骨骼与朝向
	static FVector ResolveUnitStageLocation(EBattleTeam Team, bool bIsPet); //按阵营与身份解析2D舞台默认站位
	//单位生成

	//运行时状态
	UPROPERTY() TMap<FName, TObjectPtr<ACleanSoftTissueUnit>> StageUnits = {}; //场上单位表
	UPROPERTY(Transient) TObjectPtr<ACameraActor> StageCamera = nullptr; //当前相机
	UPROPERTY(Transient) TObjectPtr<AActor> StageBackdropActor = nullptr; //当前舞台水墨背景板
	FDelegateHandle ViewportResizedHandle = FDelegateHandle(); //视口尺寸变更委托句柄
	TWeakObjectPtr<APlayerController> BoundPlayerController = nullptr; //已接管视角的本地玩家控制器
	TWeakObjectPtr<AActor> PreviousViewTarget = nullptr; //接管前的原始视角目标
	bool bPreviousAutoManageCamera = true; //接管前的自动相机管理开关
	bool bSavedCameraState = false; //是否已保存原始相机状态
	//运行时状态
};
