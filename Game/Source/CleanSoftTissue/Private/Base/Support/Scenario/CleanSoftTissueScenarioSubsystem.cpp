#include "Base/Support/Scenario/CleanSoftTissueScenarioSubsystem.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace
{
	//日志用：空tag打成None，避免日志里出现一段空白不好grep
	FString TagToLogString(const FGameplayTag& Tag)
	{
		return Tag.IsValid() ? Tag.ToString() : FString(TEXT("None"));
	}
}

//*******************************************************************子系统生命周期*******************************************************************//
//子系统生命周期
void UCleanSoftTissueScenarioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::Initialize dispatcher created"));
}

void UCleanSoftTissueScenarioSubsystem::Deinitialize()
{
	//先退玩法
	if (IsValid(ActiveScenarioInstance))
	{
		print(Scenario, Warning, TEXT("UCleanSoftTissueScenarioSubsystem::Deinitialize active scenario still running, force exit tag=%s") ,*TagToLogString(ActiveScenarioTag));
		ExitCurrentScenario(TEXT("deinit"));
	}

	ScenarioTable.Empty();
	ScenarioTimeTable.Empty();
	CurrentTimeRecordIndex = 0;

	Super::Deinitialize();
	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::Deinitialize dispatcher destroyed"));
}
//子系统生命周期
//*******************************************************************子系统生命周期*******************************************************************//


//*******************************************************************获取子系统*******************************************************************//
//获取子系统
UCleanSoftTissueScenarioSubsystem* UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UCleanSoftTissueScenarioSubsystem>() : nullptr;
}

UCleanSoftTissueScenarioSubsystem* UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystemGlobal()
{
	if (!GEngine)
	{
		return nullptr;
	}

	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game && Context.WorldType != EWorldType::PIE)
		{
			continue;
		}

		UWorld* World = Context.World();
		UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		if (!GameInstance)
		{
			continue;
		}

		if (UCleanSoftTissueScenarioSubsystem* Subsystem = GameInstance->GetSubsystem<UCleanSoftTissueScenarioSubsystem>())
		{
			return Subsystem;
		}
	}

	return nullptr;
}
//获取子系统
//*******************************************************************获取子系统*******************************************************************//


//*******************************************************************注册玩法*******************************************************************//
//注册玩法
void UCleanSoftTissueScenarioSubsystem::RegisterScenario(FGameplayTag ScenarioTag, TSubclassOf<ACleanSoftTissueScenarioBase> Class)
{
	//判空
	if (!ScenarioTag.IsValid())
	{
		print(Scenario, Error, TEXT("UCleanSoftTissueScenarioSubsystem::RegisterScenario invalid tag, rejected (tag not registered in DefaultGameplayTags.ini?)"));
		return;
	}

	UClass* ScenarioClass = Class.Get();
	if (!ScenarioClass)
	{
		print(Scenario, Error, TEXT("UCleanSoftTissueScenarioSubsystem::RegisterScenario null class, tag=%s"), *TagToLogString(ScenarioTag));
		return;
	}

	//包含过就复写
	if (ScenarioTable.Contains(ScenarioTag))
	{
		print(Scenario, Warning, TEXT("UCleanSoftTissueScenarioSubsystem::RegisterScenario overwrite tag=%s class=%s"), *TagToLogString(ScenarioTag), *ScenarioClass->GetName());
	}

	//注册成功
	ScenarioTable.Add(ScenarioTag, ScenarioClass);
	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::RegisterScenario ok tag=%s class=%s total=%d"), *TagToLogString(ScenarioTag), *ScenarioClass->GetName(), ScenarioTable.Num());
}

void UCleanSoftTissueScenarioSubsystem::RegisterAllScenario()
{
	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::RegisterAllScenario total=%d"), ScenarioTable.Num());
}

int32 UCleanSoftTissueScenarioSubsystem::UnregisterAllScenarios()
{
	const int32 Count = ScenarioTable.Num();

	//先把当前玩法请出去
	if (IsValid(ActiveScenarioInstance))
	{
		ExitCurrentScenario(TEXT("unregister_all"));
	}

	ScenarioTable.Empty();
	ScenarioTimeTable.Empty();
	CurrentTimeRecordIndex = 0;

	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::UnregisterAllScenarios cleared count=%d"), Count);
	return Count;
}

bool UCleanSoftTissueScenarioSubsystem::UnregisterScenario(FGameplayTag ScenarioTag)
{
	//判空
	if (!ScenarioTag.IsValid() || !ScenarioTable.Contains(ScenarioTag))
	{
		print(Scenario, Warning, TEXT("UCleanSoftTissueScenarioSubsystem::UnregisterScenario not registered tag=%s"), *TagToLogString(ScenarioTag));
		return false;
	}

	//如果正在跑的就是这个玩法
	if (IsValid(ActiveScenarioInstance) && ActiveScenarioTag == ScenarioTag)
	{
		ExitCurrentScenario(TEXT("unregister"));
	}

	ScenarioTable.Remove(ScenarioTag);

	//玩法都注销了
	//ScenarioTimeTable不需要记录TODO


	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::UnregisterScenario ok tag=%s total=%d"), *TagToLogString(ScenarioTag), ScenarioTable.Num());
	return true;
}
//注册玩法
//*******************************************************************注册玩法*******************************************************************//


