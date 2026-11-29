#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillSubsystem.h"

#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Component/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Core/Unit/Component/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageGE.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleHealShieldGE.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleBuffComponent.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"
#include "Gameplay/Battle/Framework/Visual/CleanSoftTissueBattleEffectActor.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"
#include "UObject/UObjectHash.h"

namespace
{
	constexpr int32 StunBuffId = 9001; //眩晕Buff固定主键
	constexpr int32 StunBuffDuration = 1; //眩晕持续一次出手
	constexpr double MinimumMultiplier = 0.1; //乘区下限, 防止负向叠乘出现负值
	const TCHAR* DefaultSkillTablePath = TEXT("/Game/Data/DT_Skill.DT_Skill"); //默认技能表对象路径
	TWeakObjectPtr<UDataTable> GTestSkillTableOverride; //仅用于无头测试覆盖技能表

	//把万分比结果钳制在合法区间
	double ClampBasisPoints(double Value)
	{
		return FMath::Clamp(Value, 0.0, static_cast<double>(CleanSoftTissueBattleRule::BasisPointScale));
	}

	//获取单位挂载的战斗组件
	UCleanSoftTissueBattleComponent* GetUnitBattleComponent(const ACleanSoftTissueUnit* Unit)
	{
		return Unit ? Unit->FindComponentByClass<UCleanSoftTissueBattleComponent>() : nullptr;
	}

	//获取单位挂载的回合Buff组件
	UCleanSoftTissueBattleBuffComponent* GetUnitBuffComponent(const ACleanSoftTissueUnit* Unit)
	{
		return Unit ? Unit->FindComponentByClass<UCleanSoftTissueBattleBuffComponent>() : nullptr;
	}
}

//获取当前World的战斗技能子系统
UCleanSoftTissueBattleSkillSubsystem* UCleanSoftTissueBattleSkillSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetSubsystem<UCleanSoftTissueBattleSkillSubsystem>() : nullptr;
}

//仅用于自动化测试覆盖内存技能表
void UCleanSoftTissueBattleSkillSubsystem::SetTestSkillTableOverride(UDataTable* InTestSkillTable)
{
	GTestSkillTableOverride = InTestSkillTable;
}

//世界销毁时清空缓存索引与计数
void UCleanSoftTissueBattleSkillSubsystem::Deinitialize()
{
	SkillTable = nullptr;
	SkillRowByTag.Reset();
	TriggerCountByUnitAndSkill.Reset();
	bAttemptedDefaultSkillTable = false;
	Super::Deinitialize();
}

//重置本场战斗内的技能触发计数
void UCleanSoftTissueBattleSkillSubsystem::ResetBattleState()
{
	TriggerCountByUnitAndSkill.Reset();
}

//显式覆盖当前World使用的技能表并重建O(1)索引
void UCleanSoftTissueBattleSkillSubsystem::SetSkillTableOverride(UDataTable* InSkillTable)
{
	SkillTable = InSkillTable;
	bAttemptedDefaultSkillTable = (SkillTable != nullptr);
	RebuildSkillRowIndex();
}

//确保默认技能表已按需加载并构建索引
void UCleanSoftTissueBattleSkillSubsystem::EnsureSkillTableLoaded() const
{
	//测试覆盖表变更时同步刷新当前World缓存
	if (GTestSkillTableOverride.IsValid() && SkillTable != GTestSkillTableOverride.Get())
	{
		UCleanSoftTissueBattleSkillSubsystem* MutableSelf = const_cast<UCleanSoftTissueBattleSkillSubsystem*>(this);
		MutableSelf->SkillTable = GTestSkillTableOverride.Get();
		MutableSelf->bAttemptedDefaultSkillTable = true;
		MutableSelf->RebuildSkillRowIndex();
		return;
	}
	if (SkillTable || bAttemptedDefaultSkillTable)
	{
		return;
	}

	UCleanSoftTissueBattleSkillSubsystem* MutableSelf = const_cast<UCleanSoftTissueBattleSkillSubsystem*>(this);
	MutableSelf->bAttemptedDefaultSkillTable = true;
	MutableSelf->SkillTable = LoadObject<UDataTable>(nullptr, DefaultSkillTablePath);
	MutableSelf->RebuildSkillRowIndex();
}

//从当前技能表重建SkillTag到配置行的O(1)索引
void UCleanSoftTissueBattleSkillSubsystem::RebuildSkillRowIndex()
{
	SkillRowByTag.Reset();
	if (!SkillTable)
	{
		return;
	}

	for (const TPair<FName, uint8*>& RowEntry : SkillTable->GetRowMap())
	{
		const FSkillConfigRow* SkillRow = reinterpret_cast<const FSkillConfigRow*>(RowEntry.Value);
		if (!SkillRow)
		{
			continue;
		}
		FGameplayTag ResolvedTag = SkillRow->SkillTag;
		if (!ResolvedTag.IsValid() && !RowEntry.Key.IsNone())
		{
			ResolvedTag = FGameplayTag::RequestGameplayTag(RowEntry.Key, false);
		}
		if (ResolvedTag.IsValid())
		{
			SkillRowByTag.Add(ResolvedTag, SkillRow);
		}
	}
}

