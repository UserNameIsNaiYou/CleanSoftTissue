#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageGE.h"

#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleDamageExec.h"

//*******************************************************************生命周期*******************************************************************//
//构造绑定伤害计算器的瞬时GE
UCleanSoftTissueBattleDamageGE::UCleanSoftTissueBattleDamageGE()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayEffectExecutionDefinition ExecutionDefinition;
	ExecutionDefinition.CalculationClass = UCleanSoftTissueBattleDamageExec::StaticClass();
	Executions.Add(ExecutionDefinition);
}
//*******************************************************************生命周期*******************************************************************//
