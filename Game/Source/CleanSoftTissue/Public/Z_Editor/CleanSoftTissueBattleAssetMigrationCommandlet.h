#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CleanSoftTissueBattleAssetMigrationCommandlet.generated.h"

struct FAssetRenameData;

//一次性资产迁移commandlet：把Test域资产整体搬到Battle域，并把L_Test_01改名为L_Battle_01.
//走IAssetTools::RenameAssets让编辑器维护引用方与重定向器。
//用法：UnrealEditor-Cmd.exe <uproject> -run=CleanSoftTissueBattleAssetMigration -unattended -nosplash -nullrhi
//幂等：源包已迁移，目标包已存在时跳过，可重复执行。
UCLASS()
class UCleanSoftTissueBattleAssetMigrationCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueBattleAssetMigrationCommandlet(); //构造
	virtual int32 Main(const FString& Params) override; //执行资产迁移
	//生命周期

private:

	//迁移数据收集
	int32 CollectRenameData(
		const FString& SourceDirectory,
		const FString& TargetDirectory,
		TArray<FAssetRenameData>& OutRenameData,
		TArray<FString>& OutOldPackageNames,
		int32& OutSkippedCount) const; //收集一个源目录下的全部资产重命名数据，返回待迁移条数
	//迁移数据收集

	//落盘与引用修复
	bool SavePackageOfAsset(UObject* Asset) const; //保存资产所在包，失败返回false
	void FixupRedirectors(const TArray<FString>& OldPackageNames) const; //清理重命名产生的重定向器并把引用方改指到新路径
	//落盘与引用修复
};
