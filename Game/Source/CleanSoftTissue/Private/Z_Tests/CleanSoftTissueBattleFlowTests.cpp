#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Base/Core/Unit/Character/CleanSoftTissueCharacter.h"
#include "Base/Core/Unit/Pet/CleanSoftTissuePet.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"

namespace
{
	//创建集成测试所需的World和战斗流程组件
	UCleanSoftTissueBattleFlowComponent* CreateIntegrationBattleFlow(UWorld*& OutWorld, AActor*& OutFlowOwner)
	{
		OutWorld = UWorld::CreateWorld(EWorldType::Game, false);
		if (!OutWorld)
		{
			return nullptr;
		}

		OutFlowOwner = OutWorld->SpawnActor<AActor>();
		if (!OutFlowOwner)
		{
			OutWorld->DestroyWorld(false);
			OutWorld = nullptr;
			return nullptr;
		}

		UCleanSoftTissueBattleFlowComponent* FlowComponent =
			NewObject<UCleanSoftTissueBattleFlowComponent>(OutFlowOwner);
		OutFlowOwner->AddInstanceComponent(FlowComponent);
		FlowComponent->RegisterComponent();
		return FlowComponent;
	}

	//停止流程并销毁集成测试World
	void DestroyIntegrationBattleFlow(UCleanSoftTissueBattleFlowComponent* FlowComponent, UWorld* World)
	{
		if (FlowComponent)
		{
			FlowComponent->TryStopBattle(TEXT("AutomationTestFinished"));
		}
		if (World)
		{
			World->DestroyWorld(false);
		}
	}

	//构造具有明确速度与生命差异的双方输入, 不再传BattleUnitClass, 由阵营固定生成友方与敌方类
	FStartBattleData MakeIntegrationBattleInput(double MyselfAttack, double MyselfMaxHp, double MyselfSpeed,
		double EnemyAttack, double EnemyMaxHp, double EnemySpeed, int32 RoundCap)
	{
		FBattleTeamData MyselfSide;
		MyselfSide.UnitName = TEXT("AutomationMyself");
		MyselfSide.Attributes.Attack = MyselfAttack;
		MyselfSide.Attributes.Defense = 0.0;
		MyselfSide.Attributes.MaxHp = MyselfMaxHp;
		MyselfSide.Attributes.Speed = MyselfSpeed;

		FBattleTeamData EnemySide;
		EnemySide.UnitName = TEXT("AutomationEnemy");
		EnemySide.Attributes.Attack = EnemyAttack;
		EnemySide.Attributes.Defense = 0.0;
		EnemySide.Attributes.MaxHp = EnemyMaxHp;
		EnemySide.Attributes.Speed = EnemySpeed;

		FStartBattleData BattleInput;
		BattleInput.RoundCap = RoundCap;
		BattleInput.TeamDatas.Add(EBattleTeam::Myself, MyselfSide);
		BattleInput.TeamDatas.Add(EBattleTeam::Enemy, EnemySide);
		return BattleInput;
	}
}

//验证敌方被我方击杀时只回传一次胜利结果, 且主动中断不会覆盖已有结果
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleFlowMyselfWinTest,
	"CleanSoftTissue.Battle.Flow.MyselfWin",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleFlowMyselfWinTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	AActor* FlowOwner = nullptr;
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateIntegrationBattleFlow(World, FlowOwner);
	if (!TestNotNull("Battle flow component created", FlowComponent))
	{
		DestroyIntegrationBattleFlow(FlowComponent, World);
		return false;
	}

	int32 ResultCount = 0;
	FBattleResult LastResult;
	FlowComponent->OnBattleResultReturned.AddLambda([&ResultCount, &LastResult](const FBattleResult& InResult)
	{
		++ResultCount;
		LastResult = InResult;
	});

	FlowComponent->TryStartBattle(MakeIntegrationBattleInput(2000.0, 10000.0, 100.0, 1.0, 100.0, 100.0, 30));
	TestEqual("Exactly one battle result", ResultCount, 1);
	TestEqual("Myself wins", static_cast<int32>(LastResult.Reason), static_cast<int32>(EBattleEndReason::Success));
	TestEqual("Winner is myself", static_cast<int32>(LastResult.Winner), static_cast<int32>(EBattleTeam::Myself));
	TestEqual("Battle ends in round one", LastResult.EndRound, 1);

	FlowComponent->TryStopBattle(TEXT("AutomationAbortAfterResult"));
	TestEqual("Abort cannot duplicate result", ResultCount, 1);
	TestEqual("Original success remains", static_cast<int32>(LastResult.Reason), static_cast<int32>(EBattleEndReason::Success));

	DestroyIntegrationBattleFlow(FlowComponent, World);
	return true;
}

//验证我方被敌方击杀时回传失败结果与敌方胜方
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleFlowEnemyWinTest,
	"CleanSoftTissue.Battle.Flow.EnemyWin",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleFlowEnemyWinTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	AActor* FlowOwner = nullptr;
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateIntegrationBattleFlow(World, FlowOwner);
	if (!TestNotNull("Battle flow component created", FlowComponent))
	{
		DestroyIntegrationBattleFlow(FlowComponent, World);
		return false;
	}

	int32 ResultCount = 0;
	FBattleResult LastResult;
	FlowComponent->OnBattleResultReturned.AddLambda([&ResultCount, &LastResult](const FBattleResult& InResult)
	{
		++ResultCount;
		LastResult = InResult;
	});

	FlowComponent->TryStartBattle(MakeIntegrationBattleInput(1.0, 100.0, 100.0, 2000.0, 10000.0, 100.0, 30));
	TestEqual("Exactly one battle result", ResultCount, 1);
	TestEqual("Myself fails", static_cast<int32>(LastResult.Reason), static_cast<int32>(EBattleEndReason::Fail));
	TestEqual("Winner is enemy", static_cast<int32>(LastResult.Winner), static_cast<int32>(EBattleTeam::Enemy));

	DestroyIntegrationBattleFlow(FlowComponent, World);
	return true;
}

