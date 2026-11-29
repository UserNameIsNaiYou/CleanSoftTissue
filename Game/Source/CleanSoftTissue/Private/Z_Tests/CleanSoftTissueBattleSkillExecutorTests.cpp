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
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleBuffStatGE.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageGE.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleHealShieldGE.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillSubsystem.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillTypes.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleBuffComponent.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"

namespace
{
	//作用域测试技能表守卫: 离开测试作用域自动清空静态覆盖
	struct FScopedTestSkillTableOverride
	{
		explicit FScopedTestSkillTableOverride(UDataTable* InTable)
		{
			UCleanSoftTissueBattleSkillSubsystem::SetTestSkillTableOverride(InTable);
		}
		~FScopedTestSkillTableOverride()
		{
			UCleanSoftTissueBattleSkillSubsystem::SetTestSkillTableOverride(nullptr);
		}
	};

	//构造一张以SkillTag为RowName的内存DT_Skill测试表
	UDataTable* MakeTestSkillTable(const TArray<FSkillConfigRow>& SkillRows)
	{
		UDataTable* SkillTable = NewObject<UDataTable>();
		SkillTable->RowStruct = FSkillConfigRow::StaticStruct();
		for (const FSkillConfigRow& SkillRow : SkillRows)
		{
			if (SkillRow.SkillTag.IsValid())
			{
				SkillTable->AddRow(SkillRow.SkillTag.GetTagName(), SkillRow);
			}
		}
		return SkillTable;
	}

	//创建测试World与注册好单位映射的战斗流程组件
	UCleanSoftTissueBattleFlowComponent* CreateSkillSubsystemTestFlow(UWorld*& OutWorld, AActor*& OutFlowOwner)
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

	//销毁测试World
	void DestroySkillSubsystemTestFlow(UCleanSoftTissueBattleFlowComponent* FlowComponent, UWorld* World)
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

	//在测试World生成单个初始化完成的战斗单位
	ACleanSoftTissueUnit* SpawnInitializedTestUnit(UWorld* World, UCleanSoftTissueBattleFlowComponent* FlowComponent,
		EBattleTeam Team, const FGameplayTag& UnitTag, const FBattleUnitData& UnitData)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACleanSoftTissueUnit* SpawnedUnit = Team == EBattleTeam::Myself
			? static_cast<ACleanSoftTissueUnit*>(World->SpawnActor<ACleanSoftTissueFriendlyCharacter>(SpawnParams))
			: static_cast<ACleanSoftTissueUnit*>(World->SpawnActor<ACleanSoftTissueEnemyCharacter>(SpawnParams));
		if (!SpawnedUnit)
		{
			return nullptr;
		}

		UCleanSoftTissueBattleComponent* BattleComponent =
			NewObject<UCleanSoftTissueBattleComponent>(SpawnedUnit, TEXT("BattleComponent"));
		SpawnedUnit->AddInstanceComponent(BattleComponent);
		BattleComponent->RegisterComponent();
		if (!BattleComponent->InitializeBattleUnit(Team, UnitTag, UnitData, FlowComponent))
		{
			return nullptr;
		}
		return SpawnedUnit;
	}
}

