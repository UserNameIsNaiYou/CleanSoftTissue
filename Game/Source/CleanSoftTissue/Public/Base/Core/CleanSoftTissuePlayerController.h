#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CleanSoftTissuePlayerController.generated.h"

class UCleanSoftTissueGMCheatManager;

//玩家控制器
UCLASS(Blueprintable)
class CLEANSOFTTISSUE_API ACleanSoftTissuePlayerController : public APlayerController
{
	GENERATED_BODY()

public:

	//生命周期
	ACleanSoftTissuePlayerController(const FObjectInitializer& ObjectInitializer); //构造并挂载GM作弊管理器
	//生命周期

protected:

	//生命周期
	virtual void BeginPlay() override; //入场启用GM面板并切换为鼠标可见的输入模式
	//生命周期

private:

};
