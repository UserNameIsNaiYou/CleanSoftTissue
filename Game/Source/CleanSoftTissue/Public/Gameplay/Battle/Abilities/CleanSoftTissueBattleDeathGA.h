#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "CleanSoftTissueBattleDeathGA.generated.h"

//双方战斗单位共用的死亡技能, 判定对面获胜并回传终局
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleDeathGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleDeathGA();

	//校验死亡后先结束自身, 再回传终局结果
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};