//*******************************************************************查询*******************************************************************//
//查询
bool UCleanSoftTissueScenarioSubsystem::IsRegistered(FGameplayTag ScenarioTag) const
{
	return ScenarioTable.Contains(ScenarioTag);
}

TArray<FGameplayTag> UCleanSoftTissueScenarioSubsystem::GetRegisteredScenarioTags() const
{
	TArray<FGameplayTag> ScenarioTags;
	ScenarioTable.GetKeys(ScenarioTags);

	//按tag字符串排序（FGameplayTag自带operator< 是按内部索引，顺序不稳定且不可读）
	ScenarioTags.Sort([](const FGameplayTag& A, const FGameplayTag& B)
	{
		return A.ToString() < B.ToString();
	});

	return ScenarioTags;
}
//查询
//*******************************************************************查询*******************************************************************//


//*******************************************************************进退运行切换*******************************************************************//
bool UCleanSoftTissueScenarioSubsystem::EnterScenario(FGameplayTag ScenarioTag, FString& OutError)
{
	//其他玩法还没退出
	if (IsValid(ActiveScenarioInstance))
	{
		OutError = TEXT("busy");
		print(Scenario, Warning, TEXT("UCleanSoftTissueScenarioSubsystem::EnterScenario busy tag=%s active=%s"), *TagToLogString(ScenarioTag), *TagToLogString(ActiveScenarioTag));
		return false;
	}

	//没有玩法类
	if (!ScenarioTable.Contains(ScenarioTag))
	{
		OutError = TEXT("unregistered");
		print(Scenario, Error, TEXT("UCleanSoftTissueScenarioSubsystem::EnterScenario unregistered tag=%s registered=%d"), *TagToLogString(ScenarioTag), ScenarioTable.Num());
		return false;
	}

	//创建玩法实例
	ACleanSoftTissueScenarioBase* Instance = CreateScenarioInstance(ScenarioTag);
	if (!Instance)
	{
		OutError = TEXT("create_failed");
		print(Scenario, Error, TEXT("UCleanSoftTissueScenarioSubsystem::EnterScenario instantiate failed tag=%s"), *TagToLogString(ScenarioTag));
		return false;
	}

	//玩法自检
	FString BlockReason;
	if (!Instance->CanEnter(BlockReason))
	{
		OutError = FString::Printf(TEXT("blocked:%s"), BlockReason.IsEmpty() ? TEXT("condition") : *BlockReason);
		print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::EnterScenario blocked tag=%s reason=%s"), *TagToLogString(ScenarioTag), *OutError);
		//销毁
		DestroyScenarioInstance(Instance);
		return false;
	}

	//更新当前玩法
	ActiveScenarioTag = ScenarioTag;
	ActiveScenarioInstance = Instance;

	//新增记录
	const int32 RecordIndex = ++CurrentTimeRecordIndex;
	FCleanSoftTissueScenarioTimeRecord& TimeRecord = ScenarioTimeTable.Add(RecordIndex);
	TimeRecord.ScenarioTag = ScenarioTag;
	TimeRecord.EnterTimeSeconds = FPlatformTime::Seconds();

	//进入玩法
	Instance->OnEnter();

	//广播
	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::EnterScenario active tag=%s"), *TagToLogString(ScenarioTag));
	BroadcastScenarioChanged(FGameplayTag(), ScenarioTag);
	return true;
}

bool UCleanSoftTissueScenarioSubsystem::SwitchScenario(FGameplayTag ScenarioTag, FString& OutError)
{
	//先退再进
	if (IsValid(ActiveScenarioInstance))
	{
		ExitCurrentScenario(TEXT("switch"));
	}

	return EnterScenario(ScenarioTag, OutError);
}

