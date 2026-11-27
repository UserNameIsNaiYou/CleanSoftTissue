#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueGameMode.generated.h"

class ACleanSoftTissueScenarioBase;

//GameMode基类
UCLASS(Blueprintable)
class CLEANSOFTTISSUE_API ACleanSoftTissueGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	ACleanSoftTissueGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	//游戏玩法
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CleanSoftTissue|Scenario")
	TMap<FGameplayTag, TSubclassOf<ACleanSoftTissueScenarioBase>> ScenarioClassTable;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CleanSoftTissue|Scenario")
	FGameplayTag StartupScenarioTag;
	//游戏玩法

private:

	//初始化游戏玩法
	void InitializeScenarios();
};
