#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "CleanSoftTissueBattleDamageGE.generated.h"

//瞬时伤害GE，由DamageExec计算伤害并写入目标的IncomingDamage入口
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleDamageGE : public UGameplayEffect
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueBattleDamageGE(); //构造
	//生命周期
};