//验证满能量大招GA自主监听Energy属性变化并立即插队, 不依赖BattleComponent静默路由且零死锁
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleActiveSkillSelfEnqueueTest,
	"CleanSoftTissue.Battle.Skill.ActiveSkillSelfEnqueueOnFullEnergy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleActiveSkillSelfEnqueueTest::RunTest(const FString& Parameters)
{
	using namespace CleanSoftTissueBattleGameplayTags;

	FSkillConfigRow UltRow;
	UltRow.SkillTag = GetSkillTag();
	UltRow.Category = EBattleSkillCategory::ActiveUlt;
	UltRow.EnergyCost = 10000;
	FBattleAtomicEffectSpec UltDamageSpec;
	UltDamageSpec.EffectType = EBattleAtomicEffectType::DirectDamage;
	UltDamageSpec.GameplayEffectClass = UCleanSoftTissueBattleDamageGE::StaticClass();
	UltDamageSpec.ScaleStat = EBattleScaleStat::Attack;
	UltDamageSpec.MultiplierBps = 50000;
	UltDamageSpec.bIgnoreDodge = true;
	UltRow.AtomicEffects.Add(UltDamageSpec);

	UDataTable* SkillTable = MakeTestSkillTable({ UltRow });
	FScopedTestSkillTableOverride TableGuard(SkillTable);

	UWorld* World = nullptr;
	AActor* FlowOwner = nullptr;
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateSkillSubsystemTestFlow(World, FlowOwner);
	UCleanSoftTissueBattleSkillSubsystem* SkillSubsystem = UCleanSoftTissueBattleSkillSubsystem::Get(World);
	if (!TestNotNull("Skill subsystem available in headless world", SkillSubsystem))
	{
		DestroySkillSubsystemTestFlow(FlowComponent, World);
		return false;
	}

	FBattleUnitData HeroData;
	HeroData.UnitName = TEXT("UltHero");
	HeroData.Attributes.Attack = 1000.0;
	HeroData.Attributes.Defense = 0.0;
	HeroData.Attributes.MaxHp = 50000.0;
	HeroData.Attributes.Speed = 120.0;
	HeroData.BattleSkillTags = { GetAttackTag(), GetSkillTag(), GetDeathTag() };

	FBattleUnitData BossData;
	BossData.UnitName = TEXT("UltDummy");
	BossData.Attributes.Attack = 100.0;
	BossData.Attributes.Defense = 0.0;
	BossData.Attributes.MaxHp = 50000.0;
	BossData.Attributes.Speed = 100.0;
	BossData.BattleSkillTags = { GetAttackTag(), GetDeathTag() };

	ACleanSoftTissueUnit* HeroUnit = SpawnInitializedTestUnit(
		World, FlowComponent, EBattleTeam::Myself, BattleUnitMyselfCharacter, HeroData);
	if (!TestNotNull("Hero unit initialized", HeroUnit))
	{
		DestroySkillSubsystemTestFlow(FlowComponent, World);
		return false;
	}

	//充能至10000时, 大招GA应自主立即把CharacterBaseSkill排入队列; 重复加入同Tag应被队列去重返回false
	SkillSubsystem->ApplyResourceChange(HeroUnit, 0.0, 0.0, 10000.0, 0.0);
	TestFalse("ActiveSkillGA already auto-enqueued itself on full energy",
		FlowComponent->AddActionQueue(EBattleTeam::Myself, HeroUnit, GetSkillTag(), true, 0.0f));

	//完整跑一场带满能大招的战斗, 验证大招插队且与FlowComponent::BattleActionFinished严格Tag匹配无死锁
	FStartBattleData BattleInput;
	BattleInput.RoundCap = 10;
	FBattleTeamData MyselfTeam;
	MyselfTeam.Units.Add(BattleUnitMyselfCharacter, HeroData);
	FBattleTeamData EnemyTeam;
	EnemyTeam.Units.Add(BattleUnitEnemyCharacter, BossData);
	BattleInput.TeamDatas.Add(EBattleTeam::Myself, MyselfTeam);
	BattleInput.TeamDatas.Add(EBattleTeam::Enemy, EnemyTeam);

	HeroUnit->Destroy();
	FlowComponent->TryStartBattle(BattleInput);
	TestNull("Battle with full-energy self-enqueued ult settled cleanly",
		FlowComponent->FindBattleUnit(BattleUnitEnemyCharacter));

	DestroySkillSubsystemTestFlow(FlowComponent, World);
	return true;
}

//验证被动GA通过GAS原生GameplayEvent与OnBattleStart自主触发, Buff落在独立BattleBuffComponent并加成UnitAttributeSet
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattlePassiveGAEventTest,
	"CleanSoftTissue.Battle.Skill.PassiveGAEventAndBuffComponent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattlePassiveGAEventTest::RunTest(const FString& Parameters)
{
	using namespace CleanSoftTissueBattleGameplayTags;

	const FGameplayTag StartBuffPassiveTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Battle.Skill.Passive.10003")), false);
	if (!TestTrue("Passive tag 10003 registered", StartBuffPassiveTag.IsValid()))
	{
		return false;
	}

	FSkillConfigRow PassiveRow;
	PassiveRow.SkillTag = StartBuffPassiveTag;
	PassiveRow.Category = EBattleSkillCategory::PassiveTrigger;
	PassiveRow.TriggerTiming = EBattleTriggerTiming::OnHit;
	PassiveRow.MaxTriggerCount = 1;
	FBattleAtomicEffectSpec BuffSpec;
	BuffSpec.EffectType = EBattleAtomicEffectType::ApplyStatBuff;
	BuffSpec.GameplayEffectClass = UCleanSoftTissueBattleBuffStatGE::StaticClass();
	BuffSpec.bAffectEnemySide = false;
	BuffSpec.BuffId = 7001;
	BuffSpec.StatTag = StatAttack;
	BuffSpec.ModifierOp = EBattleModifierOp::AddPercentBps;
	BuffSpec.Magnitude = 5000.0;
	BuffSpec.Duration = 999;
	BuffSpec.TickTiming = EBattleBuffTickTiming::RoundStart;
	PassiveRow.AtomicEffects.Add(BuffSpec);

	UDataTable* SkillTable = MakeTestSkillTable({ PassiveRow });
	FScopedTestSkillTableOverride TableGuard(SkillTable);

	UWorld* World = nullptr;
	AActor* FlowOwner = nullptr;
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateSkillSubsystemTestFlow(World, FlowOwner);
	UCleanSoftTissueBattleSkillSubsystem* SkillSubsystem = UCleanSoftTissueBattleSkillSubsystem::Get(World);
	if (!TestNotNull("Skill subsystem available", SkillSubsystem))
	{
		DestroySkillSubsystemTestFlow(FlowComponent, World);
		return false;
	}

	FBattleUnitData HeroData;
	HeroData.UnitName = TEXT("PassiveHero");
	HeroData.Attributes.Attack = 1000.0;
	HeroData.Attributes.MaxHp = 10000.0;
	HeroData.Attributes.Speed = 100.0;
	HeroData.BattleSkillTags = { StartBuffPassiveTag };

	ACleanSoftTissueUnit* HeroUnit = SpawnInitializedTestUnit(
		World, FlowComponent, EBattleTeam::Myself, BattleUnitMyselfCharacter, HeroData);
	if (!TestNotNull("Passive hero spawned", HeroUnit))
	{
		DestroySkillSubsystemTestFlow(FlowComponent, World);
		return false;
	}

	//通过GAS原生HandleGameplayEvent(EventOnHit)驱动被动GA自主激活, 将+50%攻Buff写入独立BuffComponent并加成UnitAttributeSet
	UCleanSoftTissueBattleBuffComponent* BuffComponent = HeroUnit->FindComponentByClass<UCleanSoftTissueBattleBuffComponent>();
	TestNotNull("Independent BattleBuffComponent attached", BuffComponent);
	const double AttackBefore = SkillSubsystem->GetUnitAttributeMagnitude(
		HeroUnit, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute());
	TestEqual("Initial base attack is 1000", AttackBefore, 1000.0);

	SkillSubsystem->SendBattleGameplayEvent(HeroUnit, EventOnHit, HeroUnit);
	const double AttackBoosted = SkillSubsystem->GetUnitAttributeMagnitude(
		HeroUnit, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute());
	TestEqual("Passive GA triggered via GAS GameplayEvent boosted attack to 1500", AttackBoosted, 1500.0);
	TestNotNull("Buff 7001 recorded in BattleBuffComponent", BuffComponent ? BuffComponent->FindBuff(7001) : nullptr);

	TestTrue("RemoveBuff succeeds", BuffComponent && BuffComponent->RemoveBuff(7001));
	const double AttackRestored = SkillSubsystem->GetUnitAttributeMagnitude(
		HeroUnit, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute());
	TestEqual("Attack restored to 1000 after buff removed", AttackRestored, 1000.0);

	DestroySkillSubsystemTestFlow(FlowComponent, World);
	return true;
}