bool UCleanSoftTissueScenarioSubsystem::ExitCurrentScenario(const FString& ExitReason)
{
	if (!IsValid(ActiveScenarioInstance))
	{
		//玩法实例是关卡Actor，可能已随世界销毁；顺手清掉陈旧状态，避免下次Enter被误判为busy.
		ActiveScenarioInstance = nullptr;
		ActiveScenarioTag = FGameplayTag();
		print(Scenario, Warning, TEXT("UCleanSoftTissueScenarioSubsystem::ExitCurrentScenario ignored, no valid active scenario, reason=%s"), *ExitReason);
		return false;
	}

	ACleanSoftTissueScenarioBase* Instance = ActiveScenarioInstance;
	const FGameplayTag OldScenarioTag = ActiveScenarioTag;

	if (Instance)
	{
		//记录
		const double ExitTimeSeconds = FPlatformTime::Seconds();
		float ElapsedSeconds = 0.0f;

		//理论上进过这里肯定有记录
		if (FCleanSoftTissueScenarioTimeRecord* TimeRecord = ScenarioTimeTable.Find(CurrentTimeRecordIndex))
		{
			ElapsedSeconds = static_cast<float>(ExitTimeSeconds - TimeRecord->EnterTimeSeconds);
			TimeRecord->ExitTimeSeconds = ExitTimeSeconds;
		}

		print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::ExitCurrentScenario exit tag=%s elapsed=%.2f"),	*TagToLogString(OldScenarioTag), ElapsedSeconds);

		Instance->OnExit(ExitReason);
		DestroyScenarioInstance(Instance); //销毁
	}

	//置空
	ActiveScenarioInstance = nullptr;
	ActiveScenarioTag = FGameplayTag();

	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::ExitCurrentScenario idle tag=%s reason=%s"), *TagToLogString(OldScenarioTag), *ExitReason);
	BroadcastScenarioChanged(OldScenarioTag, FGameplayTag());
	return true;
}

void UCleanSoftTissueScenarioSubsystem::Tick(float DeltaSeconds)
{
	//只推当前激活的那个；其余一律不动。这里不打逐帧日志，避免刷屏
	if (!IsValid(ActiveScenarioInstance))
	{
		return;
	}

	ActiveScenarioInstance->OnTick(DeltaSeconds);
}
//*******************************************************************进退运行切换*******************************************************************//


//*******************************************************************实例管理*******************************************************************//
//辅助
ACleanSoftTissueScenarioBase* UCleanSoftTissueScenarioSubsystem::CreateScenarioInstance(FGameplayTag ScenarioTag)
{
	UClass* ScenarioClass = ScenarioTable.FindRef(ScenarioTag).Get();
	if (!ScenarioClass)
	{
		return nullptr;
	}

	//如果还是抽象，就不能生存
	if (ScenarioClass->HasAnyClassFlags(CLASS_Abstract))
	{
		print(Scenario, Error, TEXT("UCleanSoftTissueScenarioSubsystem::CreateScenarioInstance abstract class rejected, tag=%s class=%s"), *TagToLogString(ScenarioTag), *ScenarioClass->GetName());
		return nullptr;
	}

	//玩法实例是关卡Actor：必须有当前世界才能生成，加载/旅行期间失败要报错而不是崩溃。
	UGameInstance* GameInstance = GetGameInstance();
	UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
	if (!World)
	{
		print(Scenario, Error, TEXT("UCleanSoftTissueScenarioSubsystem::CreateScenarioInstance world unavailable, tag=%s class=%s"), *TagToLogString(ScenarioTag), *ScenarioClass->GetName());
		return nullptr;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParameters.ObjectFlags |= RF_Transient; //玩法会话不进关卡存档
	ACleanSoftTissueScenarioBase* Instance = World->SpawnActor<ACleanSoftTissueScenarioBase>(ScenarioClass, SpawnParameters);
	if (!Instance)
	{
		print(Scenario, Error, TEXT("UCleanSoftTissueScenarioSubsystem::CreateScenarioInstance spawn failed, tag=%s class=%s"), *TagToLogString(ScenarioTag), *ScenarioClass->GetName());
		return nullptr;
	}

	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::CreateScenarioInstance spawned tag=%s class=%s"), *TagToLogString(ScenarioTag), *ScenarioClass->GetName());
	return Instance;
}

//辅助
void UCleanSoftTissueScenarioSubsystem::DestroyScenarioInstance(ACleanSoftTissueScenarioBase* Instance)
{
	if (!IsValid(Instance))
	{
		return;
	}

	UWorld* World = Instance->GetWorld();
	if (!World || World->bIsTearingDown)
	{
		//世界拆除阶段Actor会由世界统一回收，此时再Destroy只会产生warning.
		print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::DestroyScenarioInstance skip destroy, world tearing down, class=%s"), *Instance->GetClass()->GetName());
		return;
	}

	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::DestroyScenarioInstance destroy class=%s"), *Instance->GetClass()->GetName());
	Instance->Destroy();
}

//辅助
void UCleanSoftTissueScenarioSubsystem::BroadcastScenarioChanged(FGameplayTag OldScenarioTag, FGameplayTag NewScenarioTag)
{
	print(Scenario, Display, TEXT("UCleanSoftTissueScenarioSubsystem::BroadcastScenarioChanged old=%s new=%s"), *TagToLogString(OldScenarioTag), *TagToLogString(NewScenarioTag));

	OnScenarioChanged.Broadcast(OldScenarioTag, NewScenarioTag);
}
//*******************************************************************实例管理*******************************************************************//


//*******************************************************************当前玩法查询*******************************************************************//
bool UCleanSoftTissueScenarioSubsystem::IsScenarioActive(FGameplayTag ScenarioTag) const
{
	return IsValid(ActiveScenarioInstance) && ActiveScenarioTag == ScenarioTag;
}
//辅助
//*******************************************************************当前玩法查询*******************************************************************//
