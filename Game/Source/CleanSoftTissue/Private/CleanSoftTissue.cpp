#include "CleanSoftTissue.h"
#include "Modules/ModuleManager.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"

namespace
{
	//模块加载即打一条启动日志
	struct FCleanSoftTissueModuleStartupLog
	{
		FCleanSoftTissueModuleStartupLog()
		{
			print(Core, Display, TEXT("CleanSoftTissue::ModuleStartup primary game module loaded"));
		}
	};

	static FCleanSoftTissueModuleStartupLog GModuleStartupLog;
}

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, CleanSoftTissue, "CleanSoftTissue");
