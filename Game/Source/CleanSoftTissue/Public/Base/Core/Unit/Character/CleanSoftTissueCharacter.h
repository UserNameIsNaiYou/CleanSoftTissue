#pragma once

#include "CoreMinimal.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "CleanSoftTissueCharacter.generated.h"

//跨玩法通用角色抽象基类：下分友方角色与敌方角色
UCLASS(Abstract)
class CLEANSOFTTISSUE_API ACleanSoftTissueCharacter : public ACleanSoftTissueUnit
{
	GENERATED_BODY()

public:

	//生命周期
	ACleanSoftTissueCharacter(); //构造
	//生命周期
};
