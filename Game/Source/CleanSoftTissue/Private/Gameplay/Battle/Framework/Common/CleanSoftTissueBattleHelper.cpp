#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"

#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/DataTable.h"
#include "GameplayEffect.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleBuffStatGE.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageGE.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleHealShieldGE.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"
#include "Gameplay/Battle/Framework/Visual/CleanSoftTissueBattleEffectActor.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"
#include "UObject/UObjectHash.h"

namespace
{
	constexpr int32 StunBuffId = 8101; //眩晕Buff固定主键（与DT_Trick灵宠延长眩晕共用同一主键）
	constexpr int32 StunBuffDuration = 1; //眩晕持续一次出手
	constexpr double MinimumMultiplier = 0.1; //乘区下限，防止负向叠乘出现负值
	const TCHAR* FallbackTrickTablePath = TEXT("/Game/Data/DT_Trick.DT_Trick"); //无Flow时的兜底招式表路径
	const TCHAR* FallbackOccultismTablePath = TEXT("/Game/Data/DT_Occultism.DT_Occultism"); //无Flow时的兜底秘术表路径

	//按特效Tag或兼容ID生成战斗特效
	void SpawnSkillEffect(ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& EffectTag, int32 LegacyEffectId)
	{
		if (EffectTag.IsValid())
		{
			ACleanSoftTissueBattleEffectActor::SpawnBattleEffectByTag(CasterUnit, EffectTag,
				CasterUnit, TargetUnit, FlowComponent);
		}
		else if (LegacyEffectId > 0)
		{
			ACleanSoftTissueBattleEffectActor::SpawnBattleEffectById(CasterUnit, LegacyEffectId,
				CasterUnit, TargetUnit, FlowComponent);
		}
	}

	//把万分比结果钳制在合法区间
	double ClampBasisPoints(double Value)
	{
		return FMath::Clamp(Value, 0.0, static_cast<double>(CleanSoftTissueBattleRule::BasisPointScale));
	}

	//按万分比掷点
	bool RollBasisPoints(int32 ChanceBps)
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

	//获取单位挂载的战斗组件
	UCleanSoftTissueBattleComponent* GetUnitBattleComponent(const ACleanSoftTissueUnit* Unit)
	{
		return Unit ? Unit->FindComponentByClass<UCleanSoftTissueBattleComponent>() : nullptr;
	}

	//把Battle.Stat标签统一映射为UnitAttributeSet中的FGameplayAttribute
	FGameplayAttribute ResolveAttributeByStatTag(const FGameplayTag& StatTag)
	{
		using namespace CleanSoftTissueBattleGameplayTags;
		if (!StatTag.IsValid())
		{
			return FGameplayAttribute();
		}

		struct FStatTagAttributePair
		{
			const FNativeGameplayTag* NativeTag;
			FGameplayAttribute (*Getter)();
		};
		static const FStatTagAttributePair MappingTable[] = {
			{ &StatAttack, &UCleanSoftTissueUnitAttributeSet::GetAttackAttribute },
			{ &StatDefense, &UCleanSoftTissueUnitAttributeSet::GetDefenseAttribute },
			{ &StatMaxHP, &UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute },
			{ &StatSpeed, &UCleanSoftTissueUnitAttributeSet::GetSpeedAttribute },
			{ &StatCrit, &UCleanSoftTissueUnitAttributeSet::GetCritAttribute },
			{ &StatCombo, &UCleanSoftTissueUnitAttributeSet::GetComboAttribute },
			{ &StatDodge, &UCleanSoftTissueUnitAttributeSet::GetDodgeAttribute },
			{ &StatCounter, &UCleanSoftTissueUnitAttributeSet::GetCounterAttribute },
			{ &StatStun, &UCleanSoftTissueUnitAttributeSet::GetStunAttribute },
			{ &StatLifeSteal, &UCleanSoftTissueUnitAttributeSet::GetLifeStealAttribute },
			{ &StatAntiCrit, &UCleanSoftTissueUnitAttributeSet::GetAntiCritAttribute },
			{ &StatAntiCombo, &UCleanSoftTissueUnitAttributeSet::GetAntiComboAttribute },
			{ &StatAntiDodge, &UCleanSoftTissueUnitAttributeSet::GetAntiDodgeAttribute },
			{ &StatAntiCounter, &UCleanSoftTissueUnitAttributeSet::GetAntiCounterAttribute },
			{ &StatAntiStun, &UCleanSoftTissueUnitAttributeSet::GetAntiStunAttribute },
			{ &StatAntiLifeSteal, &UCleanSoftTissueUnitAttributeSet::GetAntiLifeStealAttribute },
			{ &StatCritDamageBonus, &UCleanSoftTissueUnitAttributeSet::GetCritDamageBonusAttribute },
			{ &StatCritDamageReduction, &UCleanSoftTissueUnitAttributeSet::GetCritDamageReductionAttribute },
			{ &StatFinalDamageBonus, &UCleanSoftTissueUnitAttributeSet::GetFinalDamageBonusAttribute },
			{ &StatFinalDamageReduction, &UCleanSoftTissueUnitAttributeSet::GetFinalDamageReductionAttribute },
			{ &StatPetDamageBonus, &UCleanSoftTissueUnitAttributeSet::GetPetDamageBonusAttribute },
			{ &StatPetDamageReduction, &UCleanSoftTissueUnitAttributeSet::GetPetDamageReductionAttribute },
			{ &StatHealBonus, &UCleanSoftTissueUnitAttributeSet::GetHealBonusAttribute },
		};

		for (const FStatTagAttributePair& Pair : MappingTable)
		{
			if (Pair.NativeTag && Pair.NativeTag->GetTag() == StatTag)
			{
				return (*Pair.Getter)();
			}
		}
		return FGameplayAttribute();
	}