//按SkillTag以O(1)查找技能配置行
const FSkillConfigRow* UCleanSoftTissueBattleSkillSubsystem::FindSkillRowByTag(const FGameplayTag& SkillTag) const
{
	if (!SkillTag.IsValid())
	{
		return nullptr;
	}
	EnsureSkillTableLoaded();
	if (!SkillTable)
	{
		return nullptr;
	}

	if (const FSkillConfigRow* const* CachedRow = SkillRowByTag.Find(SkillTag))
	{
		return *CachedRow;
	}

	const FSkillConfigRow* FoundRow = SkillTable->FindRow<FSkillConfigRow>(
		SkillTag.GetTagName(), TEXT("UCleanSoftTissueBattleSkillSubsystem::FindSkillRowByTag"), false);
	if (!FoundRow)
	{
		for (const TPair<FName, uint8*>& RowEntry : SkillTable->GetRowMap())
		{
			const FSkillConfigRow* CandidateRow = reinterpret_cast<const FSkillConfigRow*>(RowEntry.Value);
			if (CandidateRow && CandidateRow->SkillTag == SkillTag)
			{
				FoundRow = CandidateRow;
				break;
			}
		}
	}
	if (FoundRow)
	{
		const_cast<UCleanSoftTissueBattleSkillSubsystem*>(this)->SkillRowByTag.Add(SkillTag, FoundRow);
	}
	return FoundRow;
}

//按类别或标签族推导默认GA匹配标签
FGameplayTag UCleanSoftTissueBattleSkillSubsystem::ResolveDefaultBaseCategoryTag(
	const FGameplayTag& SkillTag, const FSkillConfigRow* SkillRow) const
{
	using namespace CleanSoftTissueBattleGameplayTags;
	if (SkillRow)
	{
		switch (SkillRow->Category)
		{
		case EBattleSkillCategory::NormalAttack:
			return CharacterBaseNormal;
		case EBattleSkillCategory::ActiveUlt:
			return CharacterBaseSkill;
		case EBattleSkillCategory::Counter:
			return CharacterBaseCounter;
		case EBattleSkillCategory::Death:
			return CharacterBaseDead;
		case EBattleSkillCategory::PetActive:
			return PetBaseActive;
		case EBattleSkillCategory::PassiveTrigger:
			return BattleSkillPassiveRoot;
		default:
			break;
		}
	}

	if (IsAttackTag(SkillTag))
	{
		return CharacterBaseNormal;
	}
	if (IsSkillTag(SkillTag))
	{
		return CharacterBaseSkill;
	}
	if (IsCounterTag(SkillTag))
	{
		return CharacterBaseCounter;
	}
	if (IsDeathTag(SkillTag))
	{
		return CharacterBaseDead;
	}
	if (IsPetActiveTag(SkillTag))
	{
		return PetBaseActive;
	}
	if (IsPassiveTag(SkillTag))
	{
		return BattleSkillPassiveRoot;
	}
	return FGameplayTag();
}

//按技能表或默认GA继承树解析SkillTag对应的GA子类
TSubclassOf<UCleanSoftTissueBattleGA> UCleanSoftTissueBattleSkillSubsystem::ResolveAbilityClassForSkill(
	const FGameplayTag& SkillTag) const
{
	if (!SkillTag.IsValid())
	{
		return nullptr;
	}

	const FSkillConfigRow* SkillRow = FindSkillRowByTag(SkillTag);
	if (SkillRow && SkillRow->AbilityClass && !SkillRow->AbilityClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return SkillRow->AbilityClass;
	}

	const FGameplayTag DefaultBaseTag = ResolveDefaultBaseCategoryTag(SkillTag, SkillRow);
	if (!DefaultBaseTag.IsValid())
	{
		return nullptr;
	}

	//通过类继承树匹配默认GA子类, 保持Framework层对Abilities层零编译依赖
	TArray<UClass*> DerivedClasses;
	GetDerivedClasses(UCleanSoftTissueBattleGA::StaticClass(), DerivedClasses, false);
	for (UClass* DerivedClass : DerivedClasses)
	{
		if (!DerivedClass || DerivedClass->HasAnyClassFlags(CLASS_Abstract)
			|| !DerivedClass->IsChildOf(UCleanSoftTissueBattleGA::StaticClass()))
		{
			continue;
		}
		const UCleanSoftTissueBattleGA* AbilityDefault = DerivedClass->GetDefaultObject<UCleanSoftTissueBattleGA>();
		if (!AbilityDefault)
		{
			continue;
		}
		TArray<FGameplayTag> GrantableBaseTags;
		AbilityDefault->GetGrantableBaseActionTags(GrantableBaseTags);
		if (GrantableBaseTags.Contains(DefaultBaseTag))
		{
			return DerivedClass;
		}
	}
	return nullptr;
}

//通过宿主ASC读取指定属性的当前生效值
double UCleanSoftTissueBattleSkillSubsystem::GetUnitAttributeMagnitude(
	const ACleanSoftTissueUnit* Unit, const FGameplayAttribute& Attribute) const
{
	const UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent =
		Unit ? Unit->GetUnitAbilitySystemComponent() : nullptr;
	if (!AbilitySystemComponent || !Attribute.IsValid())
	{
		return 0.0;
	}
	return static_cast<double>(AbilitySystemComponent->GetNumericAttribute(Attribute));
}

//判断战斗单位是否仍存活
bool UCleanSoftTissueBattleSkillSubsystem::IsUnitAlive(const ACleanSoftTissueUnit* Unit) const
{
	return GetUnitAttributeMagnitude(Unit, UCleanSoftTissueBattleAttributeSet::GetHPAttribute()) > 0.0;
}

//判断战斗单位是否可被敌方单体技能选中(灵宠不可选中)
bool UCleanSoftTissueBattleSkillSubsystem::IsUnitTargetable(const ACleanSoftTissueUnit* Unit) const
{
	const UCleanSoftTissueBattleComponent* BattleComponent = GetUnitBattleComponent(Unit);
	if (!BattleComponent)
	{
		return false;
	}
	return !CleanSoftTissueBattleGameplayTags::IsPetUnitTag(BattleComponent->GetUnitTag());
}

