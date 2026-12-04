#include "Base/Support/UI/CleanSoftTissueUISubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/Paths.h"

namespace
{
	//加载控件类
	UClass* LoadWbpClass(const FString& Path)
	{
		if (Path.IsEmpty()) return nullptr; //表里没填路径就直接返回nullptr

		FString ClassPath = Path;
		if (!ClassPath.Contains(TEXT("."))) //补对象名后缀
		{
			ClassPath += TEXT(".") + FPaths::GetBaseFilename(ClassPath);
		}
		if (!ClassPath.EndsWith(TEXT("_C"))) //补_C后缀
		{
			ClassPath += TEXT("_C");
		}
		return StaticLoadClass(UUserWidget::StaticClass(), nullptr, *ClassPath); //同步加载
	}
}

//*******************************************************************增删改查*******************************************************************//
//外部获取+使用UI子系统
void UCleanSoftTissueUISubsystem::ShowUI(FName KeyName)
{
	const FUIListRow* Row = FindUIListRow(KeyName);//查表
	if (!Row)
	{
		print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::ShowUI row not found in UIList, key=%s"),*KeyName.ToString());
		return;
	}

	UUserWidget* Inst = GetWidget(KeyName); //重复ShowUI时的健壮性处理
	const bool bCreated = (Inst == nullptr);
	if (!Inst)
	{
		Inst = CreateView(KeyName); //没有创建过就直接创建
	}
	if (!Inst)
	{
		print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::ShowUI create view failed, key=%s"),*KeyName.ToString());
		return; //判空
	}

	//统一加入CurrentEnabledUI
	FCurrentEnabledUI& View = CurrentEnabledUI.FindOrAdd(KeyName);
	View.Widget = Inst;
	View.ZOrder = Row->ZOrder;

	//显示UI
	if (!Inst->IsInViewport())
	{
		Inst->AddToViewport(Row->ZOrder);
	}
	else
	{
		Inst->RemoveFromParent(); //马上AddToViewport，不会GC
		Inst->AddToViewport(Row->ZOrder);
	}

	//日志
	if (bCreated)
	{
		print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::ShowUI created key=%s zorder=%d class=%s"),*KeyName.ToString(), Row->ZOrder, *Inst->GetClass()->GetName());
	}
}

//按原生UUserWidget类创建并显示UI
UUserWidget* UCleanSoftTissueUISubsystem::ShowNativeUI(FName KeyName, TSubclassOf<UUserWidget> WidgetClass, int32 ZOrder)
{
	if (KeyName.IsNone() || !WidgetClass)
	{
		print(UI, Warning, TEXT("UCleanSoftTissueUISubsystem::ShowNativeUI invalid key or class"));
		return nullptr;
	}

	UUserWidget* Inst = GetWidget(KeyName);
	const bool bCreated = (Inst == nullptr);
	if (!Inst)
	{
		UWorld* World = GetWorld();
		if (!World)
		{
			print(UI, Warning, TEXT("UCleanSoftTissueUISubsystem::ShowNativeUI no world key=%s"), *KeyName.ToString());
			return nullptr;
		}
		Inst = CreateWidget<UUserWidget>(World, WidgetClass);
		if (!Inst)
		{
			print(UI, Error, TEXT("UCleanSoftTissueUISubsystem::ShowNativeUI create failed key=%s"), *KeyName.ToString());
			return nullptr;
		}
	}

	FCurrentEnabledUI& View = CurrentEnabledUI.FindOrAdd(KeyName);
	View.Widget = Inst;
	View.ZOrder = ZOrder;

	if (!Inst->IsInViewport())
	{
		Inst->AddToViewport(ZOrder);
	}
	else
	{
		Inst->RemoveFromParent();
		Inst->AddToViewport(ZOrder);
	}

	if (bCreated)
	{
		print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::ShowNativeUI created key=%s zorder=%d class=%s"),
			*KeyName.ToString(), ZOrder, *Inst->GetClass()->GetName());
	}
	return Inst;
}

void UCleanSoftTissueUISubsystem::HideUI(FName KeyName)
{
	UUserWidget* W = GetWidget(KeyName);
	if (!W)
	{
		return;
	}

	W->RemoveFromParent();
	CurrentEnabledUI.Remove(KeyName);
	print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::HideUI key=%s"),*KeyName.ToString());
}

UUserWidget* UCleanSoftTissueUISubsystem::GetWidget(FName KeyName)
{
	FCurrentEnabledUI* View = CurrentEnabledUI.Find(KeyName);
	if (!View) return nullptr; //如果没有创建过直接返回空指针

	UUserWidget* W = View->Widget.Get();
	if (!W)
	{
		CurrentEnabledUI.Remove(KeyName); 
		print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::GetWidget widget gone, entry removed, key=%s"),*KeyName.ToString());
		return nullptr; //如果创建过但失效了，从列表移除，返回空指针
	}
	return W;
}

bool UCleanSoftTissueUISubsystem::IsWidgetVisible(FName KeyName)
{
	const UUserWidget* W = GetWidget(KeyName);
	return W && W->IsVisible();
}
//*******************************************************************增删改查*******************************************************************//


