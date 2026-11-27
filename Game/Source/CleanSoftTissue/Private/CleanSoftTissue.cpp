#include "CleanSoftTissue.h"
#include "Modules/ModuleManager.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"

//============================================================
//模块入口文件.
//UE 启动时会加载每个模块, 这个文件的作用就是告诉引擎:
//"CleanSoftTissue 这个游戏模块从这里开始". 没有别的实际逻辑.
//游戏日志统一走 Support/CleanSoftTissueLog.h)
//(类别声明在该头文件, 定义在对应 .cpp; Lua 入口是同文件的 UCleanSoftTissueLogLibrary)
//============================================================

namespace
{
	//模块加载即打一条启动日志: 日志类别已就绪(游戏模块在引擎初始化之后加载).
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