//通过BattleFlowComponent解析目标单位(基于UnitTag, 不使用失效对等引用)
ACleanSoftTissueUnit* UCleanSoftTissueBattleSkillSubsystem::ResolveTargetUnit(
	const ACleanSoftTissueUnit* CasterUnit, const UCleanSoftTissueBattleFlowComponent* FlowComponent,
	bool bAffectEnemySide, bool bPreferPet) const
{
	const UCleanSoftTissueBattleComponent* CasterComponent = GetUnitBattleComponent(CasterUnit);
	if (!CasterComponent || !FlowComponent)
	{
		return nullptr;
	}

	const EBattleTeam CasterTeam = CasterComponent->GetBattleTeam();
	const EBattleTeam TargetTeam = bAffectEnemySide ? GetOppositeFaction(CasterTeam) : CasterTeam;
	if (TargetTeam == EBattleTeam::Invalid)
	{
		return nullptr;
	}

	//主角给自己施加增益/治疗时直接返回自身, 省去一次查表且兼容单兵无Flow容器测试
	if (!bAffectEnemySide && !bPreferPet
		&& !CleanSoftTissueBattleGameplayTags::IsPetUnitTag(CasterComponent->GetUnitTag()))
	{
		return const_cast<ACleanSoftTissueUnit*>(CasterUnit);
	}

	if (bPreferPet)
	{
		const FGameplayTag PetTag = CleanSoftTissueBattleGameplayTags::GetPetUnitTag(TargetTeam);
		if (ACleanSoftTissueUnit* PetUnit = FlowComponent->FindBattleUnit(PetTag))
		{
			return PetUnit;
		}
	}

	const FGameplayTag CharacterTag = CleanSoftTissueBattleGameplayTags::GetCharacterUnitTag(TargetTeam);
	if (ACleanSoftTissueUnit* CharacterUnit = FlowComponent->FindBattleUnit(CharacterTag))
	{
		return CharacterUnit;
	}

	//兜底: 阵营下使用自定义UnitTag时回退查找阵营根标签下的首个可选中单位
	TArray<ACleanSoftTissueUnit*> TeamUnits;
	FlowComponent->FindBattleUnitsByTag(CleanSoftTissueBattleGameplayTags::GetTeamUnitRootTag(TargetTeam), TeamUnits);
	for (ACleanSoftTissueUnit* CandidateUnit : TeamUnits)
	{
		if (IsValid(CandidateUnit) && IsUnitTargetable(CandidateUnit))
		{
			return CandidateUnit;
		}
	}
	return TeamUnits.Num() > 0 ? TeamUnits[0] : nullptr;
}

