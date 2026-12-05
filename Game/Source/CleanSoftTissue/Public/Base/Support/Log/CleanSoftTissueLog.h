#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
//#include "Templates/IsValidVariadicFunctionArg.h"
#include "CleanSoftTissueLog.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogCSTCore,   Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogCSTUser,   Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogCSTBattle, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogCSTGrow,   Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogCSTUI,     Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogCSTGM,     Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogCSTScenario, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogCSTAnimation, Log, All);

//日志类别
UENUM(BlueprintType)
enum class ECleanSoftTissueLogFlow : uint8
{
	Core,      //核心游戏流程
	User,      //用户行为
	Battle,    //战斗流程
	UI,         //用户界面
	GM,         //GM系统
	Scenario,    //玩法调度
	Animation,	//动画
};

//日志等级
UENUM(BlueprintType)
enum class ECleanSoftTissueLogLevel : uint8
{
	Display,      //一般打印
	Warning,      //有点问题
	Error,     //严重错误
	Fatal,     //致命错误
};

//日志类别的唯一定义点
//全项目日志出口的实现
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueLogLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	//日志出口
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|Log") static void Log(ECleanSoftTissueLogFlow Flow, ECleanSoftTissueLogLevel Level, const FString& Message); //开放给Lua的整串重载
	//日志出口

	//格式化重载
	template <typename... ArgTypes>
	static void Log(ECleanSoftTissueLogFlow Flow, ECleanSoftTissueLogLevel Level, const TCHAR* Format, ArgTypes... Args) //格式化重载
	{
		static_assert((TIsValidVariadicFunctionArg<ArgTypes>::Value && ...), "Log format args must be POD types (pass *FString, not FString)"); //每个额外参数是简单类型
#if NO_LOGGING
		do {} while (0);
#else
		LogFormatted(Flow, Level, Format, Args...);
#endif
	}
	//格式化重载

private:

	//格式化实现
	static void LogFormatted(ECleanSoftTissueLogFlow Flow, ECleanSoftTissueLogLevel Level, const TCHAR* Format, ...);
	//格式化实现
};

//宏展开
#define print(Flow, Level, ...) \
	UCleanSoftTissueLogLibrary::Log(ECleanSoftTissueLogFlow::Flow, ECleanSoftTissueLogLevel::Level, __VA_ARGS__)


#if UE_BUILD_DEBUG || UE_BUILD_DEVELOPMENT || WITH_EDITOR
	#define print_dev(Flow, Level, ...) \
		UCleanSoftTissueLogLibrary::Log(ECleanSoftTissueLogFlow::Flow, ECleanSoftTissueLogLevel::Level, __VA_ARGS__)
#else
	#define print_dev(Flow, Level, ...) \
		do {} while (0)
#endif
//宏展开
