using UnrealBuildTool;

public class CleanSoftTissue : ModuleRules
{
	public CleanSoftTissue(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		//模块按UE标准Public与Private分治，两侧子树镜像。UBT自动把Public根加入include路径，
		//故includes一律写相对Public根的路径，无需在此手工追加include目录：
		//#include "Base/Support/Log/CleanSoftTissueLog.h"     （机制层）
		//#include "Base/Core/CleanSoftTissueGameMode.h"       （玩法基类）
		//Lua源码在Source/CleanSoftTissue/Lua/，不参与编译，不受此约束。

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore",
			"UMG", "Slate", "SlateCore",
			"ApplicationCore", //剪贴板
			"ImageWrapper", "Json", "JsonUtilities", "Projects",
			"HTTP", "WebSockets", //轻联网HTTP请求与后续长连接推送
			"GameplayAbilities", //GAS的AttributeSet与ExecCalc与GE
			"GameplayTags",
			"GameplayTasks" //战斗回放AbilityTask的TickTask与任务生命周期
		});

		//Lua模块是dllimport形态，间接依赖不传递它的导入库，故显式直链
		//SpinePlugin放私有依赖，Spine反射类型只出现在Private实现
		PrivateDependencyModuleNames.AddRange(new string[] { "UnLua", "Lua", "ProceduralMeshComponent", "SpinePlugin" });

		//编辑器专用依赖：无头烤UI需要UMG编辑能力，资产迁移需要AssetTools，蓝图校验需要BlueprintGraph
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "UMGEditor", "AssetTools", "BlueprintGraph" });
		}
	}
}