//按SkillTag执行一次单段命中判定, 落地伤害GE, 吸血, 击晕与GAS战斗事件
FBattleHitResolution UCleanSoftTissueBattleSkillSubsystem::ResolveHitByTag(
	ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit,
	UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& SkillTag,
	double DamageMultiplierBps, bool bCanCrit, bool bIgnoreDodge, bool bIsPetDamage,
	double SourceAttackOverride, TSubclassOf<UGameplayEffect> DamageEffectClass)
{
	using namespace CleanSoftTissueBattleGameplayTags;
	FBattleHitResolution Resolution;
	if (!AttackerUnit || !TargetUnit || !IsUnitAlive(AttackerUnit) || !IsUnitAlive(TargetUnit)
		|| !IsUnitTargetable(TargetUnit))
	{
		return Resolution;
	}

	UAbilitySystemComponent* SourceAsc = AttackerUnit->GetAbilitySystemComponent();
	UAbilitySystemComponent* TargetAsc = TargetUnit->GetAbilitySystemComponent();
	if (!SourceAsc || !TargetAsc)
	{
		return Resolution;
	}

	//暴击优先于闪避: 暴击成立时必定命中, 未暴击才进入闪避判定
	Resolution.bCrit = bCanCrit && RollBasisPoints(FMath::RoundToInt32(ClampBasisPoints(
		GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetCritAttribute())
		- GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetAntiCritAttribute()))));
	if (!Resolution.bCrit && !bIgnoreDodge)
	{
		Resolution.bDodged = RollBasisPoints(FMath::RoundToInt32(ClampBasisPoints(
			GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetDodgeAttribute())
			- GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetAntiDodgeAttribute()))));
	}

	const FSkillConfigRow* SkillRow = SkillTag.IsValid() ? FindSkillRowByTag(SkillTag) : nullptr;
	if (SkillRow && SkillRow->ProjectileEffectID > 0)
	{
		ACleanSoftTissueBattleEffectActor::SpawnBattleEffectById(AttackerUnit, SkillRow->ProjectileEffectID,
			AttackerUnit, TargetUnit, FlowComponent);
	}

	//若未显式传入GE类, 从技能行首个DirectDamage原子效果读取, 最后兜底BattleDamageGE
	TSubclassOf<UGameplayEffect> ResolvedDamageGEClass = DamageEffectClass;
	if (!ResolvedDamageGEClass && SkillRow)
	{
		for (const FBattleAtomicEffectSpec& Spec : SkillRow->AtomicEffects)
		{
			if (Spec.EffectType == EBattleAtomicEffectType::DirectDamage && Spec.GameplayEffectClass)
			{
				ResolvedDamageGEClass = Spec.GameplayEffectClass;
				break;
			}
		}
	}
	if (!ResolvedDamageGEClass)
	{
		ResolvedDamageGEClass = UCleanSoftTissueBattleDamageGE::StaticClass();
	}

	if (!Resolution.bDodged)
	{
		FGameplayEffectContextHandle EffectContext = SourceAsc->MakeEffectContext();
		EffectContext.AddSourceObject(AttackerUnit);
		const FGameplayEffectSpecHandle DamageSpec = SourceAsc->MakeOutgoingSpec(
			ResolvedDamageGEClass, 1.0f, EffectContext);
		if (!DamageSpec.Data.IsValid())
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleSkillSubsystem::ResolveHitByTag damage spec creation failed"));
			return Resolution;
		}

		DamageSpec.Data->SetSetByCallerMagnitude(DataDamageMultiplier, static_cast<float>(FMath::Max(1.0, DamageMultiplierBps)));
		DamageSpec.Data->SetSetByCallerMagnitude(DataCritFlag, Resolution.bCrit ? 1.0f : 0.0f);
		DamageSpec.Data->SetSetByCallerMagnitude(DataPetFlag, bIsPetDamage ? 1.0f : 0.0f);
		if (SourceAttackOverride > 0.0)
		{
			DamageSpec.Data->SetSetByCallerMagnitude(DataAttackOverride, static_cast<float>(SourceAttackOverride));
		}

		const double HpBefore = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueBattleAttributeSet::GetHPAttribute());
		const double ShieldBefore = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueBattleAttributeSet::GetShieldAttribute());
		TargetAsc->ApplyGameplayEffectSpecToSelf(*DamageSpec.Data.Get());
		const double HpAfter = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueBattleAttributeSet::GetHPAttribute());
		const double ShieldAfter = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueBattleAttributeSet::GetShieldAttribute());

		Resolution.ShieldAbsorbed = FMath::Max(0.0, ShieldBefore - ShieldAfter);
		Resolution.HpLoss = FMath::Max(0.0, HpBefore - HpAfter);
		Resolution.Damage = FMath::Max(0.0, Resolution.HpLoss + Resolution.ShieldAbsorbed);
		Resolution.bHit = true;
	}

	//命中表现: 受击特效与受击动作只在真实命中时播放
	if (Resolution.bHit)
	{
		if (SkillRow && SkillRow->HitEffectID > 0)
		{
			ACleanSoftTissueBattleEffectActor::SpawnBattleEffectById(AttackerUnit, SkillRow->HitEffectID,
				AttackerUnit, TargetUnit, FlowComponent);
		}
		PlayHitReaction(TargetUnit);
	}

	//吸血只在真实扣血时结算
	if (Resolution.HpLoss > 0.0 && IsUnitAlive(AttackerUnit))
	{
		Resolution.Heal = ResolveLifeSteal(AttackerUnit, TargetUnit, Resolution.HpLoss);
		if (Resolution.Heal > 0.0)
		{
			ApplyResourceChange(AttackerUnit, Resolution.Heal, 0.0, 0.0, 0.0);
		}
	}

	//击晕判定只对存活目标生效
	if (Resolution.bHit && IsUnitAlive(TargetUnit))
	{
		Resolution.bStunned = TryApplyStun(AttackerUnit, TargetUnit);
	}

	//通过GAS原生GameplayEvent广播战斗事件, 由被动GA自主响应
	if (Resolution.bHit)
	{
		SendBattleGameplayEvent(AttackerUnit, Resolution.bCrit ? EventOnCrit : EventOnHit, TargetUnit);
		SendBattleGameplayEvent(TargetUnit, EventOnDamaged, AttackerUnit);
	}
	else if (Resolution.bDodged)
	{
		SendBattleGameplayEvent(TargetUnit, EventOnDodge, AttackerUnit);
	}
	return Resolution;
}

//按SkillTag执行一次主动或被动技能的全部原子效果
void UCleanSoftTissueBattleSkillSubsystem::ExecuteSkillByTag(ACleanSoftTissueUnit* CasterUnit,
	UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& SkillTag)
{
	if (!CasterUnit || !IsUnitAlive(CasterUnit))
	{
		return;
	}

	const FSkillConfigRow* SkillRow = SkillTag.IsValid() ? FindSkillRowByTag(SkillTag) : nullptr;
	ACleanSoftTissueUnit* PrimaryTargetUnit = ResolveTargetUnit(CasterUnit, FlowComponent, true, false);
	const UCleanSoftTissueBattleComponent* CasterBattleComponent = GetUnitBattleComponent(CasterUnit);
	const bool bIsPetCaster = CasterBattleComponent
		&& CleanSoftTissueBattleGameplayTags::IsPetUnitTag(CasterBattleComponent->GetUnitTag());

	//灵宠技能实时读取己方主角含Buff的当前攻击力
	double OwnerAttackBase = 0.0;
	if (bIsPetCaster)
	{
		ACleanSoftTissueUnit* OwnerCharacter = ResolveTargetUnit(CasterUnit, FlowComponent, false, false);
		OwnerAttackBase = GetUnitAttributeMagnitude(OwnerCharacter, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute());
	}

	if (!SkillRow)
	{
		const FBattleHitResolution Resolution = ResolveHitByTag(CasterUnit, PrimaryTargetUnit, FlowComponent,
			FGameplayTag(), CleanSoftTissueBattleRule::BasisPointScale, true, false, bIsPetCaster, OwnerAttackBase, nullptr);
		if (Resolution.HpLoss > 0.0)
		{
			ChargeTargetEnergy(PrimaryTargetUnit, Resolution.HpLoss);
		}
		return;
	}

	const TPair<FObjectKey, FGameplayTag> TriggerKey(FObjectKey(CasterUnit), SkillTag);
	const int32* TriggerCount = TriggerCountByUnitAndSkill.Find(TriggerKey);
	const int32 CurrentTriggerCount = TriggerCount ? *TriggerCount : 0;
	if (SkillRow->MaxTriggerCount > 0 && CurrentTriggerCount >= SkillRow->MaxTriggerCount)
	{
		return;
	}
	TriggerCountByUnitAndSkill.Add(TriggerKey, CurrentTriggerCount + 1);

	ExecuteResolvedSkillRow(CasterUnit, PrimaryTargetUnit, FlowComponent, SkillRow, OwnerAttackBase);
}

