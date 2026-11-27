#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueScenarioTypes.generated.h"

//玩法记录
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueScenarioTimeRecord
{
	GENERATED_BODY()

	//哪个玩法
	UPROPERTY(BlueprintReadOnly, Category = "CleanSoftTissue|Scenario")
	FGameplayTag ScenarioTag;

	//进入时刻
	UPROPERTY(BlueprintReadOnly, Category = "CleanSoftTissue|Scenario")
	double EnterTimeSeconds = 0.0;

	//退出时刻
	UPROPERTY(BlueprintReadOnly, Category = "CleanSoftTissue|Scenario")
	double ExitTimeSeconds = 0.0;
};
