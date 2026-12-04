#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Misc/CString.h" 

DEFINE_LOG_CATEGORY(LogCSTCore);
DEFINE_LOG_CATEGORY(LogCSTUser);
DEFINE_LOG_CATEGORY(LogCSTBattle);
DEFINE_LOG_CATEGORY(LogCSTGrow);
DEFINE_LOG_CATEGORY(LogCSTUI);
DEFINE_LOG_CATEGORY(LogCSTGM);
DEFINE_LOG_CATEGORY(LogCSTScenario);
DEFINE_LOG_CATEGORY(LogCSTAnimation);

namespace
{
	constexpr int32 GLogMessageCapacity = 1024;

	#define CSTLOGLIB_DISPATCH(Cat)                                        \
		do                                                                 \
		{                                                                  \
			switch (Level)                                                 \
			{                                                              \
				case ECleanSoftTissueLogLevel::Display:  UE_LOG(Cat, Display, TEXT("%s"), *Message); break; \
				case ECleanSoftTissueLogLevel::Warning:  UE_LOG(Cat, Warning, TEXT("%s"), *Message); break; \
				case ECleanSoftTissueLogLevel::Error: UE_LOG(Cat, Error,   TEXT("%s"), *Message); break; \
				case ECleanSoftTissueLogLevel::Fatal: UE_LOG(Cat, Fatal, TEXT("%s"), *Message); break; \
			}                                                              \
		} while (0)
}

//*******************************************************************格式化实现*******************************************************************//
void UCleanSoftTissueLogLibrary::LogFormatted(ECleanSoftTissueLogFlow Flow, ECleanSoftTissueLogLevel Level, const TCHAR* Format, ...)
{
	//看不懂
	TCHAR Buffer[GLogMessageCapacity];

	va_list ArgPtr;
	va_start(ArgPtr, Format);
	const TCHAR* Cursor = Format;
	FCString::GetVarArgs(Buffer, UE_ARRAY_COUNT(Buffer), Cursor, ArgPtr);
	va_end(ArgPtr);
	//看不懂

	Log(Flow, Level, FString(Buffer));
}
//*******************************************************************格式化实现*******************************************************************//


//*******************************************************************日志出口*******************************************************************//
void UCleanSoftTissueLogLibrary::Log(ECleanSoftTissueLogFlow Flow, ECleanSoftTissueLogLevel Level, const FString& Message)
{
	switch (Flow)
	{
		case ECleanSoftTissueLogFlow::Core:   CSTLOGLIB_DISPATCH(LogCSTCore);   break;
		case ECleanSoftTissueLogFlow::User:   CSTLOGLIB_DISPATCH(LogCSTUser);   break;
		case ECleanSoftTissueLogFlow::Battle: CSTLOGLIB_DISPATCH(LogCSTBattle); break;
		case ECleanSoftTissueLogFlow::UI:     CSTLOGLIB_DISPATCH(LogCSTUI);     break;
		case ECleanSoftTissueLogFlow::GM:     CSTLOGLIB_DISPATCH(LogCSTGM);     break;
		case ECleanSoftTissueLogFlow::Scenario: CSTLOGLIB_DISPATCH(LogCSTScenario); break;
		case ECleanSoftTissueLogFlow::Animation: CSTLOGLIB_DISPATCH(LogCSTAnimation); break;
	}
}
//*******************************************************************日志出口*******************************************************************//
