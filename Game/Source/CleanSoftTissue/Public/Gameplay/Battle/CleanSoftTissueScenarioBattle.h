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

	ACleanSoftTissueScenarioBattle();

	//重写
	virtual void OnEnter() override;
	virtual void OnTick(float DeltaSeconds) override;
	virtual void OnExit(const FString& AbortedReason) override;
	//重写

	//外部调用
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void BeginBattle(); //开始战斗
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void FinishBattle(const FString& AbortedReason); //结束战斗
	//战斗流程

	//数据传输
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void AcquireStartData(FStartBattleData& StartBattleData); //获取战斗输入
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void ReceiveBattleResult(const FBattleResult& InResult); //接收战斗结果
	//数据传输

private:

	//变量
	UPROPERTY(VisibleAnywhere, Category = "CleanSoftTissue|Battle") TObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent; //战斗流程组件
	//变量
};
