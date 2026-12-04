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

	//生命周期
	ACleanSoftTissueGameMode(); //构造
	virtual void BeginPlay() override; //入场按配置表注册全部玩法并进入启动玩法
	virtual void Tick(float DeltaSeconds) override; //推进当前玩法实例的每帧逻辑
	//生命周期

	//游戏玩法
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CleanSoftTissue|Scenario") TMap<FGameplayTag, TSubclassOf<ACleanSoftTissueScenarioBase>> ScenarioClassTable = {}; //玩法标签到玩法类
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CleanSoftTissue|Scenario") FGameplayTag StartupScenarioTag = FGameplayTag(); //启动时进入的玩法标签
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CleanSoftTissue|Scenario") bool bPreferLobbyOnStartup = true; //优先从主大厅进入（保留演武测试注册）
	//游戏玩法

private:

	//初始化游戏玩法
	void InitializeScenarios(); //把配置表中的玩法注册进玩法子系统
	//初始化游戏玩法
};