	//把配置表的Buff清算时机枚举映射为ASC回合推进PhaseTag
	FGameplayTag ResolveTickPhaseTag(EBattleBuffTickTiming TickTiming)
	{
		return TickTiming == EBattleBuffTickTiming::OwnerAction
			? CleanSoftTissueBattleGameplayTags::BattleTickOwnerAction
			: CleanSoftTissueBattleGameplayTags::BattleTickRoundStart;
	}

	//向目标单位战斗组件派发一次战斗表现反馈
	void EmitBattleCue(ACleanSoftTissueUnit* TargetUnit, const FGameplayTag& CueTag,
		float RawMagnitude, const FGameplayTagContainer& SourceFlags = FGameplayTagContainer())
	{
		if (!TargetUnit || !CueTag.IsValid())
		{
			return;
		}
		if (UCleanSoftTissueBattleComponent* TargetBattleComponent = GetUnitBattleComponent(TargetUnit))
		{
			TargetBattleComponent->EmitBattleFeedback(CueTag, RawMagnitude, SourceFlags);
		}
	}

	//构造DoT每回合触发的即时伤害或治疗Spec
	FGameplayEffectSpecHandle BuildDotPeriodicSpecHandle(ACleanSoftTissueUnit* CasterUnit,
		UCleanSoftTissueAbilitySystemComponent* TargetAsc, EBattleDotKind DotKind, double DotAmount,
		TSubclassOf<UGameplayEffect> CustomResourceGEClass)
	{
		if (!TargetAsc || DotAmount <= 0.0)
		{
			return FGameplayEffectSpecHandle();
		}

		TSubclassOf<UGameplayEffect> ResolvedClass = CustomResourceGEClass
			? CustomResourceGEClass : TSubclassOf<UGameplayEffect>(UCleanSoftTissueBattleHealShieldGE::StaticClass());
		FGameplayEffectContextHandle EffectContext = TargetAsc->MakeEffectContext();
		EffectContext.AddSourceObject(CasterUnit ? CasterUnit : TargetAsc->GetOwner());
		const FGameplayEffectSpecHandle PeriodicSpec = TargetAsc->MakeOutgoingSpec(ResolvedClass, 1.0f, EffectContext);
		if (!PeriodicSpec.Data.IsValid())
		{
			return FGameplayEffectSpecHandle();
		}

		if (DotKind == EBattleDotKind::Heal)
		{
			PeriodicSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataHeal, static_cast<float>(DotAmount));
		}
		else
		{
			PeriodicSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataFlatDamage, static_cast<float>(DotAmount));
		}
		return PeriodicSpec;
	}

	//统一把原子效果或Lua脚本传入的Buff/控制/DoT落地到目标战斗组件的回合跟踪栈上
	bool ApplyTurnEffectFromSpec(ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit,
		const FBattleAtomicEffectSpec& EffectSpec, double ScaledDotAmount)
	{
		using namespace CleanSoftTissueBattleGameplayTags;
		UCleanSoftTissueAbilitySystemComponent* TargetAsc =
			TargetUnit ? TargetUnit->GetUnitAbilitySystemComponent() : nullptr;
		UCleanSoftTissueBattleComponent* TargetBattleComponent =
			TargetUnit ? TargetUnit->FindComponentByClass<UCleanSoftTissueBattleComponent>() : nullptr;
		if (!TargetAsc || !TargetBattleComponent || !TargetAsc->GetSet<UCleanSoftTissueBattleAttributeSet>())
		{
			return false;
		}

		const int32 EffectiveBuffId = EffectSpec.BuffId != 0
			? EffectSpec.BuffId : FMath::Max(1, static_cast<int32>(EffectSpec.EffectType));
		const int32 MaxStacks = FMath::Max(1, EffectSpec.MaxStacks);
		const FGameplayAttribute StatAttribute = (EffectSpec.EffectType == EBattleAtomicEffectType::ApplyStatBuff)
			? ResolveAttributeByStatTag(EffectSpec.StatTag) : FGameplayAttribute();

		UGameplayEffect* BuffEffect = nullptr;
		if (EffectSpec.GameplayEffectClass
			&& EffectSpec.EffectType != EBattleAtomicEffectType::ApplyDot
			&& EffectSpec.GameplayEffectClass != UCleanSoftTissueBattleBuffStatGE::StaticClass())
		{
			BuffEffect = EffectSpec.GameplayEffectClass->GetDefaultObject<UGameplayEffect>();
		}
		if (!BuffEffect)
		{
			BuffEffect = UCleanSoftTissueBattleBuffStatGE::GetOrCreateBuffEffect(
				EffectiveBuffId, StatAttribute, EffectSpec.StateTag, MaxStacks);
		}
		if (!BuffEffect)
		{
			return false;
		}

		FGameplayEffectContextHandle EffectContext = TargetAsc->MakeEffectContext();
		EffectContext.AddSourceObject(CasterUnit ? CasterUnit : TargetUnit);
		//必须用Runtime缓存的BuffEffect实例直接构造Spec，避免GetClass()->GetDefaultObject（）丢失动态Modifier与Stacking配置
		const FGameplayEffectSpecHandle BuffSpecHandle(new FGameplayEffectSpec(BuffEffect, EffectContext, 1.0f));
		if (!BuffSpecHandle.Data.IsValid())
		{
			return false;
		}

		if (StatAttribute.IsValid())
		{
			const double BaseStatValue = static_cast<double>(TargetAsc->GetNumericAttributeBase(StatAttribute));
			const double SingleStackMagnitude = EffectSpec.ModifierOp == EBattleModifierOp::AddFlat
				? EffectSpec.Magnitude
				: BaseStatValue * EffectSpec.Magnitude / CleanSoftTissueBattleRule::BasisPointScale;
			BuffSpecHandle.Data->SetSetByCallerMagnitude(DataBuffMagnitude, static_cast<float>(SingleStackMagnitude));
		}

		FTurnBasedEffectSpecOptions Options;
		Options.TickPhaseTag = ResolveTickPhaseTag(EffectSpec.TickTiming);
		Options.DurationTurns = (EffectSpec.Duration <= 0 || EffectSpec.Duration >= 999) ? 0 : EffectSpec.Duration;
		Options.bIgnoreIfPresent = (EffectSpec.RefreshPolicy == EBattleBuffRefreshPolicy::IgnoreIfPresent);
		Options.bExtendDurationIfPresent = EffectSpec.bExtendDurationIfPresent;
		Options.bRefreshDuration = !Options.bIgnoreIfPresent && !Options.bExtendDurationIfPresent;

		if (EffectSpec.EffectType == EBattleAtomicEffectType::ApplyDot && ScaledDotAmount > 0.0)
		{
			Options.PeriodicEffectSpecHandle = BuildDotPeriodicSpecHandle(
				CasterUnit, TargetAsc, EffectSpec.DotKind, ScaledDotAmount, EffectSpec.GameplayEffectClass);
			Options.PeriodicCueTag = (EffectSpec.DotKind == EBattleDotKind::Heal)
				? GameplayCueBattleHeal : GameplayCueBattleDamage;
			Options.PeriodicCueSourceTags.AddTag(CueFlagDot);
			Options.PeriodicCueDeltaAttributes.Add(UCleanSoftTissueBattleAttributeSet::GetHPAttribute());
			if (EffectSpec.DotKind != EBattleDotKind::Heal)
			{
				Options.PeriodicCueDeltaAttributes.Add(UCleanSoftTissueBattleAttributeSet::GetShieldAttribute());
			}
		}

		const FActiveGameplayEffectHandle AppliedHandle =
			TargetBattleComponent->ApplyOrRefreshTurnGameplayEffect(BuffSpecHandle, Options);
		if (AppliedHandle.IsValid() && EffectSpec.StateTag == BattleStateStunned)
		{
			EmitBattleCue(TargetUnit, GameplayCueBattleStun, 0.0f);
		}
		return AppliedHandle.IsValid();
	}

	//按类别或标签族推导默认GA匹配标签
	FGameplayTag ResolveDefaultBaseCategoryTag(const FGameplayTag& SkillTag, const FSkillConfigRow* SkillRow)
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

	//播放受击动作，无骨骼表现时静默跳过
	void PlayHitReaction(ACleanSoftTissueUnit* TargetUnit)
	{
		if (!TargetUnit || !CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit))
		{
			return;
		}
		UCleanSoftTissueUnitVisualComponent* VisualComponent = TargetUnit->GetVisualComponent();
		if (!VisualComponent || !VisualComponent->HasLoadedSpineAsset())
		{
			return;
		}
		VisualComponent->PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot::Hit, false);
	}

	//结算吸血
	double ResolveLifeSteal(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit, double HpLoss)
	{
		if (!AttackerUnit || !TargetUnit || HpLoss <= 0.0)
		{
			return 0.0;
		}
		const double NetRateBps = ClampBasisPoints(
			CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetLifeStealAttribute())
			- CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetAntiLifeStealAttribute()));
		if (NetRateBps <= 0.0)
		{
			return 0.0;
		}
		const double HealBonus = 1.0
			+ CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetHealBonusAttribute())
			/ CleanSoftTissueBattleRule::BasisPointScale;
		return HpLoss * (NetRateBps / CleanSoftTissueBattleRule::BasisPointScale) * FMath::Max(MinimumMultiplier, HealBonus);
	}

	//按击晕概率通过ASC向目标施加回合制眩晕状态
	bool TryApplyStun(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit)
	{
		if (!AttackerUnit || !TargetUnit || !CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit))
		{
			return false;
		}
		const double StunRateBps = ClampBasisPoints(
			CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetStunAttribute())
			- CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetAntiStunAttribute()));
		if (!RollBasisPoints(FMath::RoundToInt32(StunRateBps)))
		{
			return false;
		}

		FBattleAtomicEffectSpec StunSpec;
		StunSpec.EffectType = EBattleAtomicEffectType::ApplyControl;
		StunSpec.BuffId = StunBuffId;
		StunSpec.StateTag = CleanSoftTissueBattleGameplayTags::BattleStateStunned;
		StunSpec.Duration = StunBuffDuration;
		StunSpec.TickTiming = EBattleBuffTickTiming::OwnerAction;
		StunSpec.MaxStacks = 1;
		StunSpec.RefreshPolicy = EBattleBuffRefreshPolicy::RefreshDuration;
		return ApplyTurnEffectFromSpec(AttackerUnit, TargetUnit, StunSpec, 0.0);
	}

	//按缩放来源换算效果基数
	double ResolveScaleValue(const FBattleAtomicEffectSpec& EffectSpec, ACleanSoftTissueUnit* CasterUnit,
		ACleanSoftTissueUnit* TargetUnit, UCleanSoftTissueBattleFlowComponent* FlowComponent)
	{
		using namespace CleanSoftTissueBattleHelper;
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
	bool CheckEffectCondition(const FBattleAtomicEffectSpec& EffectSpec, ACleanSoftTissueUnit* CasterUnit,
		ACleanSoftTissueUnit* TargetUnit)
	{
		using namespace CleanSoftTissueBattleHelper;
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

	//执行单条原子效果
	void ExecuteAtomicEffect(ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* PrimaryTargetUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent, const FBattleAtomicEffectSpec& EffectSpec)
	{
		using namespace CleanSoftTissueBattleGameplayTags;
		using namespace CleanSoftTissueBattleHelper;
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
		const bool bIsPetCaster = CasterBattleComponent && IsPetUnitTag(CasterBattleComponent->GetUnitTag());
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
			if (EffectSpec.bIndirectDamage)
			{
				ApplyIndirectDamage(CasterUnit, AffectedUnit, ScaledAmount);
				break;
			}
			const FBattleHitResolution Resolution = ResolveHitByTag(CasterUnit, AffectedUnit, FlowComponent,
				FGameplayTag(), EffectiveMultiplierBps, EffectSpec.bCanCrit, EffectSpec.bIgnoreDodge,
				EffectSpec.bIsPetDamage, OwnerAttackBase, EffectSpec.GameplayEffectClass,
				FGameplayTagContainer(), EffectSpec.bIndirectDamage,
				CasterBattleComponent ? CasterBattleComponent->GetSkillDamageScale() : 1.0);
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
			const double DotSnapshot = EffectSpec.EffectType == EBattleAtomicEffectType::ApplyDot
				? ScaledAmount : 0.0;
			ApplyTurnEffectFromSpec(CasterUnit, AffectedUnit, EffectSpec, DotSnapshot);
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
}

namespace CleanSoftTissueBattleHelper
{
//*******************************************************************配置解析*******************************************************************//
	//按SkillTag查找配置行（优先通过Flow持有的DT_Trick/DT_Occultism查找，兜底默认路径）
	const FSkillConfigRow* FindSkillRowByTag(const UCleanSoftTissueBattleFlowComponent* FlowComponent,
		const FGameplayTag& SkillTag)
	{
		if (!SkillTag.IsValid())
		{
			return nullptr;
		}
		if (FlowComponent)
		{
			return FlowComponent->FindSkillRowByTag(SkillTag);
		}

		auto LookupFallbackTable = [&SkillTag](const TCHAR* TablePath) -> const FSkillConfigRow*
		{
			const UDataTable* FallbackTable = LoadObject<UDataTable>(nullptr, TablePath);
			if (!FallbackTable || !FallbackTable->RowStruct)
			{
				return nullptr;
			}
			const FName RowKey = SkillTag.GetTagName();
			if (FallbackTable->RowStruct->IsChildOf(FTrickConfigRow::StaticStruct()))
			{
				if (const FTrickConfigRow* FoundRow = FallbackTable->FindRow<FTrickConfigRow>(
					RowKey, TEXT("CleanSoftTissueBattleHelper::FindSkillRowByTag"), false))
				{
					return FoundRow;
				}
			}
			else if (FallbackTable->RowStruct->IsChildOf(FOccultismConfigRow::StaticStruct()))
			{
				if (const FOccultismConfigRow* FoundRow = FallbackTable->FindRow<FOccultismConfigRow>(
					RowKey, TEXT("CleanSoftTissueBattleHelper::FindSkillRowByTag"), false))
				{
					return FoundRow;
				}
			}
			else if (FallbackTable->RowStruct->IsChildOf(FSkillConfigRow::StaticStruct()))
			{
				if (const FSkillConfigRow* FoundRow = FallbackTable->FindRow<FSkillConfigRow>(
					RowKey, TEXT("CleanSoftTissueBattleHelper::FindSkillRowByTag"), false))
				{
					return FoundRow;
				}
			}
			for (const TPair<FName, uint8*>& RowEntry : FallbackTable->GetRowMap())
			{
				const FSkillConfigRow* CandidateRow = reinterpret_cast<const FSkillConfigRow*>(RowEntry.Value);
				if (CandidateRow && CandidateRow->SkillTag == SkillTag)
				{
					return CandidateRow;
				}
			}
			return nullptr;
		};

		if (const FSkillConfigRow* TrickRow = LookupFallbackTable(FallbackTrickTablePath))
		{
			return TrickRow;
		}
		return LookupFallbackTable(FallbackOccultismTablePath);
	}

	//按技能表或默认GA继承树解析SkillTag对应的GA子类
	TSubclassOf<UCleanSoftTissueBattleGA> ResolveAbilityClassForSkill(
		const UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& SkillTag)
	{
		if (!SkillTag.IsValid())
		{
			return nullptr;
		}

		const FSkillConfigRow* SkillRow = FindSkillRowByTag(FlowComponent, SkillTag);
		const FGameplayTag DefaultBaseTag = ResolveDefaultBaseCategoryTag(SkillTag, SkillRow);
		if (!DefaultBaseTag.IsValid())
		{
			return nullptr;
		}

		//通过类继承树匹配默认GA子类，保持Framework层对Abilities层零编译依赖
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
//*******************************************************************配置解析*******************************************************************//


//*******************************************************************单位查询*******************************************************************//
	//通过宿主ASC读取指定属性的当前生效值
	double GetUnitAttributeMagnitude(const ACleanSoftTissueUnit* Unit, const FGameplayAttribute& Attribute)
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
	bool IsUnitAlive(const ACleanSoftTissueUnit* Unit)
	{
		return GetUnitAttributeMagnitude(Unit, UCleanSoftTissueBattleAttributeSet::GetHPAttribute()) > 0.0;
	}

	//判断战斗单位是否可被敌方单体技能选中（灵宠不可选中）
	bool IsUnitTargetable(const ACleanSoftTissueUnit* Unit)
	{
		const UCleanSoftTissueBattleComponent* BattleComponent = GetUnitBattleComponent(Unit);
		if (!BattleComponent)
		{
			return false;
		}
		return !CleanSoftTissueBattleGameplayTags::IsPetUnitTag(BattleComponent->GetUnitTag());
	}

	//通过BattleFlowComponent按单位身份标签解析目标单位
	ACleanSoftTissueUnit* ResolveTargetUnit(const ACleanSoftTissueUnit* CasterUnit,
		const UCleanSoftTissueBattleFlowComponent* FlowComponent, bool bAffectEnemySide, bool bPreferPet)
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

		//主角给自己施加增益/治疗时直接返回自身
		if (!bAffectEnemySide && !bPreferPet
			&& !CleanSoftTissueBattleGameplayTags::IsPetUnitTag(CasterComponent->GetUnitTag()))
		{
			return const_cast<ACleanSoftTissueUnit*>(CasterUnit);
		}

		//敌方寻靶严格取最前排存活单位，实现前排对撞
		if (bAffectEnemySide)
		{
			if (ACleanSoftTissueUnit* FrontUnit = FlowComponent->GetFrontAliveUnit(TargetTeam))
			{
				return FrontUnit;
			}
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
//*******************************************************************单位查询*******************************************************************//


//*******************************************************************命中结算*******************************************************************//
	//按SkillTag执行一次单段命中判定，落地伤害GE，吸血，击晕，GameplayCue与GAS战斗事件
	FBattleHitResolution ResolveHitByTag(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& SkillTag,
		double DamageMultiplierBps, bool bCanCrit, bool bIgnoreDodge, bool bIsPetDamage,
		double SourceAttackOverride, TSubclassOf<UGameplayEffect> DamageEffectClass,
		const FGameplayTagContainer& ExtraCueFlags, bool bIndirect, double SkillDamageScale)
	{
		using namespace CleanSoftTissueBattleGameplayTags;
		FBattleHitResolution Resolution;
		if (!AttackerUnit || !TargetUnit || !IsUnitAlive(AttackerUnit) || !IsUnitAlive(TargetUnit)
			|| !IsUnitTargetable(TargetUnit))
		{
			return Resolution;
		}

		UCleanSoftTissueAbilitySystemComponent* SourceAsc = AttackerUnit->GetUnitAbilitySystemComponent();
		UCleanSoftTissueAbilitySystemComponent* TargetAsc = TargetUnit->GetUnitAbilitySystemComponent();
		if (!SourceAsc || !TargetAsc)
		{
			return Resolution;
		}

		//暴击优先于闪避：暴击成立时必定命中，未暴击才进入闪避判定
		Resolution.bCrit = bCanCrit && RollBasisPoints(FMath::RoundToInt32(ClampBasisPoints(
			GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetCritAttribute())
			- GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetAntiCritAttribute()))));
		if (!Resolution.bCrit && !bIgnoreDodge)
		{
			Resolution.bDodged = RollBasisPoints(FMath::RoundToInt32(ClampBasisPoints(
				GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetDodgeAttribute())
				- GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetAntiDodgeAttribute()))));
		}

		const FSkillConfigRow* SkillRow = SkillTag.IsValid() ? FindSkillRowByTag(FlowComponent, SkillTag) : nullptr;
		if (SkillRow)
		{
			SpawnSkillEffect(AttackerUnit, TargetUnit, FlowComponent, SkillRow->ProjectileEffectTag, SkillRow->ProjectileEffectID);
		}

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
				print(Battle, Error, TEXT("CleanSoftTissueBattleHelper::ResolveHitByTag damage spec creation failed"));
				return Resolution;
			}

			//招式星级只放大招式自身倍率，不改面板攻击，也不影响普攻
			const double StarScaledBps = DamageMultiplierBps * FMath::Max(0.0, SkillDamageScale);
			DamageSpec.Data->SetSetByCallerMagnitude(DataDamageMultiplier, static_cast<float>(FMath::Max(1.0, StarScaledBps)));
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

		if (Resolution.bHit)
		{
			if (SkillRow)
			{
				SpawnSkillEffect(AttackerUnit, TargetUnit, FlowComponent, SkillRow->HitEffectTag, SkillRow->HitEffectID);
			}
			PlayHitReaction(TargetUnit);
		}

		if (Resolution.HpLoss > 0.0 && IsUnitAlive(AttackerUnit) && !bIndirect)
		{
			Resolution.Heal = ResolveLifeSteal(AttackerUnit, TargetUnit, Resolution.HpLoss);
			if (Resolution.Heal > 0.0)
			{
				ApplyResourceChange(AttackerUnit, Resolution.Heal, 0.0, 0.0, 0.0);
			}
		}

		if (Resolution.bHit && IsUnitAlive(TargetUnit))
		{
			Resolution.bStunned = TryApplyStun(AttackerUnit, TargetUnit);
		}

		if (Resolution.bHit)
		{
			SendBattleGameplayEvent(AttackerUnit, Resolution.bCrit ? EventOnCrit : EventOnHit, TargetUnit);
			if (!bIndirect)
			{
				SendBattleGameplayEvent(TargetUnit, EventOnDamaged, AttackerUnit);
			}

			if (FlowComponent)
			{
				FlowComponent->RecordDamage(AttackerUnit, TargetUnit, Resolution.Damage);

				//表现档位由招式分类推导：普攻0档，大招2档，其余1档，暴击至少2档
				int32 PresentationTier = 1;
				if (const FSkillConfigRow* PresentationRow = FlowComponent->FindSkillRowByTag(SkillTag))
				{
					if (PresentationRow->Category == EBattleSkillCategory::NormalAttack)
					{
						PresentationTier = 0;
					}
					else if (PresentationRow->Category == EBattleSkillCategory::ActiveUlt)
					{
						PresentationTier = 2;
					}
				}
				if (Resolution.bCrit)
				{
					PresentationTier = FMath::Max(PresentationTier, 2);
				}

				//间接伤害只出闪白不出震屏，避免双方反伤时刷屏
				FlowComponent->PlaySkillPresentation(AttackerUnit, TargetUnit,
					bIndirect ? FMath::Min(PresentationTier, 0) : PresentationTier, Resolution.Damage);
			}
			FGameplayTagContainer CueFlags = ExtraCueFlags;
			if (IsCounterTag(SkillTag))
			{
				CueFlags.AddTag(CueFlagCounter);
			}
			if (bIsPetDamage)
			{
				CueFlags.AddTag(CueFlagPet);
			}
			if (Resolution.bCrit)
			{
				CueFlags.AddTag(CueFlagCrit);
			}
			EmitBattleCue(TargetUnit, GameplayCueBattleDamage,
				static_cast<float>(Resolution.Damage), CueFlags);
		}
		else if (Resolution.bDodged)
		{
			SendBattleGameplayEvent(TargetUnit, EventOnDodge, AttackerUnit);
			EmitBattleCue(TargetUnit, GameplayCueBattleDodge, 0.0f, ExtraCueFlags);
		}

		//目标被本次命中打死后记录致命一击来源并广播击杀事件
		if (Resolution.HpLoss > 0.0 && !IsUnitAlive(TargetUnit))
		{
			const FString LethalSkillName = SkillRow && !SkillRow->DisplayName.IsEmpty()
				? SkillRow->DisplayName : SkillTag.ToString();
			if (FlowComponent)
			{
				FlowComponent->RecordLethalBlow(AttackerUnit, TargetUnit, LethalSkillName);
			}
			SendBattleGameplayEvent(AttackerUnit, EventOnKill, TargetUnit);
		}
		return Resolution;
	}
