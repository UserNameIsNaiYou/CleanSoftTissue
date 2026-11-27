#pragma once

#include "CoreMinimal.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueScenarioBattle.generated.h"

//战斗玩法
UCLASS(BlueprintType)
class CLEANSOFTTISSUE_API ACleanSoftTissueScenarioBattle : public ACleanSoftTissueScenarioBase
{
	GENERATED_BODY()

public:

	ACleanSoftTissueScenarioBattle();

	//重写
	virtual void OnEnter() override;
	virtual void OnExit(const FString& AbortedReason) override;
	//重写
	
	//战斗流程
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void BeginBattle(); //开始战斗
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void FinishBattle(const FString& AbortedReason); //结束战斗
	//战斗流程
	
	//读写与只读查询
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void SetStartBattleData(const FStartBattleData& InBattleInput); //写入完整战斗输入
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void SetupBattleTeams(FName MyselfName, FName MyselfCharacterTagName, FName MyselfPetTagName, double MyselfAttack, double MyselfDefense, double MyselfMaxHp, double MyselfSpeed, double MyselfFinalBonus, double MyselfFinalReduction, FName EnemyName, FName EnemyCharacterTagName, FName EnemyPetTagName, double EnemyAttack, double EnemyDefense, double EnemyMaxHp, double EnemySpeed, int32 RoundCap); //写入双方阵容配置
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") FStartBattleData GetStartBattleData() const; //获取当前战斗输入
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") FBattleResult GetLastBattleResult() const; //获取最近一次战斗结果
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void ReceiveBattleResult(const FBattleResult& InResult); //接收战斗结果
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") UCleanSoftTissueBattleFlowComponent* GetBattleFlowComponent() const; //获取战斗流程组件
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") bool IsBattleRunning() const; //查询战斗是否进行中
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") int32 GetCurrentRound() const; //查询当前回合
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") int32 GetMaxRound() const; //查询回合上限
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") TArray<FBattlePlaybackEvent> GetBattlePlaybackEvents() const; //获取真实战斗步进序列
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") TArray<FBattleActionQueueEntry> GetActionQueueSnapshot() const; //获取行动队列快照
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") bool GetTeamHealthSnapshot(EBattleTeam Team, double& OutCurrentHp, double& OutMaxHp) const; //查询阵营实时血量
	//读写与只读查询

private:

	//当外部尚未写入BattleInput时填入默认演示阵容
	void EnsureDefaultBattleInput();

	//变量
	UPROPERTY(VisibleAnywhere, Category = "CleanSoftTissue|Battle") TObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent; //战斗流程组件
	UPROPERTY() FStartBattleData BattleInput; //战斗输入
	UPROPERTY() FBattleResult LastBattleResult; //战斗结果
	//变量
};
