#include "Gameplay/Battle/CleanSoftTissueScenarioBattle.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"

//构造战斗玩法入口与无Tick流程组件
ACleanSoftTissueScenarioBattle::ACleanSoftTissueScenarioBattle()
{
	BattleFlowComponent = CreateDefaultSubobject<UCleanSoftTissueBattleFlowComponent>(TEXT("BattleFlowComponent"));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

//进入战斗玩法
void ACleanSoftTissueScenarioBattle::OnEnter()
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnEnter Begin"));
	Super::OnEnter();
	if (BattleFlowComponent)
	{
		//绑定战斗结果
		BattleFlowComponent->OnBattleResultReturned.RemoveAll(this);
		BattleFlowComponent->OnBattleResultReturned.AddDynamic(this, &ACleanSoftTissueScenarioBattle::ReceiveBattleResult);
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnEnter End"));
}

//Tick
void ACleanSoftTissueScenarioBattle::OnTick(float DeltaSeconds)
{
	Super::OnTick(DeltaSeconds);
}

//退出战斗玩法
void ACleanSoftTissueScenarioBattle::OnExit(const FString& AbortedReason)
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnExit Begin"));
	if (BattleFlowComponent)
	{
		//先停止战斗
		BattleFlowComponent->TryStopBattle(AbortedReason, EBattleEndReason::Aborted, EBattleTeam::Invalid);
		BattleFlowComponent->OnBattleResultReturned.RemoveAll(this);
		print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnExit Handle BattleFlowComponent"));
	}
	Super::OnExit(AbortedReason);
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnExit End"));
}

//开始战斗
void ACleanSoftTissueScenarioBattle::BeginBattle()
{
	FStartBattleData StartBattleData;
	AcquireStartData(StartBattleData);
	if (StartBattleData.RoundCap <= 0 or StartBattleData.RoundCap > CleanSoftTissueBattleRule::MaxRoundLimit)
	{
		print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::BeginBattle Round Error"));
	}
	if (!BattleFlowComponent)
	{
		print(Scenario, Error, TEXT("ACleanSoftTissueScenarioBattle::BeginBattle flow component missing"));
		return;
	}
	BattleFlowComponent->TryStartBattle(StartBattleData);
}

//中断战斗
void ACleanSoftTissueScenarioBattle::FinishBattle(const FString& AbortedReason)
{
	if (BattleFlowComponent)
	{
		BattleFlowComponent->TryStopBattle(AbortedReason, EBattleEndReason::Aborted, EBattleTeam::Invalid);
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::FinishBattle stopped"));
}

void ACleanSoftTissueScenarioBattle::AcquireStartData(FStartBattleData& StartBattleData)
{
	//todo
}


//接收流程组件唯一完成通知并缓存结果
void ACleanSoftTissueScenarioBattle::ReceiveBattleResult(const FBattleResult& InResult)
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::ReceiveBattleResult reason=%d winner=%d round=%d"), static_cast<int32>(InResult.Reason), static_cast<int32>(InResult.Winner), InResult.EndRound);
}
