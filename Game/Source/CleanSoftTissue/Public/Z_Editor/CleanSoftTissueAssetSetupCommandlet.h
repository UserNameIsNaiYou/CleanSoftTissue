#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CleanSoftTissueAssetSetupCommandlet.generated.h"

//无头资产配置commandlet：把"玩法配置开放到蓝图"落到核心资产上，并重建UIList.
//替代手工在编辑器里点：GameMode蓝图玩法表/启动标签/PC类，PlayerController蓝图UIListPath,
//UIList DataTable六个权威行（MainMenu/picker/grow/prep/hud/GM）.
//用法：UnrealEditor-Cmd.exe <uproject> -run=CleanSoftTissueAssetSetup -unattended -nosplash -nullrhi
//编辑器专用实现（依赖UnrealEd），Game与Server target走非编辑器占位分支。
UCLASS()
class UCleanSoftTissueAssetSetupCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueAssetSetupCommandlet(); //构造
	virtual int32 Main(const FString& Params) override; //执行无头资产配置
	//生命周期
};
