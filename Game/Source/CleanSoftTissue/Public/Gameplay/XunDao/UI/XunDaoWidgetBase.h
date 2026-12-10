#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UnLuaInterface.h"
#include "XunDaoWidgetBase.generated.h"

//寻道挂机面板基类：按类名统一推导Lua模块路径，避免每个控件单独实现GetModuleName
UCLASS()
class CLEANSOFTTISSUE_API UXunDaoWidgetBase : public UUserWidget, public IUnLuaInterface
{
	GENERATED_BODY()

public:

	//Lua绑定
	virtual FString GetModuleName_Implementation() const override; //返回相对Lua根目录的模块路径
	//Lua绑定
};
