#pragma once

#include "CoreMinimal.h"
#include "Base/Core/Unit/Character/CleanSoftTissueCharacter.h"
#include "CleanSoftTissueFriendlyCharacter.generated.h"

//跨玩法通用友方角色类：默认朝右（视觉组件默认朝向），外观骨骼由GameplayTag查总表注入，无需派生子类表达不同角色
UCLASS()
class CLEANSOFTTISSUE_API ACleanSoftTissueFriendlyCharacter : public ACleanSoftTissueCharacter
{
	GENERATED_BODY()

public:

	//生命周期
	ACleanSoftTissueFriendlyCharacter(); //构造
	//生命周期
};