//*******************************************************************命中结算*******************************************************************//


//*******************************************************************效果施加*******************************************************************//
	//按SkillTag执行一次主动或被动技能的全部原子效果
	void ExecuteSkillByTag(ACleanSoftTissueUnit* CasterUnit, UCleanSoftTissueBattleFlowComponent* FlowComponent,
		const FGameplayTag& SkillTag)
	{
		if (!CasterUnit || !IsUnitAlive(CasterUnit))
		{
			return;
		}

		const FSkillConfigRow* SkillRow = SkillTag.IsValid() ? FindSkillRowByTag(FlowComponent, SkillTag) : nullptr;
		ACleanSoftTissueUnit* PrimaryTargetUnit = ResolveTargetUnit(CasterUnit, FlowComponent, true, false);
		const UCleanSoftTissueBattleComponent* CasterBattleComponent = GetUnitBattleComponent(CasterUnit);
		const bool bIsPetCaster = CasterBattleComponent && CasterBattleComponent->IsCompanionUnit();

		double OwnerAttackBase = 0.0;
		if (bIsPetCaster && CasterBattleComponent)
		{
			ACleanSoftTissueUnit* OwnerCharacter = FlowComponent
				? FlowComponent->GetHeroUnit(CasterBattleComponent->GetBattleTeam()) : nullptr;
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

		if (SkillRow->CastEffectTag.IsValid() || SkillRow->CastEffectID > 0)
		{
			SpawnSkillEffect(CasterUnit, PrimaryTargetUnit, FlowComponent, SkillRow->CastEffectTag, SkillRow->CastEffectID);
		}

		if (SkillRow->AtomicEffects.Num() == 0)
		{
			const FBattleHitResolution Resolution = ResolveHitByTag(CasterUnit, PrimaryTargetUnit, FlowComponent,
				SkillRow->SkillTag, SkillRow->DamageMultiplierBps, true, false, bIsPetCaster, OwnerAttackBase, nullptr,
				FGameplayTagContainer(), false,
				CasterBattleComponent ? CasterBattleComponent->GetSkillDamageScale() : 1.0);
			if (Resolution.HpLoss > 0.0)
			{
				ChargeTargetEnergy(PrimaryTargetUnit, Resolution.HpLoss);
			}
			return;
		}

		//按TargetCount从最前排向后取多个敌人，实现群攻与多目标效果
		TArray<ACleanSoftTissueUnit*> AffectedUnits;
		if (SkillRow->TargetCount > 1 && FlowComponent && CasterBattleComponent)
		{
			TArray<ACleanSoftTissueUnit*> Candidates;
			FlowComponent->GetAliveUnits(GetOppositeFaction(CasterBattleComponent->GetBattleTeam()), Candidates);
			for (ACleanSoftTissueUnit* Candidate : Candidates)
			{
				if (AffectedUnits.Num() >= SkillRow->TargetCount)
				{
					break;
				}
				AffectedUnits.Add(Candidate);
			}
		}
		if (AffectedUnits.IsEmpty() && PrimaryTargetUnit)
		{
			AffectedUnits.Add(PrimaryTargetUnit);
		}

		for (const FBattleAtomicEffectSpec& EffectSpec : SkillRow->AtomicEffects)
		{
			for (ACleanSoftTissueUnit* AffectedUnit : AffectedUnits)
			{
				ExecuteAtomicEffect(CasterUnit, AffectedUnit, FlowComponent, EffectSpec);
			}
		}

		if (!SkillRow->SummonConfigID.IsNone() && FlowComponent && CasterBattleComponent)
		{
			FlowComponent->SummonUnitByConfigID(CasterBattleComponent->GetBattleTeam(),
				SkillRow->SummonConfigID, SkillRow->SummonInsertPosition);
		}
	}

	//施加带Indirect标记的间接伤害，不触发受击事件与吸血，供秘法反制使用
	double ApplyIndirectDamage(ACleanSoftTissueUnit* SourceUnit, ACleanSoftTissueUnit* TargetUnit, double Damage)
	{
		using namespace CleanSoftTissueBattleGameplayTags;
		if (!SourceUnit || !TargetUnit || Damage <= 0.0 || !IsUnitAlive(TargetUnit))
		{
			return 0.0;
		}

		UCleanSoftTissueAbilitySystemComponent* TargetAsc = TargetUnit->GetUnitAbilitySystemComponent();
		if (!TargetAsc || !TargetAsc->GetSet<UCleanSoftTissueBattleAttributeSet>())
		{
			return 0.0;
		}

		FGameplayEffectContextHandle EffectContext = TargetAsc->MakeEffectContext();
		EffectContext.AddSourceObject(SourceUnit);
		const FGameplayEffectSpecHandle EffectSpec = TargetAsc->MakeOutgoingSpec(
			UCleanSoftTissueBattleHealShieldGE::StaticClass(), 1.0f, EffectContext);
		if (!EffectSpec.Data.IsValid())
		{
			return 0.0;
		}

		EffectSpec.Data->AddDynamicAssetTag(DamageIndirect);
		EffectSpec.Data->SetSetByCallerMagnitude(DataFlatDamage, static_cast<float>(Damage));

		const double HpBefore = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueBattleAttributeSet::GetHPAttribute());
		const double ShieldBefore = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueBattleAttributeSet::GetShieldAttribute());
		TargetAsc->ApplyGameplayEffectSpecToSelf(*EffectSpec.Data.Get());
		const double HpAfter = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueBattleAttributeSet::GetHPAttribute());
		const double ShieldAfter = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueBattleAttributeSet::GetShieldAttribute());

		const double ResolvedDamage = FMath::Max(0.0, (HpBefore - HpAfter) + (ShieldBefore - ShieldAfter));
		if (ResolvedDamage > 0.0)
		{
			if (const UCleanSoftTissueBattleComponent* TargetBattleComponent = GetUnitBattleComponent(TargetUnit))
			{
				if (UCleanSoftTissueBattleFlowComponent* FlowComponent = TargetBattleComponent->GetBattleFlowComponent())
				{
					FlowComponent->RecordDamage(SourceUnit, TargetUnit, ResolvedDamage);
				}
			}
			EmitBattleCue(TargetUnit, GameplayCueBattleDamage, static_cast<float>(ResolvedDamage), FGameplayTagContainer(DamageIndirect));
		}
		return ResolvedDamage;
	}

	//按治疗，护盾，能量与固定伤害一次性构造并施加资源GE
	bool ApplyResourceChange(ACleanSoftTissueUnit* TargetUnit, double Heal, double ShieldGain, double EnergyDelta,
		double FlatDamage, TSubclassOf<UGameplayEffect> ResourceEffectClass)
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
			print(Battle, Error, TEXT("CleanSoftTissueBattleHelper::ApplyResourceChange effect spec creation failed"));
			return false;
		}

		EffectSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataHeal, static_cast<float>(Heal));
		EffectSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataShield, static_cast<float>(ShieldGain));
		EffectSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataEnergy, static_cast<float>(EnergyDelta));
		EffectSpec.Data->SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataFlatDamage, static_cast<float>(FlatDamage));
		AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*EffectSpec.Data.Get());

		if (Heal > 0.0)
		{
			EmitBattleCue(TargetUnit, CleanSoftTissueBattleGameplayTags::GameplayCueBattleHeal,
				static_cast<float>(Heal));
		}
		if (ShieldGain > 0.0)
		{
			EmitBattleCue(TargetUnit, CleanSoftTissueBattleGameplayTags::GameplayCueBattleShield,
				static_cast<float>(ShieldGain));
		}
		if (FlatDamage > 0.0)
		{
			EmitBattleCue(TargetUnit, CleanSoftTissueBattleGameplayTags::GameplayCueBattleDamage,
				static_cast<float>(FlatDamage));
		}
		return true;
	}

	//向目标单位施加按施法者攻击力锁定的回合制持续伤害
	bool ApplyTurnDotByMultiplier(ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* TargetUnit,
		int32 BuffId, const FGameplayTag& StateTag, double AttackMultiplierBps, int32 DurationRounds, int32 MaxStacks)
	{
		if (!CasterUnit || !TargetUnit || !IsUnitAlive(TargetUnit) || AttackMultiplierBps <= 0.0)
		{
			return false;
		}

		const double CasterAttack = GetUnitAttributeMagnitude(CasterUnit, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute());
		const double DotAmount = CasterAttack * AttackMultiplierBps / CleanSoftTissueBattleRule::BasisPointScale;
		if (DotAmount <= 0.0)
		{
			return false;
		}

		FBattleAtomicEffectSpec DotSpec;
		DotSpec.EffectType = EBattleAtomicEffectType::ApplyDot;
		DotSpec.BuffId = BuffId;
		DotSpec.StateTag = StateTag;
		DotSpec.Duration = FMath::Max(1, DurationRounds);
		DotSpec.TickTiming = EBattleBuffTickTiming::RoundStart;
		DotSpec.MaxStacks = FMath::Max(1, MaxStacks);
		DotSpec.RefreshPolicy = EBattleBuffRefreshPolicy::StackAndRefresh;
		DotSpec.DotKind = EBattleDotKind::Damage;
		return ApplyTurnEffectFromSpec(CasterUnit, TargetUnit, DotSpec, DotAmount);
	}