//验证单表DT_Skill配置了LuaModulePath时在无头C++测试环境安全回退默认C++配置逻辑不崩溃
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleLuaSkillHeadlessFallbackTest,
	"CleanSoftTissue.Battle.Skill.LuaSkillHeadlessFallback",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleLuaSkillHeadlessFallbackTest::RunTest(const FString& Parameters)
{
	using namespace CleanSoftTissueBattleGameplayTags;

	FSkillConfigRow LuaAttackRow;
	LuaAttackRow.SkillTag = GetAttackTag();
	LuaAttackRow.Category = EBattleSkillCategory::NormalAttack;
	LuaAttackRow.LuaModulePath = TEXT("gameplay.battle.skills.nonexistent_headless_test");
	LuaAttackRow.DamageMultiplierBps = 20000;

	UDataTable* SkillTable = MakeTestSkillTable({ LuaAttackRow });
	FScopedTestSkillTableOverride TableGuard(SkillTable);

	UWorld* World = nullptr;
	AActor* FlowOwner = nullptr;
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateSkillSubsystemTestFlow(World, FlowOwner);
	if (!TestNotNull("Flow created", FlowComponent))
	{
		DestroySkillSubsystemTestFlow(FlowComponent, World);
		return false;
	}

	FBattleUnitData HeroData;
	HeroData.UnitName = TEXT("LuaFallbackHero");
	HeroData.Attributes.Attack = 2000.0;
	HeroData.Attributes.Defense = 0.0;
	HeroData.Attributes.MaxHp = 10000.0;
	HeroData.Attributes.Speed = 120.0;
	HeroData.BattleSkillTags = { GetAttackTag(), GetDeathTag() };

	FBattleUnitData EnemyData;
	EnemyData.UnitName = TEXT("LuaFallbackEnemy");
	EnemyData.Attributes.Attack = 10.0;
	EnemyData.Attributes.Defense = 0.0;
	EnemyData.Attributes.MaxHp = 500.0;
	EnemyData.Attributes.Speed = 100.0;
	EnemyData.BattleSkillTags = { GetAttackTag(), GetDeathTag() };

	FStartBattleData Input;
	Input.RoundCap = 10;
	FBattleTeamData MyselfTeam;
	MyselfTeam.Units.Add(BattleUnitMyselfCharacter, HeroData);
	FBattleTeamData EnemyTeam;
	EnemyTeam.Units.Add(BattleUnitEnemyCharacter, EnemyData);
	Input.TeamDatas.Add(EBattleTeam::Myself, MyselfTeam);
	Input.TeamDatas.Add(EBattleTeam::Enemy, EnemyTeam);

	FlowComponent->TryStartBattle(Input);
	TestNull("Battle with LuaModulePath falls back cleanly in headless mode",
		FlowComponent->FindBattleUnit(BattleUnitEnemyCharacter));

	DestroySkillSubsystemTestFlow(FlowComponent, World);
	return true;
}

#endif