//按已解析的技能行执行具体原子效果数组
void UCleanSoftTissueBattleSkillSubsystem::ExecuteResolvedSkillRow(ACleanSoftTissueUnit* CasterUnit,
	ACleanSoftTissueUnit* PrimaryTargetUnit, UCleanSoftTissueBattleFlowComponent* FlowComponent,
	const FSkillConfigRow* SkillRow, double OwnerAttackBase)
{
	if (!CasterUnit || !SkillRow)
	{
		return;
	}

	if (SkillRow->CastEffectID > 0)
	{
		ACleanSoftTissueBattleEffectActor::SpawnBattleEffectById(CasterUnit, SkillRow->CastEffectID,
			CasterUnit, PrimaryTargetUnit, FlowComponent);
	}

	const UCleanSoftTissueBattleComponent* CasterBattleComponent = GetUnitBattleComponent(CasterUnit);
	const bool bIsPetCaster = CasterBattleComponent
		&& CleanSoftTissueBattleGameplayTags::IsPetUnitTag(CasterBattleComponent->GetUnitTag());

	if (SkillRow->AtomicEffects.Num() == 0)
	{
		const FBattleHitResolution Resolution = ResolveHitByTag(CasterUnit, PrimaryTargetUnit, FlowComponent,
			SkillRow->SkillTag, SkillRow->DamageMultiplierBps, true, false, bIsPetCaster, OwnerAttackBase, nullptr);
		if (Resolution.HpLoss > 0.0)
		{
			ChargeTargetEnergy(PrimaryTargetUnit, Resolution.HpLoss);
		}
		return;
	}

	for (const FBattleAtomicEffectSpec& EffectSpec : SkillRow->AtomicEffects)
	{
		ExecuteAtomicEffect(CasterUnit, PrimaryTargetUnit, FlowComponent, EffectSpec);
	}
}

