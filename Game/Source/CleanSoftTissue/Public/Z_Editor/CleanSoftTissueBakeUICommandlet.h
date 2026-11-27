#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CleanSoftTissueBakeUICommandlet.generated.h"

//无头烤UI命令: 按2560x1440 Plan D青岚Bento规范重建WBP_BattleHUD与WBP_GM控件树
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBakeUICommandlet : public UCommandlet
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBakeUICommandlet();

	//执行无头烤制并保存全部目标WBP资产
	virtual int32 Main(const FString& Params) override;
};
