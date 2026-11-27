#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"
#include "CleanSoftTissueBattleDamageExec.generated.h"

//普通攻击伤害计算器, 输出目标IncomingDamage
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleDamageExec : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleDamageExec();

	//按攻击, 防御, 倍率与最终增减伤计算普通攻击伤害
	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;

	static float DamageConstantK; //防御减伤公式常量
};
