#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleHealShieldGE.h"

#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"

namespace
{
	//构造一条由SetByCaller标签驱动的即时修饰器
	FGameplayModifierInfo MakeSetByCallerModifier(const FGameplayAttribute& Attribute, const FGameplayTag& DataTag)
	{
		FSetByCallerFloat SetByCallerFloat;
		SetByCallerFloat.DataTag = DataTag;

		FGameplayModifierInfo ModifierInfo;
		ModifierInfo.Attribute = Attribute;
		ModifierInfo.ModifierOp = EGameplayModOp::AddBase;
		ModifierInfo.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCallerFloat);
		return ModifierInfo;
	}
}

//*******************************************************************生命周期*******************************************************************//
//构造治疗，护盾与能量三条SetByCaller修饰器
UCleanSoftTissueBattleHealShieldGE::UCleanSoftTissueBattleHealShieldGE()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(MakeSetByCallerModifier(
		UCleanSoftTissueBattleAttributeSet::GetIncomingHealAttribute(),
		CleanSoftTissueBattleGameplayTags::DataHeal));
	Modifiers.Add(MakeSetByCallerModifier(
		UCleanSoftTissueBattleAttributeSet::GetShieldAttribute(),
		CleanSoftTissueBattleGameplayTags::DataShield));
	Modifiers.Add(MakeSetByCallerModifier(
		UCleanSoftTissueBattleAttributeSet::GetEnergyAttribute(),
		CleanSoftTissueBattleGameplayTags::DataEnergy));
	Modifiers.Add(MakeSetByCallerModifier(
		UCleanSoftTissueBattleAttributeSet::GetIncomingDamageAttribute(),
		CleanSoftTissueBattleGameplayTags::DataFlatDamage));
}
//*******************************************************************生命周期*******************************************************************//
