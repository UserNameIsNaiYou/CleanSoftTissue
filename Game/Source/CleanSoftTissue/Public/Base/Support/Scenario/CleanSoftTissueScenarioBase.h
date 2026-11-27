#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CleanSoftTissueScenarioBase.generated.h"

class UCleanSoftTissueScenarioSubsystem;

//玩法基类
UCLASS(Abstract, BlueprintType)
class CLEANSOFTTISSUE_API ACleanSoftTissueScenarioBase : public AActor
{
	GENERATED_BODY()

public:

	//构造
	ACleanSoftTissueScenarioBase();

	//玩法
	UCleanSoftTissueScenarioSubsystem* GetScenarioSubsystem() const;
	virtual bool CanEnter(FString& OutBlockReason);
	virtual void OnEnter();
	virtual void OnTick(float DeltaSeconds);
	virtual void OnExit(const FString& Reason);
	//玩法

	//设置GM命令
	virtual void SetupGMCommands();
	//设置GM命令
	
	//UI
	void ShowUI(FName KeyName);
	void HideUI(FName KeyName);
	//UI
	
protected:


private:
	
};
