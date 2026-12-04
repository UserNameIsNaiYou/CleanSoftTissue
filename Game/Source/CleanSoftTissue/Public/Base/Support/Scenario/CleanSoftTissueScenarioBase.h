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

	//生命周期
	ACleanSoftTissueScenarioBase(); //构造
	//生命周期

	//玩法
	UCleanSoftTissueScenarioSubsystem* GetScenarioSubsystem() const; //获取玩法子系统
	virtual bool CanEnter(FString& OutBlockReason); //判断能否进入玩法
	virtual void OnEnter(); //进入玩法
	virtual void OnTick(float DeltaSeconds); //推进玩法
	virtual void OnExit(const FString& Reason); //退出玩法
	//玩法

	//设置GM命令
	virtual void SetupGMCommands(); //注册本玩法的GM命令
	//设置GM命令

	//UI
	void ShowUI(FName KeyName); //显示指定UI
	void HideUI(FName KeyName); //隐藏指定UI
	//UI
};
