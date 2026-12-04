#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageExec.h"

#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"

float UCleanSoftTissueBattleDamageExec::DamageConstantK = 61500.0f;

//伤害计算需要捕获的属性定义
struct FBattleDamageCapture
{
	DECLARE_ATTRIBUTE_CAPTUREDEF(Attack);
	DECLARE_ATTRIBUTE_CAPTUREDEF(Defense);
	DECLARE_ATTRIBUTE_CAPTUREDEF(CritDamageBonus);
	DECLARE_ATTRIBUTE_CAPTUREDEF(CritDamageReduction);
	DECLARE_ATTRIBUTE_CAPTUREDEF(FinalDamageBonus);
	DECLARE_ATTRIBUTE_CAPTUREDEF(FinalDamageReduction);
	DECLARE_ATTRIBUTE_CAPTUREDEF(PetDamageBonus);
	DECLARE_ATTRIBUTE_CAPTUREDEF(PetDamageReduction);
	DECLARE_ATTRIBUTE_CAPTUREDEF(IncomingDamage);

	//绑定攻击方与受击方属性来源：面板读Base层UnitAttributeSet，输出写Battle层IncomingDamage
	FBattleDamageCapture()
	{
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueUnitAttributeSet, Attack, Source, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueUnitAttributeSet, Defense, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueUnitAttributeSet, CritDamageBonus, Source, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueUnitAttributeSet, CritDamageReduction, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueUnitAttributeSet, FinalDamageBonus, Source, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueUnitAttributeSet, FinalDamageReduction, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueUnitAttributeSet, PetDamageBonus, Source, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueUnitAttributeSet, PetDamageReduction, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueBattleAttributeSet, IncomingDamage, Target, false);
	}
};

//获取进程内共享的伤害属性捕获定义
static const FBattleDamageCapture& GetBattleDamageCapture()
{
	static const FBattleDamageCapture Capture;
	return Capture;
}

//*******************************************************************伤害计算*******************************************************************//
//登记伤害计算所需属性
UCleanSoftTissueBattleDamageExec::UCleanSoftTissueBattleDamageExec()
{
	const FBattleDamageCapture& Capture = GetBattleDamageCapture();
	RelevantAttributesToCapture.Add(Capture.AttackDef);
	RelevantAttributesToCapture.Add(Capture.DefenseDef);
	RelevantAttributesToCapture.Add(Capture.CritDamageBonusDef);
	RelevantAttributesToCapture.Add(Capture.CritDamageReductionDef);
	RelevantAttributesToCapture.Add(Capture.FinalDamageBonusDef);
	RelevantAttributesToCapture.Add(Capture.FinalDamageReductionDef);
	RelevantAttributesToCapture.Add(Capture.PetDamageBonusDef);
	RelevantAttributesToCapture.Add(Capture.PetDamageReductionDef);
	RelevantAttributesToCapture.Add(Capture.IncomingDamageDef);
}

//按攻击，防御，暴击，最终增减伤与灵兽乘区计算单段伤害
void UCleanSoftTissueBattleDamageExec::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	using namespace CleanSoftTissueBattleGameplayTags;

	const FGameplayEffectSpec& EffectSpec = ExecutionParams.GetOwningSpec();
	FAggregatorEvaluateParameters EvaluateParameters;
	EvaluateParameters.SourceTags = EffectSpec.CapturedSourceTags.GetAggregatedTags();
	EvaluateParameters.TargetTags = EffectSpec.CapturedTargetTags.GetAggregatedTags();

	const FBattleDamageCapture& Capture = GetBattleDamageCapture();
	auto EvaluateAttribute = [&ExecutionParams, &EvaluateParameters](
		const FGameplayEffectAttributeCaptureDefinition& Definition) -> double
	{
		float Value = 0.0f;
		ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(Definition, EvaluateParameters, Value);
		return static_cast<double>(Value);
	};

	//灵宠技能以主人当前攻击为基数，由调用方通过SetByCaller显式覆盖，避免只吃入战快照
	const double AttackOverride = static_cast<double>(
		EffectSpec.GetSetByCallerMagnitude(DataAttackOverride, false, 0.0f));
	const double Attack = AttackOverride > 0.0 ? AttackOverride : EvaluateAttribute(Capture.AttackDef);
	const double Defense = EvaluateAttribute(Capture.DefenseDef);
	const double DamageMultiplierBps = static_cast<double>(FMath::Max(1.0f,
		EffectSpec.GetSetByCallerMagnitude(DataDamageMultiplier, false, 10000.0f)));
	const bool bCrit = EffectSpec.GetSetByCallerMagnitude(DataCritFlag, false, 0.0f) > 0.5f;
	const bool bPetDamage = EffectSpec.GetSetByCallerMagnitude(DataPetFlag, false, 0.0f) > 0.5f;

	//基础乘法防御公式，平滑低攻高防区间的伤害曲线
	double Damage = Attack * (DamageMultiplierBps / CleanSoftTissueBattleRule::BasisPointScale)
		* (DamageConstantK / (DamageConstantK + FMath::Max(0.0, Defense)));

	//暴击乘区，下限为1倍避免暴伤减免把暴击打成负收益
	if (bCrit)
	{
		const double CritMultiplierBps = FMath::Max(10000.0,
			CleanSoftTissueBattleRule::BaseCritDamageBps
			+ EvaluateAttribute(Capture.CritDamageBonusDef) - EvaluateAttribute(Capture.CritDamageReductionDef));
		Damage *= CritMultiplierBps / CleanSoftTissueBattleRule::BasisPointScale;
	}

	//最终增减伤乘区
	Damage *= FMath::Max(0.1, 1.0 + EvaluateAttribute(Capture.FinalDamageBonusDef) / CleanSoftTissueBattleRule::BasisPointScale);
	Damage *= FMath::Max(0.1, 1.0 - EvaluateAttribute(Capture.FinalDamageReductionDef) / CleanSoftTissueBattleRule::BasisPointScale);

	//灵兽乘区只对灵宠来源的伤害生效
	if (bPetDamage)
	{
		const double PetMultiplierBps = EvaluateAttribute(Capture.PetDamageBonusDef)
			- EvaluateAttribute(Capture.PetDamageReductionDef);
		Damage *= FMath::Max(0.1, 1.0 + PetMultiplierBps / CleanSoftTissueBattleRule::BasisPointScale);
	}

	const int32 FinalDamage = FMath::Max(1, FMath::FloorToInt32(Damage));
	OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
		Capture.IncomingDamageProperty, EGameplayModOp::Override, static_cast<float>(FinalDamage)));
	print_dev(Battle, Display,
		TEXT("UCleanSoftTissueBattleDamageExec::Execute_Implementation damage=%d attack=%.0f defense=%.0f crit=%d pet=%d"),
		FinalDamage, Attack, Defense, bCrit ? 1 : 0, bPetDamage ? 1 : 0);
}
//*******************************************************************伤害计算*******************************************************************//
