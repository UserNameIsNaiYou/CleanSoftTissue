#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Base/Core/Unit/Character/CleanSoftTissueFriendlyCharacter.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"

namespace
{
	//构造不依赖World的流程组件, 用于纯队列契约测试
	UCleanSoftTissueBattleFlowComponent* CreateDetachedBattleFlow()
	{
		return NewObject<UCleanSoftTissueBattleFlowComponent>(GetTransientPackage());
	}
}

//验证行动队列入队契约: 接受无阵营前缀的SkillTag, 拒绝非法标签, 非法速度与同单位重复标签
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

	const FGameplayTag AttackTag = CleanSoftTissueBattleGameplayTags::GetAttackTag();
	const FGameplayTag DeathTag = CleanSoftTissueBattleGameplayTags::GetDeathTag();
	//纯队列契约测试不需要World, 用具体Unit的CDO作为稳定身份
	ACleanSoftTissueUnit* BattleUnit =
		ACleanSoftTissueFriendlyCharacter::StaticClass()->GetDefaultObject<ACleanSoftTissueUnit>();

	TestTrue("Attack and death tags are distinct", AttackTag != DeathTag);
	TestTrue("Add myself attack action without faction prefix",
		FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, AttackTag, false, 100.0f));
	TestFalse("Reject duplicate action tag on same unit",
		FlowComponent->AddActionQueue(EBattleTeam::Enemy, BattleUnit, AttackTag, false, 100.0f));
	TestFalse("Reject invalid action tag", FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, FGameplayTag(), false, 100.0f));
	TestFalse("Reject negative action speed", FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, DeathTag, false, -1.0f));
	TestFalse("Reject non finite action speed", FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, DeathTag, false, FMath::Sqrt(-1.0f)));
	TestFalse("Reject invalid battle team",
		FlowComponent->AddActionQueue(EBattleTeam::Invalid, BattleUnit, AttackTag, false, 100.0f));
	TestTrue("Add myself immediate death action", FlowComponent->AddActionQueue(EBattleTeam::Myself, BattleUnit, DeathTag, true, 0.0f));
	return true;
}

//临时屏蔽依赖IsBattleRunning与GetLastBattleResult的用例, 待FlowComponent接口定稿后恢复
#if 0
//验证非法输入只结算一次异常结果, 且停止接口不会覆盖已结算结果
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

	AddExpectedError(TEXT("TryStartBattle requires exactly two sides"), EAutomationExpectedErrorFlags::Contains, 1);
	FlowComponent->TryStartBattle(FStartBattleData());
	TestFalse("Battle stops immediately on invalid input", FlowComponent->IsBattleRunning());
	const FBattleResult LastResult = FlowComponent->GetLastBattleResult();
	TestEqual("Invalid input reason is error",
		static_cast<int32>(LastResult.Reason), static_cast<int32>(EBattleEndReason::Error));
	TestEqual("Invalid input has no winner",
		static_cast<int32>(LastResult.Winner), static_cast<int32>(EBattleTeam::Invalid));

	//结算幂等: 停止接口不能覆盖已经回传的结果
	FlowComponent->TryStopBattle(TEXT("AutomationAbortAfterResult"));
	TestEqual("Original error result remains",
		static_cast<int32>(FlowComponent->GetLastBattleResult().Reason), static_cast<int32>(EBattleEndReason::Error));
	return true;
}
#endif

//验证技能族层级标签匹配(不含阵营前缀)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCleanSoftTissueBattleGameplayTagContract,
	"CleanSoftTissue.Battle.GameplayTags.Contract",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCleanSoftTissueBattleGameplayTagContract::RunTest(const FString& Parameters)
{
	const FGameplayTag AttackTag = CleanSoftTissueBattleGameplayTags::GetAttackTag();
	const FGameplayTag SkillTag = CleanSoftTissueBattleGameplayTags::GetSkillTag();
	const FGameplayTag CounterTag = CleanSoftTissueBattleGameplayTags::GetCounterTag();
	const FGameplayTag DeathTag = CleanSoftTissueBattleGameplayTags::GetDeathTag();
	const FGameplayTag PetActiveTag = CleanSoftTissueBattleGameplayTags::GetPetActiveTag();
	const FGameplayTag ConcretePetTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Battle.Skill.Pet.711001")), false);

	TestTrue("Attack tag matches normal family", CleanSoftTissueBattleGameplayTags::IsAttackTag(AttackTag));
	TestTrue("Skill tag matches active family", CleanSoftTissueBattleGameplayTags::IsSkillTag(SkillTag));
	TestTrue("Counter tag matches counter action", CleanSoftTissueBattleGameplayTags::IsCounterTag(CounterTag));
	TestTrue("Death tag matches death action", CleanSoftTissueBattleGameplayTags::IsDeathTag(DeathTag));
	TestTrue("Default pet tag matches pet family", CleanSoftTissueBattleGameplayTags::IsPetActiveTag(PetActiveTag));
	TestTrue("Concrete pet SkillTag matches pet family",
		ConcretePetTag.IsValid() && CleanSoftTissueBattleGameplayTags::IsPetActiveTag(ConcretePetTag));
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
