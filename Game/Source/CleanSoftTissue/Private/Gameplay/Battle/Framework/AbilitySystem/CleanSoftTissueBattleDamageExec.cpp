#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageExec.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageGE.h"

float UCleanSoftTissueBattleDamageExec::DamageConstantK = 61500.0f;

//普通攻击需要捕获的属性定义
struct FBattleDamageCapture
{
	DECLARE_ATTRIBUTE_CAPTUREDEF(Attack);
	DECLARE_ATTRIBUTE_CAPTUREDEF(Defense);
	DECLARE_ATTRIBUTE_CAPTUREDEF(FinalDamageBonus);
	DECLARE_ATTRIBUTE_CAPTUREDEF(FinalDamageReduction);
	DECLARE_ATTRIBUTE_CAPTUREDEF(IncomingDamage);

	//绑定攻击方与受击方属性来源
	FBattleDamageCapture()
	{
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueBattleAttributeSet, Attack, Source, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueBattleAttributeSet, Defense, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueBattleAttributeSet, FinalDamageBonus, Source, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueBattleAttributeSet, FinalDamageReduction, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCleanSoftTissueBattleAttributeSet, IncomingDamage, Target, false);
	}
};

//获取进程内共享的普通攻击属性捕获定义
static const FBattleDamageCapture& GetBattleDamageCapture()
{
	static const FBattleDamageCapture Capture;
	return Capture;
}

//登记普通攻击计算所需属性
UCleanSoftTissueBattleDamageExec::UCleanSoftTissueBattleDamageExec()
{
	const FBattleDamageCapture& Capture = GetBattleDamageCapture();
	RelevantAttributesToCapture.Add(Capture.AttackDef);
	RelevantAttributesToCapture.Add(Capture.DefenseDef);
	RelevantAttributesToCapture.Add(Capture.FinalDamageBonusDef);
	RelevantAttributesToCapture.Add(Capture.FinalDamageReductionDef);
	RelevantAttributesToCapture.Add(Capture.IncomingDamageDef);
}

//按攻击, 防御, 倍率与最终增减伤计算普通攻击伤害
void UCleanSoftTissueBattleDamageExec::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FGameplayEffectSpec& EffectSpec = ExecutionParams.GetOwningSpec();
	FAggregatorEvaluateParameters EvaluateParameters;
	EvaluateParameters.SourceTags = EffectSpec.CapturedSourceTags.GetAggregatedTags();
	EvaluateParameters.TargetTags = EffectSpec.CapturedTargetTags.GetAggregatedTags();

	const FBattleDamageCapture& Capture = GetBattleDamageCapture();
	auto EvaluateAttribute = [&ExecutionParams, &EvaluateParameters](
		const FGameplayEffectAttributeCaptureDefinition& Definition) -> float
	{
		float Value = 0.0f;
		ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(Definition, EvaluateParameters, Value);
		return Value;
	};

	const float Attack = EvaluateAttribute(Capture.AttackDef);
	const float Defense = EvaluateAttribute(Capture.DefenseDef);
	const float FinalBonus = EvaluateAttribute(Capture.FinalDamageBonusDef);
	const float FinalReduction = EvaluateAttribute(Capture.FinalDamageReductionDef);
	const float DamageMultiplier = FMath::Max(0.01f,
		EffectSpec.GetSetByCallerMagnitude(CleanSoftTissueBattleEffectData::DamageMultiplier, false, 1.0f));

	float Damage = Attack * DamageMultiplier * (DamageConstantK / (DamageConstantK + FMath::Max(0.0f, Defense)));
	Damage *= FMath::Max(0.0f, 1.0f + FinalBonus / 10000.0f);
	Damage *= FMath::Max(0.0f, 1.0f - FinalReduction / 10000.0f);

	const int32 FinalDamage = FMath::Max(1, FMath::FloorToInt32(Damage));
	OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
		Capture.IncomingDamageProperty, EGameplayModOp::Override, static_cast<float>(FinalDamage)));
	print_dev(Battle, Display,
		TEXT("UCleanSoftTissueBattleDamageExec::Execute_Implementation damage=%d attack=%.0f defense=%.0f"),
		FinalDamage, Attack, Defense);
}
