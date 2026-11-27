#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CheatManager.h"
#include "Base/Support/GM/CleanSoftTissueGMTypes.h"
#include "CleanSoftTissueGMCheatManager.generated.h"

//GM 管理器
UCLASS(Blueprintable, Within = PlayerController)
class CLEANSOFTTISSUE_API UCleanSoftTissueGMCheatManager : public UCheatManager
{
	GENERATED_BODY()

public:

	virtual void InitCheatManager() override;
	virtual void BeginDestroy() override;

	//注册入口
	bool RegisterCommand(const FGMCommandDesc& Desc, const FGMCommandHandlerSig& Handler, UObject* OwnerObject = nullptr);

	//执行命令
	UFUNCTION(BlueprintCallable, Category = "GM")
	FString ExecuteCommand(FGameplayTag GMGamePlayTag, const TArray<FString>& Args);

	//清空GM命令
	UFUNCTION(BlueprintCallable, Category = "GM")
	void UnregisterAllCommand();

	//返回展示所需的数据
	UFUNCTION(BlueprintCallable, Category = "GM")
	TArray<FGMCommandDesc> GetCommandList() const;

private:

	//逐项校验输入的GM参数
	bool ValidateArgs(const FGMCommandDesc& Desc, const TArray<FString>& Args,TArray<FString>& OutNormalized, FString& OutError) const;

	//GM命令注册TMap
	TMap<FGameplayTag, FGMCommandEntry> Registry;
};
