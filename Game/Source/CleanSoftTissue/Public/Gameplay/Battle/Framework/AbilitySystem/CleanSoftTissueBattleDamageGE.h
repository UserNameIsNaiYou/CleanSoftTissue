#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "CleanSoftTissueBattleDamageGE.generated.h"

//普通攻击GE的SetByCaller输入契约
namespace CleanSoftTissueBattleEffectData
{
	extern const FName DamageMultiplier; //普通攻击伤害倍率
}

//普通攻击瞬时伤害GE
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleDamageGE : public UGameplayEffect
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleDamageGE();
};
