#include "Gameplay/XunDao/UI/XunDaoWidgetBase.h"

//*******************************************************************Lua绑定*******************************************************************//
FString UXunDaoWidgetBase::GetModuleName_Implementation() const
{
	//蓝图类名带_C后缀，去掉后拼到UserWidget.XunDao命名空间下
	const FString ClassName = GetClass()->GetName().Replace(TEXT("_C"), TEXT(""));
	return FString::Printf(TEXT("UserWidget.XunDao.%s"), *ClassName);
}
//*******************************************************************Lua绑定*******************************************************************//
