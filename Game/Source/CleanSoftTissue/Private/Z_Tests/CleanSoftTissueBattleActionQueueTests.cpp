#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Base/Core/Unit/Character/CleanSoftTissueFriendlyCharacter.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"

namespace
{
	//创建不依赖World的流程组件, 用于纯队列契约测试
	UCleanSoftTissueBattleFlowComponent* CreateDetachedBattleFlow()
	{
		return NewObject<UCleanSoftTissueBattleFlowComponent>(GetTransientPackage());
	}

	//构造只有一方输入的非法战斗输入, 用于校验输入守卫
	FStartBattleData MakeSingleSideBattleInput()
	{
		FBattleTeamData MyselfSide;
		MyselfSide.UnitName = TEXT("AutomationMyself");
		MyselfSide.Attributes.Speed = 100.0;

		FStartBattleData BattleInput;
		BattleInput.RoundCap = 30;
		BattleInput.TeamDatas.Add(EBattleTeam::Myself, MyselfSide);
		return BattleInput;
	}
}

//验证行动队列入队契约: 拒绝非法标签, 非法速度, 重复标签与跨阵营错配
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleQueueContract,
	"CleanSoftTissue.Battle.ActionQueue.Contract",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleQueueContract::RunTest(const FString& Parameters)
{
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateDetachedBattleFlow();
	if (!TestNotNull("Battle flow component created", FlowComponent))
	{
		return false;
	}

	const FGameplayTag MyselfAttackTag = CleanSoftTissueBattleGameplayTags::GetAttackTag(EBattleTeam::Myself);
	const FGameplayTag EnemyAttackTag = CleanSoftTissueBattleGameplayTags::GetAttackTag(EBattleTeam::Enemy);
	const FGameplayTag MyselfDeathTag = CleanSoftTissueBattleGameplayTags::GetDeathTag(EBattleTeam::Myself);
	//纯队列契约测试不需要World, 用具体Unit的CDO作为稳定身份
	ACleanSoftTissueUnit* BattleUnit =
		ACleanSoftTissueFriendlyCharacter::StaticClass()->GetDefaultObject<ACleanSoftTissueUnit>();

	TestNotEqual("Both factions have distinct instance tags", MyselfAttackTag.ToString(), EnemyAttackTag.ToString());
	TestTrue("Add myself attack action", FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, MyselfAttackTag, false, 100.0f));
	TestTrue("Add enemy attack action", FlowComponent->AddActionQueue(EBattleTeam::Enemy, BattleUnit, EnemyAttackTag, false, 100.0f));
	TestFalse("Reject duplicate action tag", FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, MyselfAttackTag, false, 200.0f));
	TestFalse("Reject invalid action tag", FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, FGameplayTag(), false, 100.0f));
	TestFalse("Reject negative action speed", FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, MyselfDeathTag, false, -1.0f));
	TestFalse("Reject non finite action speed", FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, MyselfDeathTag, false, FMath::Sqrt(-1.0f)));
	TestFalse("Reject base tag without faction",
		FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, CleanSoftTissueBattleGameplayTags::CharacterBaseNormal, false, 100.0f));
	//阵营由入队方显式传入, 与实例标签自带阵营不一致时必须拒绝
	TestFalse("Reject mismatched battle team",
		FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, EnemyAttackTag, false, 100.0f));
	TestFalse("Reject invalid battle team",
		FlowComponent->AddActionQueue(EBattleTeam::Invalid, BattleUnit, MyselfAttackTag, false, 100.0f));
	TestTrue("Add myself immediate death action", FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, MyselfDeathTag, true, 0.0f));
	return true;
}

//验证非法输入只回传一次异常结果, 且停止接口不会重复结算
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleFlowInvalidInput,
	"CleanSoftTissue.Battle.Flow.InvalidInput",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleFlowInvalidInput::RunTest(const FString& Parameters)
{
	UCleanSoftTissueBattleFlowComponent* FlowComponent = CreateDetachedBattleFlow();
	if (!TestNotNull("Battle flow component created", FlowComponent))
	{
		return false;
	}

	int32 ResultCount = 0;
	FBattleResult LastResult;
	FlowComponent->OnBattleResultReturned.AddLambda([&ResultCount, &LastResult](const FBattleResult& InResult)
	{
		++ResultCount;
		LastResult = InResult;
	});

	AddExpectedError(TEXT("TryStartBattle requires exactly two sides"), EAutomationExpectedErrorFlags::Contains, 1);
	FlowComponent->TryStartBattle(MakeSingleSideBattleInput());
	TestEqual("Invalid input returns exactly one result", ResultCount, 1);
	TestEqual("Invalid input reason is error",
		static_cast<int32>(LastResult.Reason), static_cast<int32>(EBattleEndReason::Error));
	TestEqual("Invalid input has no winner",
		static_cast<int32>(LastResult.Winner), static_cast<int32>(EBattleTeam::Invalid));

	//结算幂等: 停止接口不能覆盖或复制已经回传的结果
	FlowComponent->TryStopBattle(TEXT("AutomationAbortAfterResult"));
	TestEqual("Abort cannot duplicate result", ResultCount, 1);
	TestEqual("Original error result remains",
		static_cast<int32>(LastResult.Reason), static_cast<int32>(EBattleEndReason::Error));
	return true;
}

