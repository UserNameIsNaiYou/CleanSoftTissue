#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MCPWidgetHelpers.generated.h"

class UWidgetTree;
class UWidget;
class UPanelWidget;
class UPanelSlot;
class UWidgetBlueprint;

/**
 * Python 侧 UMG 构建辅助函数。
 * UE5.8 中 UWidgetTree::RootWidget 是 Instanced 属性，不暴露给 Python，
 * 因此由 C++ 提供设根/加子控件/编译三个入口。
 */
UCLASS()
class UNREALMCP_API UMCPWidgetHelpers : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 设置 WidgetTree 的根控件 */
	UFUNCTION(BlueprintCallable, Category = "UnrealMCP|Widget")
	static void SetWidgetRoot(UWidgetTree* Tree, UWidget* Widget);

	/** 向面板控件添加子控件，返回槽位（实际类型为各面板的 Slot 子类） */
	UFUNCTION(BlueprintCallable, Category = "UnrealMCP|Widget")
	static UPanelSlot* AddChildToPanel(UPanelWidget* Parent, UWidget* Child, int32 AtIndex = -1);

	/** 编译 WidgetBlueprint（保存前调用） */
	UFUNCTION(BlueprintCallable, Category = "UnrealMCP|Widget")
	static bool CompileWidgetBlueprint(UWidgetBlueprint* WidgetBlueprint);

	/** 拿 WidgetBlueprint 的 WidgetTree（Python 侧 load_object 子对象路径不可靠） */
	UFUNCTION(BlueprintCallable, Category = "UnrealMCP|Widget")
	static UWidgetTree* GetWidgetTree(UWidgetBlueprint* WidgetBlueprint);

	/** 清空 WidgetTree（所有控件移入 transient 包由 GC 回收） */
	UFUNCTION(BlueprintCallable, Category = "UnrealMCP|Widget")
	static void ClearWidgetTree(UWidgetBlueprint* WidgetBlueprint);

	/** 拿 WidgetTree 的根控件 */
	UFUNCTION(BlueprintCallable, Category = "UnrealMCP|Widget")
	static UWidget* GetTreeRoot(UWidgetTree* Tree);

	/** 输出 WidgetTree 结构（缩进文本，用于日志） */
	UFUNCTION(BlueprintCallable, Category = "UnrealMCP|Widget")
	static FString DumpWidgetTree(UWidgetTree* Tree);

	/**
	 * 把 WidgetBlueprint 绑定到 Lua 模块（实现 UnLuaInterface 并设 GetModuleName 返回值）。
	 * @param ModuleName 相对 Content/Script 的模块名，如 "WBP_BattleMain" → Content/Script/WBP_BattleMain.lua
	 */
	UFUNCTION(BlueprintCallable, Category = "UnrealMCP|Widget")
	static bool BindUnLua(UBlueprint* Blueprint, const FString& ModuleName);
};
