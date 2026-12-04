#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CheatManager.h"
#include "Base/Support/GM/CleanSoftTissueGMTypes.h"
#include "CleanSoftTissueGMCheatManager.generated.h"

//GM管理器
UCLASS(Blueprintable, Within = PlayerController)
class CLEANSOFTTISSUE_API UCleanSoftTissueGMCheatManager : public UCheatManager
{
	GENERATED_BODY()

public:

	//生命周期
	virtual void InitCheatManager() override; //初始化GM管理器
	virtual void BeginDestroy() override; //销毁前清理注册表
	//生命周期

	//注册入口
	bool RegisterCommand(const FGMCommandDesc& Desc, const FGMCommandHandlerSig& Handler, UObject* OwnerObject = nullptr); //注册一条GM命令
	//注册入口

	//命令执行
	UFUNCTION(BlueprintCallable, Category = "GM") FString ExecuteCommand(FGameplayTag GMGamePlayTag, const TArray<FString>& Args); //执行命令
	UFUNCTION(BlueprintCallable, Category = "GM") void UnregisterAllCommand(); //清空GM命令
	//命令执行

	//数据查询
	UFUNCTION(BlueprintCallable, Category = "GM") TArray<FGMCommandDesc> GetCommandList() const; //返回展示所需的数据
	//数据查询

private:

	//参数校验
	bool ValidateArgs(const FGMCommandDesc& Desc, const TArray<FString>& Args, TArray<FString>& OutNormalized, FString& OutError) const; //逐项校验输入的GM参数
	//参数校验

	//注册表
	TMap<FGameplayTag, FGMCommandEntry> Registry = {}; //GM命令注册TMap
	//注册表
};
