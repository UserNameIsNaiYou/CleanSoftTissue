using UnrealBuildTool;

public class CleanSoftTissue : ModuleRules
{
	public CleanSoftTissue(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		//2026-10-25: 模块改 UE 标准 Public / Private 分治-.h 全在 Public/,.cpp 全在 Private/,
		//两侧子树镜像(Public/Base/... 与 Private/Base/...). UBT 自动把 Public/ 根加入 include 路径,
		//故 includes 一律写相对 Public 根的路径, 无需在此手工追加 include 目录:
		//#include "Base/Support/Log/CleanSoftTissueLog.h"     (机制层)
		//#include "Base/Core/CleanSoftTissueGameMode.h"       (玩法基类)
		//Lua 源码在 Source/CleanSoftTissue/Lua/(紧随 Target.cs 的目标短名), 不参与编译, 不受此约束.

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore",
			"UMG", "Slate", "SlateCore",
			"ApplicationCore", //剪贴板(FPlatformApplicationMisc::ClipboardCopy, 日志复制用)
			"ImageWrapper", "Json", "JsonUtilities", "Projects",
			"GameplayAbilities", //GAS: AttributeSet/ExecCalc/GE(战斗底座, 方案文档 2.0)
			"GameplayTags",
			"GameplayTasks", //战斗回放 AbilityTask 的 TickTask 与任务生命周期
			//2026-11-27: UCleanSoftTissueUnitVisualComponent 以私有 UFUNCTION 直接承接 Spine 动态委托,
			//Public 头因此出现 UTrackEntry* 反射签名, UHT 要求该类型属于公共依赖, 故由 Private 上移至此
			"SpinePlugin"
		});

		//2026-10-13: Lua 逻辑全量迁回 C++, UnLua 直链依赖移除
		//2026-10-25: 方向反转(W 拍板)-UI 交互逻辑归 WBP 的 Lua 绑定模块, UISubsystem 只留框架层;
		//项目代码重新直链 UnLua(UISubsystem 的 C++→Lua 事件桥需要 LuaCore.h 的 PushFunction/CallFunction).
		//"Lua" 显式直链: Lua 模块是 dllimport 形态(LUA_BUILD_AS_DLL), 间接依赖不传递它的导入库,
		//缺了会 LNK2019 __imp_lua_push* -UISubsystem 桥里直接用 lua_push*/luaL_unref C API.
		PrivateDependencyModuleNames.AddRange(new string[] { "UnLua", "Lua", "ProceduralMeshComponent" });

		//2026-10-15: 无头烤 UI commandlet 需要 UMG 蓝图编辑能力(仅编辑器构建)
		//2026-11-06: Test->Battle 资产迁移 commandlet 需要 AssetTools.RenameAssets 维护重定向器
		//2026-11-07: 战斗蓝图构建器需要 K2 节点(Event/CallFunction/Branch), 来自 BlueprintGraph
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "UMGEditor", "AssetTools", "BlueprintGraph" });
		}
	}
}
