#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageGE.h"

#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageExec.h"

namespace CleanSoftTissueBattleEffectData
{
	const FName DamageMultiplier(TEXT("Data.DamageMul"));
}

//构造绑定普通攻击ExecCalc的瞬时伤害GE
UCleanSoftTissueBattleDamageGE::UCleanSoftTissueBattleDamageGE()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayEffectExecutionDefinition ExecutionDefinition;
	ExecutionDefinition.CalculationClass = UCleanSoftTissueBattleDamageExec::StaticClass();
	Executions.Add(ExecutionDefinition);
}
