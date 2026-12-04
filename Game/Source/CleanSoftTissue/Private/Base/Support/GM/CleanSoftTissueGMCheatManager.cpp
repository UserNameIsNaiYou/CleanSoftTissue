#include "Base/Support/GM/CleanSoftTissueGMCheatManager.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/World.h"

//*******************************************************************生命周期*******************************************************************//
void UCleanSoftTissueGMCheatManager::InitCheatManager()
{
	Super::InitCheatManager();
}

void UCleanSoftTissueGMCheatManager::BeginDestroy()
{

	Registry.Reset();
	Super::BeginDestroy();
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************注册入口*******************************************************************//
bool UCleanSoftTissueGMCheatManager::RegisterCommand(const FGMCommandDesc& Desc, const FGMCommandHandlerSig& Handler, UObject* OwnerObject)
{
	if (!Desc.GMGamePlayTag.IsValid())
	{
		print(GM, Error, TEXT("UCleanSoftTissueGMCheatManager::RegisterCommand empty CommandId"));
		return false;
	}
	if (!Handler.IsBound())
	{
		print(GM, Error, TEXT("UCleanSoftTissueGMCheatManager::RegisterCommand handler not bound, command=%s"), *Desc.GMGamePlayTag.ToString());
		return false;
	}
	if (Registry.Contains(Desc.GMGamePlayTag))
	{
		print(GM, Warning, TEXT("UCleanSoftTissueGMCheatManager::RegisterCommand duplicate command=%s"), *Desc.GMGamePlayTag.ToString());
		return false;
	}

	FGMCommandEntry Entry;
	Entry.Desc = Desc;
	Entry.OwnerObject = OwnerObject;
	Entry.Handler = Handler;

	Registry.Add(Desc.GMGamePlayTag, MoveTemp(Entry));

	print(GM, Display, TEXT("UCleanSoftTissueGMCheatManager::RegisterCommand command=%s params=%d"),*Desc.GMGamePlayTag.ToString(), Desc.ParamDefinitionTArray.Num());
	return true;
}
//*******************************************************************注册入口*******************************************************************//


//*******************************************************************命令执行*******************************************************************//
FString UCleanSoftTissueGMCheatManager::ExecuteCommand(FGameplayTag GMGamePlayTag, const TArray<FString>& Args)
{
	//整份复制：命令函数里可能注销自己
	const FGMCommandEntry* Found = Registry.Find(GMGamePlayTag);
	if (!Found)
	{
		print(GM, Warning, TEXT("UCleanSoftTissueGMCheatManager::ExecuteCommand unknown command=%s"), *GMGamePlayTag.ToString());
		return FString::Printf(TEXT("UCleanSoftTissueGMCheatManager::ExecuteCommand unknown command: %s"), *GMGamePlayTag.ToString());
	}
	if (!Found->Handler.IsBound())
	{
		print(GM, Error, TEXT("UCleanSoftTissueGMCheatManager::ExecuteCommand handler missing, command=%s"), *GMGamePlayTag.ToString());
		return FString::Printf(TEXT("UCleanSoftTissueGMCheatManager::ExecuteCommand handler not bound: %s"), *GMGamePlayTag.ToString());
	}

	FGMCommandEntry Entry = *Found;

	TArray<FString> Normalized;
	FString ParamError;
	if (!ValidateArgs(Entry.Desc, Args, Normalized, ParamError))
	{
		print(GM, Warning, TEXT("UCleanSoftTissueGMCheatManager::ExecuteCommand param rejected, command=%s reason=%s"), *GMGamePlayTag.ToString(), *ParamError);
		return ParamError;
	}

	Entry.Handler.Execute(Normalized);

	print(GM, Display, TEXT("UCleanSoftTissueGMCheatManager::ExecuteCommand done, command=%s"), *GMGamePlayTag.ToString());
	return FString();
}

void UCleanSoftTissueGMCheatManager::UnregisterAllCommand()
{
	Registry.Reset();
	print(GM, Display, TEXT("UCleanSoftTissueGMCheatManager::UnregisterAllCommand"));
	return;
}
//*******************************************************************命令执行*******************************************************************//


//*******************************************************************数据查询*******************************************************************//
//获得所有GM展示数据
TArray<FGMCommandDesc> UCleanSoftTissueGMCheatManager::GetCommandList() const
{
	TArray<FGMCommandDesc> Out;
	Out.Reserve(Registry.Num());
	for (const TPair<FGameplayTag, FGMCommandEntry>& Pair : Registry)
	{
		Out.Add(Pair.Value.Desc);
	}

	//比较GamePlayTag
	Out.Sort([](const FGMCommandDesc& A, const FGMCommandDesc& B)
	{
		return A.GMGamePlayTag.GetTagName().LexicalLess(B.GMGamePlayTag.GetTagName());
	});
	return Out;
}
//*******************************************************************数据查询*******************************************************************//


//*******************************************************************参数校验*******************************************************************//
//Desc命令定义Args面板收集的原始文本OutNormalized规范化之后的参数数组OutError聚合后的错误文本
bool UCleanSoftTissueGMCheatManager::ValidateArgs(const FGMCommandDesc& Desc, const TArray<FString>& Args, TArray<FString>& OutNormalized, FString& OutError) const
{
	OutNormalized.Reset();
	OutError.Reset();

	TArray<FString> Errors;
	for (int32 Index = 0; Index < Desc.ParamDefinitionTArray.Num(); ++Index)
	{
		const FGMParamDefinition& Definition = Desc.ParamDefinitionTArray[Index]; //参数定义
		const FString Raw = Args.IsValidIndex(Index) ? Args[Index] : FString(); //输入值

		FString Normalized;
		FString Error;
		if (!Definition.ValidateRaw(Raw, Normalized, Error))
		{
			Errors.Add(Error);
			continue; //一次把所有参数问题都收集起来，UI只弹一次
		}
		OutNormalized.Add(MoveTemp(Normalized));
	}

	if (Errors.Num() > 0)
	{
		OutError = FString::Join(Errors, TEXT("; "));
		return false;
	}
	return true;
}
//*******************************************************************参数校验*******************************************************************//
