#pragma once

#include "CoreMinimal.h"
#include "Base/Core/Unit/Character/CleanSoftTissueCharacter.h"
#include "CleanSoftTissueEnemyCharacter.generated.h"

//跨玩法通用敌方角色类：默认朝左（写入视觉组件的默认朝向），所有怪物共用此类并由GameplayTag查总表注入不同Spine骨骼
UCLASS()
class CLEANSOFTTISSUE_API ACleanSoftTissueEnemyCharacter : public ACleanSoftTissueCharacter
{
	GENERATED_BODY()

public:

	//生命周期
	ACleanSoftTissueEnemyCharacter(); //构造
	//生命周期
};