//验证目标层级标签的阵营解析与基础技能匹配
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleGameplayTagContract,
	"CleanSoftTissue.Battle.GameplayTags.Contract",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleGameplayTagContract::RunTest(const FString& Parameters)
{
	const FGameplayTag MyselfAttackTag = CleanSoftTissueBattleGameplayTags::GetAttackTag(EBattleTeam::Myself);
	const FGameplayTag EnemyDeathTag = CleanSoftTissueBattleGameplayTags::GetDeathTag(EBattleTeam::Enemy);

	TestTrue("Myself attack is a normal attack", CleanSoftTissueBattleGameplayTags::IsAttackTag(MyselfAttackTag));
	TestTrue("Enemy death is a death action", CleanSoftTissueBattleGameplayTags::IsDeathTag(EnemyDeathTag));
	TestEqual("Myself attack resolves faction",
		static_cast<int32>(CleanSoftTissueBattleGameplayTags::GetFactionFromActionTag(MyselfAttackTag)),
		static_cast<int32>(EBattleTeam::Myself));
	TestEqual("Enemy death resolves faction",
		static_cast<int32>(CleanSoftTissueBattleGameplayTags::GetFactionFromActionTag(EnemyDeathTag)),
		static_cast<int32>(EBattleTeam::Enemy));
	TestEqual("Base normal tag maps to myself instance",
		CleanSoftTissueBattleGameplayTags::MakeActionTag(EBattleTeam::Myself, CleanSoftTissueBattleGameplayTags::CharacterBaseNormal).ToString(),
		MyselfAttackTag.ToString());
	return true;
}

//验证总表GameplayTag父级回退查找: 精准配置优先, 未配置或空占位自动回退父级通用骨骼
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueSpineRegistryFallbackContract,
	"CleanSoftTissue.Battle.SpineRegistry.Fallback",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueSpineRegistryFallbackContract::RunTest(const FString& Parameters)
{
	UCleanSoftTissueSpineRegistryAsset* RegistryAsset = NewObject<UCleanSoftTissueSpineRegistryAsset>(GetTransientPackage());
	if (!TestNotNull("Spine registry created", RegistryAsset))
	{
		return false;
	}

	const FGameplayTag FlyParentTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Unit.Spine.Pet.Fly")), false);
	const FGameplayTag BirdTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Unit.Spine.Pet.Fly.Bird")), false);
	const FGameplayTag SwallowTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Unit.Spine.Pet.Fly.Swallow")), false);
	if (!TestTrue("Pet fly tags registered", FlyParentTag.IsValid() && BirdTag.IsValid() && SwallowTag.IsValid()))
	{
		return false;
	}

	FUnitSpineAssetEntry FlyEntry;
	FlyEntry.SkeletonDataAsset = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Art/spines/pet_fly-data.pet_fly-data")));
	FlyEntry.AtlasDataAsset = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Art/spines/pet_fly-atlas.pet_fly-atlas")));
	FlyEntry.VisualScale = 1.0f;

	FUnitSpineAssetEntry SwallowEntry;
	SwallowEntry.SkeletonDataAsset = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Art/spines/pet_swallow-data.pet_swallow-data")));
	SwallowEntry.AtlasDataAsset = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Art/spines/pet_swallow-atlas.pet_swallow-atlas")));
	SwallowEntry.VisualScale = 1.25f;

	//空占位行不应遮蔽父级通用骨骼
	FUnitSpineAssetEntry EmptyPlaceholderEntry;
	RegistryAsset->SpineAssetMap.Add(FlyParentTag, FlyEntry);
	RegistryAsset->SpineAssetMap.Add(BirdTag, EmptyPlaceholderEntry);
	RegistryAsset->SpineAssetMap.Add(SwallowTag, SwallowEntry);

	FUnitSpineAssetEntry ResolvedEntry;
	FGameplayTag MatchedTag;
	TestTrue("Bird falls back to parent Pet.Fly", RegistryAsset->ResolveSpineAssetByTag(BirdTag, ResolvedEntry, MatchedTag));
	TestEqual("Bird matched parent tag", MatchedTag.ToString(), FlyParentTag.ToString());
	TestEqual("Bird resolved parent scale", ResolvedEntry.VisualScale, 1.0f);

	TestTrue("Swallow hits exact tag", RegistryAsset->ResolveSpineAssetByTag(SwallowTag, ResolvedEntry, MatchedTag));
	TestEqual("Swallow matched exact tag", MatchedTag.ToString(), SwallowTag.ToString());
	TestEqual("Swallow resolved exact scale", ResolvedEntry.VisualScale, 1.25f);

	TestFalse("Invalid tag returns false", RegistryAsset->ResolveSpineAssetByTag(FGameplayTag(), ResolvedEntry, MatchedTag));
	return true;
}

#endif
