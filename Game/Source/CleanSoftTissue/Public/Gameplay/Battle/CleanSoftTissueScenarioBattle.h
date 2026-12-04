#pragma once

#include "CoreMinimal.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueScenarioBattle.generated.h"

//战斗玩法
UCLASS(Blueprintable)
class CLEANSOFTTISSUE_API ACleanSoftTissueScenarioBattle : public ACleanSoftTissueScenarioBase
{
	GENERATED_BODY()

public:

	//生命周期
	ACleanSoftTissueScenarioBattle(); //构造
	virtual void OnEnter() override; //进入战斗玩法
	virtual void OnTick(float DeltaSeconds) override; //推进战斗玩法
	virtual void OnExit(const FString& AbortedReason) override; //退出战斗玩法
	//生命周期

	//战斗流程
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void BeginBattle(); //开始战斗
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void FinishBattle(const FString& AbortedReason); //结束战斗
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Scenario") UCleanSoftTissueBattleFlowComponent* GetBattleFlowComponent() const; //获取战斗流程组件
	//战斗流程

	//数据传输
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void SetStartBattleData(const FStartBattleData& InStartBattleData); //设置待开战输入
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Scenario") const FStartBattleData& GetStartBattleData() const; //读取待开战输入
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void ClearPendingStartBattleData(int32 InRoundCap = 30); //清空待开战输入并设置回合上限（供Lua安全组装，规避FGameplayTag键TMap反射哈希限制）
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") bool SetPendingBattleUnit(EBattleTeam BattleTeam, FName UnitTagName, const FBattleUnitData& InUnitData); //向待开战输入写入单个单位配置
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Scenario") bool GetPendingBattleUnit(EBattleTeam BattleTeam, FName UnitTagName, FBattleUnitData& OutUnitData) const; //从待开战输入按单位标签读取配置
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void AcquireStartData(FStartBattleData& StartBattleData); //获取战斗输入
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void ReceiveBattleResult(const FBattleResult& InResult); //接收战斗结果
	//数据传输

private:

	//变量
	UPROPERTY(VisibleAnywhere, Category = "CleanSoftTissue|Battle") TObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent = nullptr; //战斗流程组件
	UPROPERTY() FStartBattleData PendingStartBattleData = FStartBattleData(); //外部写入的待开战输入
	//变量
};