//执行单条原子效果
void UCleanSoftTissueBattleSkillSubsystem::ExecuteAtomicEffect(ACleanSoftTissueUnit* CasterUnit,
	ACleanSoftTissueUnit* PrimaryTargetUnit, UCleanSoftTissueBattleFlowComponent* FlowComponent,
	const FBattleAtomicEffectSpec& EffectSpec)
{
	using namespace CleanSoftTissueBattleGameplayTags;
	if (!CasterUnit)
	{
		return;
	}

	ACleanSoftTissueUnit* AffectedUnit = ResolveTargetUnit(CasterUnit, FlowComponent, EffectSpec.bAffectEnemySide,
		EffectSpec.EffectType == EBattleAtomicEffectType::GrantExtraAction);
	if (EffectSpec.bAffectEnemySide && !EffectSpec.bIgnoreDodge && PrimaryTargetUnit)
	{
		AffectedUnit = PrimaryTargetUnit;
	}
	if (!AffectedUnit)
	{
		return;
	}
	const bool bConditionMet = CheckEffectCondition(EffectSpec, CasterUnit, AffectedUnit);
	if (!bConditionMet || !RollBasisPoints(EffectSpec.ChanceBps))
	{
		return;
	}

	const bool bApplyConditionalBonus = EffectSpec.Condition != EBattleEffectCondition::None && bConditionMet;
	const double ScaleValue = ResolveScaleValue(EffectSpec, CasterUnit, AffectedUnit, FlowComponent);
	const int32 EffectiveMultiplierBps = FMath::Max(0, EffectSpec.MultiplierBps
		+ (bApplyConditionalBonus ? EffectSpec.ConditionalBonusBps : 0));
	const double ScaledAmount = ScaleValue * EffectiveMultiplierBps / CleanSoftTissueBattleRule::BasisPointScale;

	const UCleanSoftTissueBattleComponent* CasterBattleComponent = GetUnitBattleComponent(CasterUnit);
	const bool bIsPetCaster = CasterBattleComponent
		&& IsPetUnitTag(CasterBattleComponent->GetUnitTag());
	double OwnerAttackBase = 0.0;
	if (bIsPetCaster)
	{
		ACleanSoftTissueUnit* OwnerCharacter = ResolveTargetUnit(CasterUnit, FlowComponent, false, false);
		OwnerAttackBase = GetUnitAttributeMagnitude(OwnerCharacter, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute());
	}

	switch (EffectSpec.EffectType)
	{
	case EBattleAtomicEffectType::DirectDamage:
	{
		const FBattleHitResolution Resolution = ResolveHitByTag(CasterUnit, AffectedUnit, FlowComponent,
			FGameplayTag(), EffectiveMultiplierBps, EffectSpec.bCanCrit, EffectSpec.bIgnoreDodge,
			EffectSpec.bIsPetDamage, OwnerAttackBase, EffectSpec.GameplayEffectClass);
		if (Resolution.HpLoss > 0.0)
		{
			ChargeTargetEnergy(AffectedUnit, Resolution.HpLoss);
		}
		break;
	}
	case EBattleAtomicEffectType::Heal:
	{
		const double HealBonus = 1.0
			+ GetUnitAttributeMagnitude(CasterUnit, UCleanSoftTissueUnitAttributeSet::GetHealBonusAttribute())
			/ CleanSoftTissueBattleRule::BasisPointScale;
		const double AppliedHeal = ScaledAmount * FMath::Max(MinimumMultiplier, HealBonus);
		ApplyResourceChange(AffectedUnit, AppliedHeal, 0.0, 0.0, 0.0, EffectSpec.GameplayEffectClass);
		break;
	}
	case EBattleAtomicEffectType::AddShield:
		ApplyResourceChange(AffectedUnit, 0.0, ScaledAmount, 0.0, 0.0, EffectSpec.GameplayEffectClass);
		break;
	case EBattleAtomicEffectType::ModifyEnergy:
	{
		const double EnergyDelta = EffectSpec.FlatValue != 0.0 ? EffectSpec.FlatValue : ScaledAmount;
		ApplyResourceChange(AffectedUnit, 0.0, 0.0, EnergyDelta, 0.0, EffectSpec.GameplayEffectClass);
		break;
	}
	case EBattleAtomicEffectType::ApplyStatBuff:
	case EBattleAtomicEffectType::ApplyControl:
	case EBattleAtomicEffectType::ApplyDot:
	{
		if (UCleanSoftTissueBattleBuffComponent* BuffComponent = GetUnitBuffComponent(AffectedUnit))
		{
			FBattleBuffInstance BuffInstance;
			BuffInstance.BuffId = EffectSpec.BuffId != 0
				? EffectSpec.BuffId : FMath::Max(1, static_cast<int32>(EffectSpec.EffectType));
			BuffInstance.SourceTeam = CasterBattleComponent ? CasterBattleComponent->GetBattleTeam() : EBattleTeam::Invalid;
			BuffInstance.RemainingCount = FMath::Max(1, EffectSpec.Duration);
			BuffInstance.TickTiming = EffectSpec.TickTiming;
			BuffInstance.MaxStacks = FMath::Max(1, EffectSpec.MaxStacks);
			BuffInstance.Magnitude = EffectSpec.Magnitude;
			BuffInstance.ModifierOp = EffectSpec.ModifierOp;
			BuffInstance.StatTag = EffectSpec.StatTag;
			BuffInstance.StateTag = EffectSpec.StateTag;
			BuffInstance.bIsDot = EffectSpec.EffectType == EBattleAtomicEffectType::ApplyDot;
			BuffInstance.DotKind = EffectSpec.DotKind;
			BuffInstance.DotAmountSnapshot = BuffInstance.bIsDot ? ScaledAmount : 0.0;
			BuffInstance.bExtendDurationIfPresent = EffectSpec.bExtendDurationIfPresent;
			BuffInstance.GameplayEffectClass = EffectSpec.GameplayEffectClass;
			BuffInstance.RefreshPolicy = EffectSpec.RefreshPolicy;
			if (BuffInstance.MaxStacks > 1 && BuffInstance.RefreshPolicy == EBattleBuffRefreshPolicy::RefreshDuration)
			{
				BuffInstance.RefreshPolicy = EBattleBuffRefreshPolicy::StackAndRefresh;
			}
			BuffComponent->ApplyBuff(BuffInstance);
		}
		break;
	}
	case EBattleAtomicEffectType::GrantExtraAction:
	{
		const FGameplayTag ExtraActionTag = EffectSpec.ExtraActionTag.IsValid()
			? EffectSpec.ExtraActionTag
			: FGameplayTag::RequestGameplayTag(EffectSpec.ExtraActionTagName, false);
		if (UCleanSoftTissueBattleComponent* AffectedBattleComponent = GetUnitBattleComponent(AffectedUnit))
		{
			if (ExtraActionTag.IsValid() && AffectedBattleComponent->HasBattleAbility(ExtraActionTag)
				&& RollBasisPoints(EffectSpec.ProcChanceBps))
			{
				AffectedBattleComponent->QueueImmediateAction(ExtraActionTag);
			}
		}
		break;
	}
	default:
		break;
	}
}

//按治疗, 护盾, 能量与固定伤害一次性构造资源GE
bool UCleanSoftTissueBattleSkillSubsystem::ApplyResourceChange(ACleanSoftTissueUnit* TargetUnit,
	double Heal, double ShieldGain, double EnergyDelta, double FlatDamage,
	TSubclassOf<UGameplayEffect> ResourceEffectClass)
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent =
		TargetUnit ? TargetUnit->GetUnitAbilitySystemComponent() : nullptr;
	if (!AbilitySystemComponent || !AbilitySystemComponent->GetSet<UCleanSoftTissueBattleAttributeSet>())
	{
		return false;
	}
	if (Heal <= 0.0 && ShieldGain <= 0.0 && FMath::IsNearlyZero(EnergyDelta) && FlatDamage <= 0.0)
	{
		return false;
	}

	TSubclassOf<UGameplayEffect> ResolvedEffectClass = ResourceEffectClass
		? ResourceEffectClass : TSubclassOf<UGameplayEffect>(UCleanSoftTissueBattleHealShieldGE::StaticClass());
	FGameplayEffectContextHandle EffectContext = AbilitySystemComponent->MakeEffectContext();
	EffectContext.AddSourceObject(TargetUnit);
	const FGameplayEffectSpecHandle EffectSpec = AbilitySystemComponent->MakeOutgoingSpec(
		ResolvedEffectClass, 1.0f, EffectContext);
	if (!EffectSpec.Data.IsValid())
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleSkillSubsystem::ApplyResourceChange effect spec creation failed"));
		return false;
	}

	EffectSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataHeal, static_cast<float>(Heal));
	EffectSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataShield, static_cast<float>(ShieldGain));
	EffectSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataEnergy, static_cast<float>(EnergyDelta));
	EffectSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataFlatDamage, static_cast<float>(FlatDamage));
	AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*EffectSpec.Data.Get());
	return true;
}