//*******************************************************************效果施加*******************************************************************//


//*******************************************************************概率判定*******************************************************************//
	//反击判定
	bool RollCounter(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit)
	{
		if (!AttackerUnit || !TargetUnit || !IsUnitAlive(TargetUnit) || !IsUnitTargetable(TargetUnit))
		{
			return false;
		}
		return RollBasisPoints(FMath::RoundToInt32(ClampBasisPoints(
			GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetCounterAttribute())
			- GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetAntiCounterAttribute()))));
	}

	//连击判定，概率逐击减半
	bool RollCombo(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit, double& InOutComboChanceBps)
	{
		if (!AttackerUnit || !TargetUnit || !IsUnitAlive(AttackerUnit) || !IsUnitAlive(TargetUnit))
		{
			return false;
		}
		const bool bTriggered = RollBasisPoints(FMath::RoundToInt32(ClampBasisPoints(InOutComboChanceBps)));
		InOutComboChanceBps = ClampBasisPoints(InOutComboChanceBps) * 0.5;
		return bTriggered;
	}
//*******************************************************************概率判定*******************************************************************//


//*******************************************************************充能与事件*******************************************************************//
	//结算攻方普攻充能
	void ChargeAttackerEnergy(ACleanSoftTissueUnit* AttackerUnit)
	{
		if (!AttackerUnit || !IsUnitAlive(AttackerUnit))
		{
			return;
		}
		const double CurrentEnergy = GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueBattleAttributeSet::GetEnergyAttribute());
		const double MaxEnergy = GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueBattleAttributeSet::GetMaxEnergyAttribute());
		const double EnergyRegen = GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetEnergyRegenAttribute());
		const double Gain = FMath::Min(static_cast<double>(CleanSoftTissueBattleRule::NormalAttackEnergyGain) * (1.0 + EnergyRegen / CleanSoftTissueBattleRule::BasisPointScale),
			FMath::Max(0.0, MaxEnergy - CurrentEnergy));
		if (Gain > 0.0)
		{
			ApplyResourceChange(AttackerUnit, 0.0, 0.0, Gain, 0.0);
		}
	}

	//结算受击方按扣血比例充能
	void ChargeTargetEnergy(ACleanSoftTissueUnit* TargetUnit, double HpLoss)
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
		const double EnergyRegen = GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetEnergyRegenAttribute());
		const double RawGain = Ratio * MaxEnergy * (1.0 + EnergyRegen / CleanSoftTissueBattleRule::BasisPointScale);
		const double ClampedGain = FMath::Min(RawGain, static_cast<double>(CleanSoftTissueBattleRule::MaxDamagedEnergyGain));
		if (ClampedGain > 0.0)
		{
			ApplyResourceChange(TargetUnit, 0.0, 0.0, ClampedGain, 0.0);
		}
	}

	//向目标单位的ASC发送GAS原生GameplayEvent，驱动被动GA自主响应
	void SendBattleGameplayEvent(ACleanSoftTissueUnit* TargetUnit, const FGameplayTag& EventTag,
		ACleanSoftTissueUnit* InstigatorUnit)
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
//*******************************************************************充能与事件*******************************************************************//
}