//*******************************************************************Debug*******************************************************************//
//调试打印
void UCleanSoftTissueUISubsystem::DebugDump()
{
	print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::DebugDump enabled UI Number = %d"), CurrentEnabledUI.Num());
	int32 Index = 0;
	for (const TPair<FName, FCurrentEnabledUI>& Pair : CurrentEnabledUI)
	{
		const UUserWidget* W = Pair.Value.Widget.Get();
		print(UI, Display,
			TEXT("UCleanSoftTissueUISubsystem::DebugDump [%d] key=%s zorder=%d widget=%s inViewport=%s visible=%s"),
			Index++,
			*Pair.Key.ToString(),
			Pair.Value.ZOrder,
			W ? *W->GetName() : TEXT("null"),
			(W && W->IsInViewport()) ? TEXT("yes") : TEXT("no"),
			(W && W->IsVisible()) ? TEXT("yes") : TEXT("no"));
	}
}
//*******************************************************************Debug*******************************************************************//


//*******************************************************************UIList数据表*******************************************************************//
void UCleanSoftTissueUISubsystem::SetUIListPath(const FString& InPath)
{
	//
	if (InPath.IsEmpty())
	{
		print(UI, Warning,
			TEXT("UCleanSoftTissueUISubsystem::SetUIListPath empty path ignored, keep %s"), *UIListPath);
		return;
	}

	print(UI, Display,
		TEXT("UCleanSoftTissueUISubsystem::SetUIListPath %s -> %s"), *UIListPath, *InPath);
	UIListPath = InPath;
	LoadUIList();//立刻加载~
}
//*******************************************************************UIList数据表*******************************************************************//


//*******************************************************************获取UI子系统*******************************************************************//
UCleanSoftTissueUISubsystem* UCleanSoftTissueUISubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject) return nullptr;
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World) return nullptr;
	if (UGameInstance* GI = World->GetGameInstance())
	{
		return GI->GetSubsystem<UCleanSoftTissueUISubsystem>();
	}
	return nullptr;
}

UCleanSoftTissueUISubsystem* UCleanSoftTissueUISubsystem::GetGlobal()
{
	if (!GEngine) return nullptr;
	for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
	{
		if (Ctx.WorldType == EWorldType::Game || Ctx.WorldType == EWorldType::PIE)
		{
			if (UWorld* World = Ctx.World())
			{
				if (UGameInstance* GI = World->GetGameInstance())
				{
					if (UCleanSoftTissueUISubsystem* Sub = GI->GetSubsystem<UCleanSoftTissueUISubsystem>())
					{
						return Sub;
					}
				}
			}
		}
	}
	return nullptr;
}
//外部获取+使用UI子系统
//*******************************************************************获取UI子系统*******************************************************************//


//*******************************************************************子系统生命周期*******************************************************************//
//子系统生命周期
void UCleanSoftTissueUISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CurrentEnabledUI.Reset(); //清空
	SetUIListPath("/Game/Data/UIList.UIList");
}

void UCleanSoftTissueUISubsystem::Deinitialize()
{
	DestroyAllViews();
	Super::Deinitialize();
}
//*******************************************************************子系统生命周期*******************************************************************//


//*******************************************************************工具函数*******************************************************************//
void UCleanSoftTissueUISubsystem::LoadUIList()
{
	UIListTable = nullptr;
	UObject* Obj = StaticLoadObject(UDataTable::StaticClass(), nullptr, *UIListPath);
	UIListTable = Cast<UDataTable>(Obj);
	if (!UIListTable)
	{
		print(UI, Error, TEXT("UCleanSoftTissueUISubsystem::LoadUIList load failed, path=%s"), *UIListPath);
		return;
	}
	print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::LoadUIList %d row(s) from %s"),
		UIListTable->GetRowMap().Num(), *UIListPath);
}

void UCleanSoftTissueUISubsystem::DestroyAllViews()
{
	for (const TPair<FName, FCurrentEnabledUI>& Pair : CurrentEnabledUI)
	{
		if (UUserWidget* W = Pair.Value.Widget.Get())
		{
			W->RemoveFromParent();
		}
	}
	CurrentEnabledUI.Reset();
}
//子系统生命周期

//工具函数
const FUIListRow* UCleanSoftTissueUISubsystem::FindUIListRow(FName KeyName) const
{
	if (!UIListTable || KeyName.IsNone()) return nullptr;
	const FString Ctx = FString::Printf(TEXT("UCleanSoftTissueUISubsystem::FindUIListRow(%s)"), *KeyName.ToString());
	const bool bWarnIfRowMissing = false;
	return UIListTable->FindRow<FUIListRow>(KeyName, *Ctx, bWarnIfRowMissing);
}

UUserWidget* UCleanSoftTissueUISubsystem::CreateView(FName KeyName)
{
	const FUIListRow* Row = FindUIListRow(KeyName);
	if (!Row)
	{
		return nullptr;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::CreateView no world, key=%s"),*KeyName.ToString());
		return nullptr;
	}
	UClass* Cls = LoadWbpClass(Row->Path.ToString());
	if (!Cls)
	{
		print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::CreateView class load failed, key=%s path=%s"),*KeyName.ToString(), *Row->Path.ToString());
		return nullptr;
	}
	return CreateWidget<UUserWidget>(World, Cls);
}
//工具函数
//*******************************************************************工具函数*******************************************************************//