//结算一次持续伤害或持续治疗
void UCleanSoftTissueBattleSkillSubsystem::ApplyDotInstance(ACleanSoftTissueUnit* TargetUnit,
	const FBattleBuffInstance& DotBuff)
{
	if (!TargetUnit || !IsUnitAlive(TargetUnit) || DotBuff.DotAmountSnapshot <= 0.0)
	{
		return;
	}
	if (DotBuff.DotKind == EBattleDotKind::Heal)
	{
		ApplyResourceChange(TargetUnit, DotBuff.DotAmountSnapshot, 0.0, 0.0, 0.0, DotBuff.GameplayEffectClass);
	}
	else
	{
		ApplyResourceChange(TargetUnit, 0.0, 0.0, 0.0, DotBuff.DotAmountSnapshot, DotBuff.GameplayEffectClass);
	}
}

//反击判定
bool UCleanSoftTissueBattleSkillSubsystem::RollCounter(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit)
{
	if (!AttackerUnit || !TargetUnit || !IsUnitAlive(TargetUnit) || !IsUnitTargetable(TargetUnit))
	{
		return false;
	}
	return RollBasisPoints(FMath::RoundToInt32(ClampBasisPoints(
		GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetCounterAttribute())
		- GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetAntiCounterAttribute()))));
}

//连击判定, 概率逐击减半
bool UCleanSoftTissueBattleSkillSubsystem::RollCombo(ACleanSoftTissueUnit* AttackerUnit,
	ACleanSoftTissueUnit* TargetUnit, double& InOutComboChanceBps)
{
	if (!AttackerUnit || !TargetUnit || !IsUnitAlive(AttackerUnit) || !IsUnitAlive(TargetUnit))
	{
		return false;
	}
	const bool bTriggered = RollBasisPoints(FMath::RoundToInt32(ClampBasisPoints(InOutComboChanceBps)));
	InOutComboChanceBps = ClampBasisPoints(InOutComboChanceBps) * 0.5;
	return bTriggered;
}

//结算攻方普攻充能
void UCleanSoftTissueBattleSkillSubsystem::ChargeAttackerEnergy(ACleanSoftTissueUnit* AttackerUnit)
{
	if (!AttackerUnit || !IsUnitAlive(AttackerUnit))
	{
		return;
	}
	const double CurrentEnergy = GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueBattleAttributeSet::GetEnergyAttribute());
	const double MaxEnergy = GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueBattleAttributeSet::GetMaxEnergyAttribute());
	const double Gain = FMath::Min(static_cast<double>(CleanSoftTissueBattleRule::NormalAttackEnergyGain),
		FMath::Max(0.0, MaxEnergy - CurrentEnergy));
	if (Gain > 0.0)
	{
		ApplyResourceChange(AttackerUnit, 0.0, 0.0, Gain, 0.0);
	}
}

//结算受击方按扣血比例充能
void UCleanSoftTissueBattleSkillSubsystem::ChargeTargetEnergy(ACleanSoftTissueUnit* TargetUnit, double HpLoss)
{
	if (!TargetUnit || !IsUnitAlive(TargetUnit) || HpLoss <= 0.0)
	{
		return;
	}
	const double MaxHp = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute());
	const double MaxEnergy = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueBattleAttributeSet::GetMaxEnergyAttribute());
	if (MaxHp <= 0.0 || MaxEnergy <= 0.0)
	{
		return;
	}
	const double Ratio = FMath::Clamp(HpLoss / MaxHp, 0.0, 1.0);
	const double RawGain = Ratio * MaxEnergy;
	const double ClampedGain = FMath::Min(RawGain, static_cast<double>(CleanSoftTissueBattleRule::MaxDamagedEnergyGain));
	if (ClampedGain > 0.0)
	{
		ApplyResourceChange(TargetUnit, 0.0, 0.0, ClampedGain, 0.0);
	}
}

//向目标单位的ASC发送GAS原生GameplayEvent, 驱动被动GA自主响应
void UCleanSoftTissueBattleSkillSubsystem::SendBattleGameplayEvent(ACleanSoftTissueUnit* TargetUnit,
	const FGameplayTag& EventTag, ACleanSoftTissueUnit* InstigatorUnit)
{
	UAbilitySystemComponent* TargetAsc = TargetUnit ? TargetUnit->GetAbilitySystemComponent() : nullptr;
	if (!TargetAsc || !EventTag.IsValid())
	{
		return;
	}
	FGameplayEventData EventPayload;
	EventPayload.EventTag = EventTag;
	EventPayload.Instigator = InstigatorUnit ? InstigatorUnit : TargetUnit;
	EventPayload.Target = TargetUnit;
	TargetAsc->HandleGameplayEvent(EventTag, &EventPayload);
}

