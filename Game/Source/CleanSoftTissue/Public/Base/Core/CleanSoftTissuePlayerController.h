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

	ACleanSoftTissuePlayerController(const FObjectInitializer& ObjectInitializer);

	
protected:

	virtual void BeginPlay() override;

private:

};
