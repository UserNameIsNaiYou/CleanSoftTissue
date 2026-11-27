#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CleanSoftTissueAssetSetupCommandlet.generated.h"

//无头资产配置 commandlet: 把"玩法配置开放到蓝图"落到核心资产上, 并重建 UIList.
//替代手工在编辑器里点: GameMode 蓝图玩法表/启动标签/PC 类, PlayerController 蓝图 UIListPath,
//UIList DataTable 六个权威行(MainMenu/picker/grow/prep/hud/GM).
//用法: UnrealEditor-Cmd.exe <uproject> -run=CleanSoftTissueAssetSetup -unattended -nosplash -nullrhi
//2026-10-30: 编辑器专用实现(依赖 UnrealEd), Game/Server target 走非编辑器占位分支.
UCLASS()
class UCleanSoftTissueAssetSetupCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:

	UCleanSoftTissueAssetSetupCommandlet();
	virtual int32 Main(const FString& Params) override;
};
