#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CleanSoftTissueBattleAssetMigrationCommandlet.generated.h"

struct FAssetRenameData;

//一次性资产迁移 commandlet: 把 Test 域资产整体搬到 Battle 域, 并把 L_Test_01 改名为 L_Battle_01.
//走 IAssetTools::RenameAssets 让编辑器维护引用方与重定向器, 避免手工剪切 .uasset 断掉地图 import 表.
//用法: UnrealEditor-Cmd.exe <uproject> -run=CleanSoftTissueBattleAssetMigration -unattended -nosplash -nullrhi
//幂等: 源包已迁移, 目标包已存在时跳过, 可重复执行.
UCLASS()
class UCleanSoftTissueBattleAssetMigrationCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleAssetMigrationCommandlet();
	virtual int32 Main(const FString& Params) override;

private:

	//收集一个源目录下的全部资产重命名数据(递归), 返回待迁移条数
	int32 CollectRenameData(
		const FString& SourceDirectory,
		const FString& TargetDirectory,
		TArray<FAssetRenameData>& OutRenameData,
		TArray<FString>& OutOldPackageNames,
		int32& OutSkippedCount) const;

	//保存资产所在包(地图用 .umap 扩展名), 失败返回 false
	bool SavePackageOfAsset(UObject* Asset) const;

	//清理重命名产生的重定向器, 并把引用方(地图/数据表)改指到新路径
	void FixupRedirectors(const TArray<FString>& OldPackageNames) const;
};