//按缩放来源换算效果基数
double UCleanSoftTissueBattleSkillSubsystem::ResolveScaleValue(const FBattleAtomicEffectSpec& EffectSpec,
	ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit,
	UCleanSoftTissueBattleFlowComponent* FlowComponent) const
{
	switch (EffectSpec.ScaleStat)
	{
	case EBattleScaleStat::Attack:
		return GetUnitAttributeMagnitude(CasterUnit, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute());
	case EBattleScaleStat::OwnerAttack:
	{
		ACleanSoftTissueUnit* OwnerCharacter = ResolveTargetUnit(CasterUnit, FlowComponent, false, false);
		return OwnerCharacter
			? GetUnitAttributeMagnitude(OwnerCharacter, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute())
			: GetUnitAttributeMagnitude(CasterUnit, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute());
	}
	case EBattleScaleStat::TargetMaxHp:
		return GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute());
	case EBattleScaleStat::SelfMaxHp:
		return GetUnitAttributeMagnitude(CasterUnit, UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute());
	case EBattleScaleStat::Flat:
	default:
		return 1.0;
	}
}

//检查原子效果前置条件
bool UCleanSoftTissueBattleSkillSubsystem::CheckEffectCondition(const FBattleAtomicEffectSpec& EffectSpec,
	ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit) const
{
	switch (EffectSpec.Condition)
	{
	case EBattleEffectCondition::TargetHasTag:
	{
		const UAbilitySystemComponent* TargetAsc = TargetUnit ? TargetUnit->GetAbilitySystemComponent() : nullptr;
		return TargetAsc && EffectSpec.ConditionTag.IsValid() && TargetAsc->HasMatchingGameplayTag(EffectSpec.ConditionTag);
	}
	case EBattleEffectCondition::SelfHpBelowPct:
	{
		const double MaxHp = GetUnitAttributeMagnitude(CasterUnit, UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute());
		const double CurrentHp = GetUnitAttributeMagnitude(CasterUnit, UCleanSoftTissueBattleAttributeSet::GetHPAttribute());
		return MaxHp > 0.0 && (CurrentHp / MaxHp) < EffectSpec.ConditionThresholdPercent;
	}
	case EBattleEffectCondition::TargetHpBelowPct:
	{
		const double MaxHp = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute());
		const double CurrentHp = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueBattleAttributeSet::GetHPAttribute());
		return MaxHp > 0.0 && (CurrentHp / MaxHp) < EffectSpec.ConditionThresholdPercent;
	}
	case EBattleEffectCondition::None:
	default:
		return true;
	}
}

//按万分比掷点
bool UCleanSoftTissueBattleSkillSubsystem::RollBasisPoints(int32 ChanceBps) const
{
	if (ChanceBps <= 0)
	{
		return false;
	}
	if (ChanceBps >= CleanSoftTissueBattleRule::BasisPointScale)
	{
		return true;
	}
	return FMath::RandRange(0, CleanSoftTissueBattleRule::BasisPointScale - 1) < ChanceBps;
}

//播放受击动作, 无骨骼表现时静默跳过
void UCleanSoftTissueBattleSkillSubsystem::PlayHitReaction(ACleanSoftTissueUnit* TargetUnit) const
{
	if (!TargetUnit || !IsUnitAlive(TargetUnit))
	{
		return;
	}
	UCleanSoftTissueUnitVisualComponent* VisualComponent = TargetUnit->GetVisualComponent();
	if (!VisualComponent || !VisualComponent->HasLoadedSpineAsset())
	{
		return;
	}
	TargetUnit->PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot::Hit, false);
}

//结算吸血
double UCleanSoftTissueBattleSkillSubsystem::ResolveLifeSteal(ACleanSoftTissueUnit* AttackerUnit,
	ACleanSoftTissueUnit* TargetUnit, double HpLoss) const
{
	if (!AttackerUnit || !TargetUnit || HpLoss <= 0.0)
	{
		return 0.0;
	}
	const double NetRateBps = ClampBasisPoints(
		GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetLifeStealAttribute())
		- GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetAntiLifeStealAttribute()));
	if (NetRateBps <= 0.0)
	{
		return 0.0;
	}
	const double HealBonus = 1.0
		+ GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetHealBonusAttribute())
		/ CleanSoftTissueBattleRule::BasisPointScale;
	return HpLoss * (NetRateBps / CleanSoftTissueBattleRule::BasisPointScale) * FMath::Max(MinimumMultiplier, HealBonus);
}

//按击晕概率给目标施加眩晕
bool UCleanSoftTissueBattleSkillSubsystem::TryApplyStun(ACleanSoftTissueUnit* AttackerUnit,
	ACleanSoftTissueUnit* TargetUnit) const
{
	if (!AttackerUnit || !TargetUnit || !IsUnitAlive(TargetUnit))
	{
		return false;
	}
	const double StunRateBps = ClampBasisPoints(
		GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetStunAttribute())
		- GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetAntiStunAttribute()));
	if (!RollBasisPoints(FMath::RoundToInt32(StunRateBps)))
	{
		return false;
	}

	if (UCleanSoftTissueBattleBuffComponent* TargetBuffComponent = GetUnitBuffComponent(TargetUnit))
	{
		const UCleanSoftTissueBattleComponent* AttackerBattleComponent = GetUnitBattleComponent(AttackerUnit);
		FBattleBuffInstance StunBuff;
		StunBuff.BuffId = StunBuffId;
		StunBuff.SourceTeam = AttackerBattleComponent ? AttackerBattleComponent->GetBattleTeam() : EBattleTeam::Invalid;
		StunBuff.RemainingCount = StunBuffDuration;
		StunBuff.TickTiming = EBattleBuffTickTiming::OwnerAction;
		StunBuff.MaxStacks = 1;
		StunBuff.StateTag = CleanSoftTissueBattleGameplayTags::BattleStateStunned;
		StunBuff.RefreshPolicy = EBattleBuffRefreshPolicy::RefreshDuration;
		return TargetBuffComponent->ApplyBuff(StunBuff);
	}
	return false;
}
