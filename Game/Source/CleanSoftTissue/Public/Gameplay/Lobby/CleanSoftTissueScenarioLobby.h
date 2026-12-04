#pragma once

#include "CoreMinimal.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "CleanSoftTissueScenarioLobby.generated.h"

//主大厅玩法场景：负责自动游客登录并展示轻联网四大玩法入口
UCLASS(Blueprintable)
class CLEANSOFTTISSUE_API ACleanSoftTissueScenarioLobby : public ACleanSoftTissueScenarioBase
{
	GENERATED_BODY()

public:

	//生命周期
	virtual void OnEnter() override; //进入主大厅并触发自动游客登录
	virtual void OnExit(const FString& AbortedReason) override; //退出主大厅并隐藏界面
	//生命周期
};
