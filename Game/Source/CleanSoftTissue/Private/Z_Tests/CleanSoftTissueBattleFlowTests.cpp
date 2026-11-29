#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Base/Core/Unit/Character/CleanSoftTissueEnemyCharacter.h"
#include "Base/Core/Unit/Character/CleanSoftTissueFriendlyCharacter.h"
#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Component/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Core/Unit/Pet/CleanSoftTissuePet.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillSubsystem.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

namespace
{
	//创建集成测试所需的World和战斗流程组件, 并注册默认单位类映射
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
		FlowComponent->BattleUnitClasses.Add(CleanSoftTissueBattleGameplayTags::BattleUnitMyselfCharacter,
			ACleanSoftTissueFriendlyCharacter::StaticClass());
		FlowComponent->BattleUnitClasses.Add(CleanSoftTissueBattleGameplayTags::BattleUnitEnemyCharacter,
			ACleanSoftTissueEnemyCharacter::StaticClass());
		FlowComponent->BattleUnitClasses.Add(CleanSoftTissueBattleGameplayTags::BattleUnitMyselfPet,
			ACleanSoftTissuePet::StaticClass());
		FlowComponent->BattleUnitClasses.Add(CleanSoftTissueBattleGameplayTags::BattleUnitEnemyPet,
			ACleanSoftTissuePet::StaticClass());
		OutFlowOwner->AddInstanceComponent(FlowComponent);
		FlowComponent->RegisterComponent();
		return FlowComponent;
	}

	//销毁集成测试World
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

	//构造带有标准主角能力Tag池(普攻+反击+死亡)的单个单位输入
	FBattleUnitData MakeStandardCharacterUnitData(const TCHAR* UnitName, double Attack, double MaxHp, double Speed,
		const TArray<FGameplayTag>& ExtraSkillTags = {})
	{
		FBattleUnitData UnitData;
		UnitData.UnitName = FName(UnitName);
		UnitData.Attributes.Attack = Attack;
		UnitData.Attributes.Defense = 0.0;
		UnitData.Attributes.MaxHp = MaxHp;
		UnitData.Attributes.Speed = Speed;
		UnitData.BattleSkillTags.Add(CleanSoftTissueBattleGameplayTags::GetAttackTag());
		UnitData.BattleSkillTags.Add(CleanSoftTissueBattleGameplayTags::GetCounterTag());
		UnitData.BattleSkillTags.Add(CleanSoftTissueBattleGameplayTags::GetDeathTag());
		for (const FGameplayTag& ExtraTag : ExtraSkillTags)
		{
			if (ExtraTag.IsValid())
			{
				UnitData.BattleSkillTags.AddUnique(ExtraTag);
			}
		}
		return UnitData;
	}

	//构造1v1战斗输入
	FStartBattleData MakeIntegrationBattleInput(const FBattleUnitData& MyselfUnit, const FBattleUnitData& EnemyUnit,
		int32 RoundCap)
	{
		FBattleTeamData MyselfTeam;
		MyselfTeam.Units.Add(CleanSoftTissueBattleGameplayTags::BattleUnitMyselfCharacter, MyselfUnit);

		FBattleTeamData EnemyTeam;
		EnemyTeam.Units.Add(CleanSoftTissueBattleGameplayTags::BattleUnitEnemyCharacter, EnemyUnit);

		FStartBattleData BattleInput;
		BattleInput.RoundCap = RoundCap;
		BattleInput.TeamDatas.Add(EBattleTeam::Myself, MyselfTeam);
		BattleInput.TeamDatas.Add(EBattleTeam::Enemy, EnemyTeam);
		return BattleInput;
	}
}