//验证回合上限到达时判敌方胜, 并停止排程
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleFlowTimeoutTest,
	"CleanSoftTissue.Battle.Flow.Timeout",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleFlowTimeoutTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	AActor* FlowOwner = nullptr;
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateIntegrationBattleFlow(World, FlowOwner);
	if (!TestNotNull("Battle flow component created", FlowComponent))
	{
		DestroyIntegrationBattleFlow(FlowComponent, World);
		return false;
	}

	int32 ResultCount = 0;
	FBattleResult LastResult;
	FlowComponent->OnBattleResultReturned.AddLambda([&ResultCount, &LastResult](const FBattleResult& InResult)
	{
		++ResultCount;
		LastResult = InResult;
	});

	FlowComponent->TryStartBattle(MakeIntegrationBattleInput(600.0, 20000.0, 100.0, 600.0, 20000.0, 100.0, 2));
	TestEqual("Exactly one timeout result", ResultCount, 1);
	TestEqual("Battle times out", static_cast<int32>(LastResult.Reason), static_cast<int32>(EBattleEndReason::Timeout));
	TestEqual("Enemy wins timeout", static_cast<int32>(LastResult.Winner), static_cast<int32>(EBattleTeam::Enemy));
	TestEqual("Timeout detected after crossing round cap", LastResult.EndRound, 3);
	TestEqual("Round cap is preserved", LastResult.MaxRound, 2);

	DestroyIntegrationBattleFlow(FlowComponent, World);
	return true;
}

//验证未绑定动作委托的裸单位调用ExecuteActionByTag时安全返回失败
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleFlowUnboundActionHandlerTest,
	"CleanSoftTissue.Battle.Flow.UnboundActionHandler",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleFlowUnboundActionHandlerTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull("Test world created", World))
	{
		return false;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACleanSoftTissuePet* BareUnit = World->SpawnActor<ACleanSoftTissuePet>(SpawnParameters);
	if (!TestNotNull("Bare unit created", BareUnit))
	{
		World->DestroyWorld(false);
		return false;
	}

	const FGameplayTag AttackTag = CleanSoftTissueBattleGameplayTags::GetAttackTag(EBattleTeam::Myself);
	TestFalse("Unbound handler refuses valid tag", BareUnit->ExecuteActionByTag(AttackTag));
	TestFalse("Unbound handler refuses invalid tag", BareUnit->ExecuteActionByTag(FGameplayTag()));

	World->DestroyWorld(false);
	return true;
}

//验证战斗运行期可从流程组件按阵营查到主角单位, 且与阵营单位列表一致
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleFlowTeamQueryTest,
	"CleanSoftTissue.Battle.Flow.TeamQuery",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleFlowTeamQueryTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	AActor* FlowOwner = nullptr;
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateIntegrationBattleFlow(World, FlowOwner);
	if (!TestNotNull("Battle flow component created", FlowComponent))
	{
		DestroyIntegrationBattleFlow(FlowComponent, World);
		return false;
	}

	ACleanSoftTissueCharacter* MyselfCharacter = nullptr;
	ACleanSoftTissueCharacter* EnemyCharacter = nullptr;
	int32 MyselfUnitCount = 0;
	int32 MyselfListedCharacterCount = 0;
	FlowComponent->OnBattleStarted.AddLambda([FlowComponent, &MyselfCharacter, &EnemyCharacter,
		&MyselfUnitCount, &MyselfListedCharacterCount]()
	{
		MyselfCharacter = FlowComponent->GetTeamCharacter(EBattleTeam::Myself);
		EnemyCharacter = FlowComponent->GetTeamCharacter(EBattleTeam::Enemy);

		TArray<ACleanSoftTissueUnit*> MyselfUnits;
		FlowComponent->GetTeamUnits(EBattleTeam::Myself, MyselfUnits, true);
		MyselfUnitCount = MyselfUnits.Num();
		for (const ACleanSoftTissueUnit* ListedUnit : MyselfUnits)
		{
			if (ListedUnit == MyselfCharacter)
			{
				++MyselfListedCharacterCount;
			}
		}
	});

	FlowComponent->TryStartBattle(MakeIntegrationBattleInput(2000.0, 10000.0, 100.0, 1.0, 100.0, 100.0, 30));
	TestNotNull("Myself character queryable", MyselfCharacter);
	TestNotNull("Enemy character queryable", EnemyCharacter);
	TestTrue("Myself query resolves at least one unit", MyselfUnitCount > 0);
	TestEqual("Myself character listed exactly once", MyselfListedCharacterCount, 1);

	DestroyIntegrationBattleFlow(FlowComponent, World);
	return true;
}

#if WITH_EDITOR
#include "Z_Editor/CleanSoftTissueBattleBlueprintBuilder.h"

//验证重保存后的战斗玩法蓝图仍指向正确原生父类
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleBlueprintContract,
	"CleanSoftTissue.Battle.Blueprint.Contract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleBlueprintContract::RunTest(const FString& Parameters)
{
	return TestTrue("Battle scenario blueprint is valid", UCleanSoftTissueBattleBlueprintBuilder::ValidateBattleBlueprints());
}
#endif

#endif
