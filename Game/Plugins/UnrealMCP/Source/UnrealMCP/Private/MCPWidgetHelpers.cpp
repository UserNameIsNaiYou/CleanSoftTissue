#include "MCPWidgetHelpers.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "Components/PanelWidget.h"
#include "Components/PanelSlot.h"
#include "Components/ContentWidget.h"
#include "WidgetBlueprint.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "K2Node_FunctionResult.h"
#include "UnLuaInterface.h"
#include "UObject/UObjectGlobals.h"

void UMCPWidgetHelpers::SetWidgetRoot(UWidgetTree* Tree, UWidget* Widget)
{
	if (!Tree || !Widget)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UnrealMCP] SetWidgetRoot: invalid Tree or Widget"));
		return;
	}
	Tree->RootWidget = Widget;
}

UPanelSlot* UMCPWidgetHelpers::AddChildToPanel(UPanelWidget* Parent, UWidget* Child, int32 AtIndex)
{
	if (!Parent || !Child)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UnrealMCP] AddChildToPanel: invalid Parent or Child"));
		return nullptr;
	}
	if (AtIndex >= 0)
	{
		Parent->InsertChildAt(AtIndex, Child);
		return Child->Slot;
	}
	return Parent->AddChild(Child);
}

bool UMCPWidgetHelpers::CompileWidgetBlueprint(UWidgetBlueprint* WidgetBlueprint)
{
	if (!WidgetBlueprint)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UnrealMCP] CompileWidgetBlueprint: null blueprint"));
		return false;
	}
	FCompilerResultsLog LogResults;
	LogResults.SetSourcePath(WidgetBlueprint->GetPathName());
	FKismetEditorUtilities::CompileBlueprint(WidgetBlueprint, EBlueprintCompileOptions::None, &LogResults);
	return WidgetBlueprint->Status != BS_Error;
}

UWidgetTree* UMCPWidgetHelpers::GetWidgetTree(UWidgetBlueprint* WidgetBlueprint)
{
	return WidgetBlueprint ? WidgetBlueprint->WidgetTree : nullptr;
}

void UMCPWidgetHelpers::ClearWidgetTree(UWidgetBlueprint* WidgetBlueprint)
{
	if (!WidgetBlueprint || !WidgetBlueprint->WidgetTree)
	{
		return;
	}
	UWidgetTree* Tree = WidgetBlueprint->WidgetTree;
	TArray<UWidget*> Widgets;
	Tree->GetAllWidgets(Widgets);
	Tree->RootWidget = nullptr;
	for (UWidget* W : Widgets)
	{
		if (W)
		{
			W->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors);
		}
	}
}

UWidget* UMCPWidgetHelpers::GetTreeRoot(UWidgetTree* Tree)
{
	return Tree ? Tree->RootWidget : nullptr;
}

static void DumpWidgetRecursive(UWidget* W, int32 Depth, FString& Out)
{
	if (!W)
	{
		return;
	}
	Out += FString::ChrN(Depth * 2, ' ') + W->GetName() + TEXT(" [") + W->GetClass()->GetName() + TEXT("]\n");
	if (UPanelWidget* Panel = Cast<UPanelWidget>(W))
	{
		for (int32 i = 0; i < Panel->GetChildrenCount(); ++i)
		{
			DumpWidgetRecursive(Panel->GetChildAt(i), Depth + 1, Out);
		}
	}
	else if (UContentWidget* Content = Cast<UContentWidget>(W))
	{
		if (UWidget* C = Content->GetContent())
		{
			DumpWidgetRecursive(C, Depth + 1, Out);
		}
	}
}

FString UMCPWidgetHelpers::DumpWidgetTree(UWidgetTree* Tree)
{
	FString Out;
	if (Tree)
	{
		DumpWidgetRecursive(Tree->RootWidget, 0, Out);
	}
	return Out;
}

bool UMCPWidgetHelpers::BindUnLua(UBlueprint* Blueprint, const FString& ModuleName)
{
	if (!Blueprint)
	{
		return false;
	}
	static UClass* Ifc = FindObject<UClass>(nullptr, TEXT("/Script/UnLua.UnLuaInterface"));
	if (!Ifc)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UnrealMCP] BindUnLua: UnLuaInterface not found (UnLua plugin not loaded?)"));
		return false;
	}

	UClass* Gen = Blueprint->GeneratedClass;
	if (!Gen || !Gen->ImplementsInterface(Ifc))
	{
		const bool Ok = FBlueprintEditorUtils::ImplementNewInterface(Blueprint, FTopLevelAssetPath(Ifc));
		if (!Ok)
		{
			UE_LOG(LogTemp, Warning, TEXT("[UnrealMCP] BindUnLua: ImplementNewInterface failed"));
			return false;
		}
	}

	// 设置 GetModuleName 实现图的返回值。
	// 接口实现图存在 ImplementedInterfaces[].Graphs 里（与 UnLua 工具栏 Bind 按钮一致）。
	bool bSet = false;
	for (FBPInterfaceDescription& Desc : Blueprint->ImplementedInterfaces)
	{
		if (Desc.Interface != Ifc)
		{
			continue;
		}
		for (UEdGraph* Graph : Desc.Graphs)
		{
			UE_LOG(LogTemp, Display, TEXT("[UnrealMCP] BindUnLua graph '%s'"), *Graph->GetFName().ToString());
			for (UEdGraphNode* Node : Graph->Nodes)
			{
				UE_LOG(LogTemp, Display, TEXT("[UnrealMCP]   node '%s' (%s)"), *Node->GetName(), *Node->GetClass()->GetName());
				UK2Node_FunctionResult* Result = Cast<UK2Node_FunctionResult>(Node);
				if (!Result || bSet)
				{
					continue;
				}
				for (UEdGraphPin* Pin : Result->Pins)
				{
					UE_LOG(LogTemp, Display, TEXT("[UnrealMCP]     pin '%s' dir=%d cat=%s"),
						*Pin->GetFName().ToString(), (int32)Pin->Direction, *Pin->PinType.PinCategory.ToString());
					if (!bSet && Pin->Direction == EGPD_Input && Pin->PinType.PinCategory != TEXT("exec"))
					{
						Pin->DefaultValue = ModuleName;
						bSet = true;
						UE_LOG(LogTemp, Display, TEXT("[UnrealMCP] BindUnLua: module name set on pin '%s'"), *Pin->GetFName().ToString());
					}
				}
			}
		}
	}
	if (!bSet)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UnrealMCP] BindUnLua: GetModuleName result pin not found"));
		return false;
	}

	FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::None);
	UE_LOG(LogTemp, Display, TEXT("[UnrealMCP] BindUnLua: %s -> module '%s'"), *Blueprint->GetPathName(), *ModuleName);
	return true;
}
