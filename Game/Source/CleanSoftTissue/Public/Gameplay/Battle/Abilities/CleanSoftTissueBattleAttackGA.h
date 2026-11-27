#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "CleanSoftTissueBattleAttackGA.generated.h"

//双方战斗单位共用的普通攻击技能, 阵营差异由实例标签表达
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleAttackGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleAttackGA();

	//校验对手并通过现有DamageGE执行一次普通攻击
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:

	UPROPERTY(EditDefaultsOnly, Category = "Battle") float DamageMultiplier = 1.0f; //普通攻击伤害倍率
};