//验证双属性集分层契约: 普通玩法Unit只持有UnitAttributeSet, 战中挂载BattleAttributeSet并在EndPlay干净卸载
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleDualAttributeSetContractTest,
	"CleanSoftTissue.Battle.Flow.DualAttributeSetContract",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleDualAttributeSetContractTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	AActor* FlowOwner = nullptr;
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateIntegrationBattleFlow(World, FlowOwner);
	if (!TestNotNull("Battle flow component created", FlowComponent))
	{
		DestroyIntegrationBattleFlow(FlowComponent, World);
		return false;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACleanSoftTissueFriendlyCharacter* Unit = World->SpawnActor<ACleanSoftTissueFriendlyCharacter>(SpawnParams);
	if (!TestNotNull("Unit spawned", Unit))
	{
		DestroyIntegrationBattleFlow(FlowComponent, World);
		return false;
	}

	UCleanSoftTissueAbilitySystemComponent* Asc = Unit->GetUnitAbilitySystemComponent();
	TestNotNull("Unit has default UnitAttributeSet outside battle",
		Asc ? Asc->GetSet<UCleanSoftTissueUnitAttributeSet>() : nullptr);
	TestNull("Unit has no BattleAttributeSet outside battle",
		Asc ? Asc->GetSet<UCleanSoftTissueBattleAttributeSet>() : nullptr);
	TestFalse("Unbound unit ExecuteActionByTag returns false",
		Unit->ExecuteActionByTag(CleanSoftTissueBattleGameplayTags::GetAttackTag()));

	UCleanSoftTissueBattleComponent* BattleComponent = NewObject<UCleanSoftTissueBattleComponent>(Unit, TEXT("BattleComponent"));
	Unit->AddInstanceComponent(BattleComponent);
	BattleComponent->RegisterComponent();

	const FBattleUnitData UnitData = MakeStandardCharacterUnitData(TEXT("Hero"), 1200.0, 8000.0, 150.0);
	TestTrue("InitializeBattleUnit succeeds", BattleComponent->InitializeBattleUnit(
		EBattleTeam::Myself, CleanSoftTissueBattleGameplayTags::BattleUnitMyselfCharacter, UnitData, FlowComponent));
	TestNotNull("BattleAttributeSet mounted during battle",
		Asc ? Asc->GetSet<UCleanSoftTissueBattleAttributeSet>() : nullptr);
	TestTrue("Attack ability granted", BattleComponent->HasBattleAbility(CleanSoftTissueBattleGameplayTags::GetAttackTag()));
	TestTrue("Death ability granted", BattleComponent->HasBattleAbility(CleanSoftTissueBattleGameplayTags::GetDeathTag()));

	BattleComponent->DestroyComponent();
	TestNull("BattleAttributeSet removed on BattleComponent EndPlay",
		Asc ? Asc->GetSet<UCleanSoftTissueBattleAttributeSet>() : nullptr);
	TestNotNull("UnitAttributeSet preserved after leaving battle",
		Asc ? Asc->GetSet<UCleanSoftTissueUnitAttributeSet>() : nullptr);
	TestFalse("ActionHandler unbound after BattleComponent EndPlay",
		Unit->ExecuteActionByTag(CleanSoftTissueBattleGameplayTags::GetAttackTag()));

	DestroyIntegrationBattleFlow(FlowComponent, World);
	return true;
}

//验证全流程击杀收口: 普攻GA自主入队, 死亡GA监听OnUnitDied自主插队并完成胜负结算与清理
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleFlowKillSettlementTest,
	"CleanSoftTissue.Battle.Flow.KillSettlement",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleFlowKillSettlementTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	AActor* FlowOwner = nullptr;
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateIntegrationBattleFlow(World, FlowOwner);
	if (!TestNotNull("Battle flow component created", FlowComponent))
	{
		DestroyIntegrationBattleFlow(FlowComponent, World);
		return false;
	}

	const FStartBattleData Input = MakeIntegrationBattleInput(
		MakeStandardCharacterUnitData(TEXT("Hero"), 2000.0, 10000.0, 150.0),
		MakeStandardCharacterUnitData(TEXT("Slime"), 1.0, 100.0, 100.0),
		30);
	FlowComponent->TryStartBattle(Input);

	//结算后BattleFlow会清理BattleUnits, 验证全链路无错误并干净收口
	TestNull("Myself unit cleared after settlement",
		FlowComponent->FindBattleUnit(CleanSoftTissueBattleGameplayTags::BattleUnitMyselfCharacter));
	TestNull("Enemy unit cleared after settlement",
		FlowComponent->FindBattleUnit(CleanSoftTissueBattleGameplayTags::BattleUnitEnemyCharacter));

	DestroyIntegrationBattleFlow(FlowComponent, World);
	return true;
}

//验证回合上限超时结算与2v1伴生灵宠无死亡/反击标签的全流程无异常收口
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleFlowTimeoutAndPetTest,
	"CleanSoftTissue.Battle.Flow.TimeoutAndPet",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleFlowTimeoutAndPetTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	AActor* FlowOwner = nullptr;
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateIntegrationBattleFlow(World, FlowOwner);
	if (!TestNotNull("Battle flow component created", FlowComponent))
	{
		DestroyIntegrationBattleFlow(FlowComponent, World);
		return false;
	}

	FBattleUnitData PetData;
	PetData.UnitName = TEXT("CompanionPet");
	PetData.Attributes.Attack = 0.0;
	PetData.Attributes.MaxHp = 1.0;
	PetData.Attributes.Speed = 0.0;
	PetData.BattleSkillTags.Add(CleanSoftTissueBattleGameplayTags::GetPetActiveTag());

	FStartBattleData Input = MakeIntegrationBattleInput(
		MakeStandardCharacterUnitData(TEXT("Hero"), 600.0, 50000.0, 100.0,
			{ CleanSoftTissueBattleGameplayTags::GetSkillTag() }),
		MakeStandardCharacterUnitData(TEXT("TankBoss"), 600.0, 50000.0, 100.0),
		3);
	Input.TeamDatas[EBattleTeam::Myself].Units.Add(CleanSoftTissueBattleGameplayTags::BattleUnitMyselfPet, PetData);

	FlowComponent->TryStartBattle(Input);

	TestNull("Myself unit cleared on timeout",
		FlowComponent->FindBattleUnit(CleanSoftTissueBattleGameplayTags::BattleUnitMyselfCharacter));
	TestNull("Myself pet cleared on timeout",
		FlowComponent->FindBattleUnit(CleanSoftTissueBattleGameplayTags::BattleUnitMyselfPet));
	TestNull("Enemy unit cleared on timeout",
		FlowComponent->FindBattleUnit(CleanSoftTissueBattleGameplayTags::BattleUnitEnemyCharacter));

	DestroyIntegrationBattleFlow(FlowComponent, World);
	return true;
}

#endif
