#include "Z_Editor/CleanSoftTissueBattleBlueprintBuilder.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"

#if WITH_EDITOR

#include "Engine/Blueprint.h"
#include "Gameplay/Battle/CleanSoftTissueScenarioBattle.h"

namespace
{
	const TCHAR* BattleBlueprintDirectories[] = {
		TEXT("/Game/Blueprints/Gameplay/Battle"),
		TEXT("/Game/Blueprints/Gameplay/Test"),
	};
	const TCHAR* BattleScenarioBlueprintName = TEXT("BP_CleanSoftTissueScenarioBattle");

	//按正式目录优先，历史Test目录其次加载战斗玩法蓝图
	UBlueprint* LoadBattleScenarioBlueprint()
	{
		for (const TCHAR* Directory : BattleBlueprintDirectories)
		{
			const FString ObjectPath = FString::Printf(TEXT("%s/%s.%s"),
				Directory, BattleScenarioBlueprintName, BattleScenarioBlueprintName);
			if (UBlueprint* Blueprint = LoadObject<UBlueprint>(nullptr, *ObjectPath))
			{
				return Blueprint;
			}
		}
		return nullptr;
	}
}

//*******************************************************************蓝图校验*******************************************************************//
//校验战斗玩法蓝图是否存在且父类正确
bool UCleanSoftTissueBattleBlueprintBuilder::ValidateBattleBlueprints()
{
	UBlueprint* ScenarioBlueprint = LoadBattleScenarioBlueprint();
	const bool bScenarioValid = ScenarioBlueprint
		&& ScenarioBlueprint->ParentClass == ACleanSoftTissueScenarioBattle::StaticClass();
	if (bScenarioValid)
	{
		print(Core, Display,
			TEXT("UCleanSoftTissueBattleBlueprintBuilder::ValidateBattleBlueprints scenario valid"));
	}
	else
	{
		print(Core, Error,
			TEXT("UCleanSoftTissueBattleBlueprintBuilder::ValidateBattleBlueprints scenario invalid"));
	}
	return bScenarioValid;
}

//兼容历史构建入口，当前仅转发到只读校验
bool UCleanSoftTissueBattleBlueprintBuilder::BuildBattleBlueprints()
{
	print(Core, Warning,
		TEXT("UCleanSoftTissueBattleBlueprintBuilder::BuildBattleBlueprints forwarding to validation"));
	return ValidateBattleBlueprints();
}

#else

//非编辑器构建不提供资产校验
bool UCleanSoftTissueBattleBlueprintBuilder::ValidateBattleBlueprints()
{
	print(Core, Error,
		TEXT("UCleanSoftTissueBattleBlueprintBuilder::ValidateBattleBlueprints editor only"));
	return false;
}

//非编辑器构建不提供历史构建入口
bool UCleanSoftTissueBattleBlueprintBuilder::BuildBattleBlueprints()
{
	return ValidateBattleBlueprints();
}

#endif
//*******************************************************************蓝图校验*******************************************************************//
