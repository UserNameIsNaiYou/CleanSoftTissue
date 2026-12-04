#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "CleanSoftTissueBattleHealShieldGE.generated.h"

//瞬时治疗/护盾/能量GE：三个幅值全部走SetByCaller，无任何真实秒数定时器
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleHealShieldGE : public UGameplayEffect
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueBattleHealShieldGE(); //构造
	//生命周期
};
