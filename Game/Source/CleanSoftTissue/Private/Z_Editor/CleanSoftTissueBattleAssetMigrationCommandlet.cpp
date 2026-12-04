#include "Z_Editor/CleanSoftTissueBattleAssetMigrationCommandlet.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"

#if WITH_EDITOR

#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/ObjectRedirector.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	//目录迁移表：只换目录，资产名默认保留
	struct FMigrationDirectory
	{
		const TCHAR* SourceDirectory;
		const TCHAR* TargetDirectory;
	};

	const FMigrationDirectory MigrationDirectories[] = {
		{ TEXT("/Game/Maps/Test"),       TEXT("/Game/Maps/Battle") },
		{ TEXT("/Game/UserWidget/Test"), TEXT("/Game/UserWidget/Battle") },
	};

	//资产改名表：目录迁移之外还需要换名字的条目
	struct FMigrationAssetName
	{
		const TCHAR* SourceAssetName;
		const TCHAR* TargetAssetName;
	};

	const FMigrationAssetName AssetNameOverrides[] = {
		{ TEXT("L_Test_01"), TEXT("L_Battle_01") },
	};

	//按改名表求目标资产名，未命中时原样返回
	FString ResolveTargetAssetName(const FString& SourceAssetName)
	{
		for (const FMigrationAssetName& Override : AssetNameOverrides)
		{
			if (SourceAssetName.Equals(Override.SourceAssetName, ESearchCase::CaseSensitive))
			{
				return Override.TargetAssetName;
			}
		}
		return SourceAssetName;
	}

	//空目录迁移：资产迁移只处理文件，空目录要单独搬；源目录非空时交给RenameAssets，避免出现两份
	void MigrateEmptyDirectory(const FString& RelativeSourceDirectory, const FString& RelativeTargetDirectory)
	{
		const FString SourceFullPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / RelativeSourceDirectory);
		const FString TargetFullPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / RelativeTargetDirectory);
		if (!IFileManager::Get().DirectoryExists(*SourceFullPath) || IFileManager::Get().DirectoryExists(*TargetFullPath))
		{
			return;
		}

		TArray<FString> RemainingFiles;
		IFileManager::Get().FindFilesRecursive(RemainingFiles, *SourceFullPath, TEXT("*.*"), true, false);
		if (RemainingFiles.Num() > 0)
		{
			return;
		}

		//IFileManager::Move的参数顺序是 （目标，源）; Windows下同一卷内可整体搬目录
		if (IFileManager::Get().Move(*TargetFullPath, *SourceFullPath, true, true, true))
		{
			print(Core, Display, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::MigrateEmptyDirectory moved %s -> %s"),
				*RelativeSourceDirectory, *RelativeTargetDirectory);
		}
	}
}

//*******************************************************************生命周期*******************************************************************//
UCleanSoftTissueBattleAssetMigrationCommandlet::UCleanSoftTissueBattleAssetMigrationCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
	ShowErrorCount = true;
}

int32 UCleanSoftTissueBattleAssetMigrationCommandlet::Main(const FString& Params)
{
	int32 FailCount = 0;
	TArray<FAssetRenameData> RenameDataList;
	TArray<FString> OldPackageNames;
	int32 SkippedCount = 0;

	for (const FMigrationDirectory& Directory : MigrationDirectories)
	{
		FailCount += CollectRenameData(Directory.SourceDirectory, Directory.TargetDirectory, RenameDataList, OldPackageNames, SkippedCount);
	}

	print(Core, Display, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::Main collected=%d skipped=%d failed=%d"),
		RenameDataList.Num(), SkippedCount, FailCount);

	if (RenameDataList.Num() > 0)
	{
		IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
		if (!AssetTools.RenameAssets(RenameDataList))
		{
			print(Core, Error, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::Main RenameAssets reported failure, check log above"));
			++FailCount;
		}
	}

	//重命名后资产已挂在新包下，逐个保存确保磁盘落盘
	for (const FAssetRenameData& RenameData : RenameDataList)
	{
		if (!SavePackageOfAsset(RenameData.Asset.Get()))
		{
			++FailCount;
		}
	}

	FixupRedirectors(OldPackageNames);

	//空目录不属于资产，命令无法覆盖，单独搬一次
	MigrateEmptyDirectory(TEXT("Blueprints/Gameplay/Test"), TEXT("Blueprints/Gameplay/Battle"));

	print(Core, Display, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::Main finished, failCount=%d"), FailCount);
	return FailCount == 0 ? 0 : 1;
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************迁移数据收集*******************************************************************//
int32 UCleanSoftTissueBattleAssetMigrationCommandlet::CollectRenameData(
	const FString& SourceDirectory,
	const FString& TargetDirectory,
	TArray<FAssetRenameData>& OutRenameData,
	TArray<FString>& OutOldPackageNames,
	int32& OutSkippedCount) const
{
	const FString SourceRootFullPath = FPackageName::LongPackageNameToFilename(SourceDirectory, TEXT(""));
	if (!IFileManager::Get().DirectoryExists(*SourceRootFullPath))
	{
		print(Core, Display, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::CollectRenameData source directory missing, skip source=%s"), *SourceDirectory);
		return 0;
	}

	//.umap与 .uasset都要收：地图不是资产扩展名，单独扫一遍
	//第6参bClearFileNames必须显式传false，默认true会清掉上一轮 *.uasset的结果
	TArray<FString> SourceFiles;
	IFileManager::Get().FindFilesRecursive(SourceFiles, *SourceRootFullPath, TEXT("*.uasset"), true, false, false);
	IFileManager::Get().FindFilesRecursive(SourceFiles, *SourceRootFullPath, TEXT("*.umap"), true, false, false);

	int32 FailCount = 0;
	for (const FString& SourceFile : SourceFiles)
	{
		const FString OldPackageName = FPackageName::FilenameToLongPackageName(SourceFile);
		const FString OldAssetName = FPackageName::GetShortName(OldPackageName);
		const FString TargetAssetName = ResolveTargetAssetName(OldAssetName);

		//保留源目录下的子结构（如Maps/Test/Shared/Scene）
		FString RelativeDirectory = FPackageName::GetLongPackagePath(OldPackageName);
		RelativeDirectory.RemoveFromStart(SourceDirectory);
		const FString TargetDirectoryOfAsset = TargetDirectory + RelativeDirectory;
		const FString NewPackageName = TargetDirectoryOfAsset / TargetAssetName;

		//幂等：目标已存在且源已不存在，说明上一轮已经迁移完成
		if (FPackageName::DoesPackageExist(NewPackageName) && !FPackageName::DoesPackageExist(OldPackageName))
		{
			++OutSkippedCount;
			continue;
		}

		UObject* Asset = LoadObject<UObject>(nullptr, *OldPackageName);
		if (!Asset)
		{
			print(Core, Error, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::CollectRenameData load failed package=%s"), *OldPackageName);
			++FailCount;
			continue;
		}

		OutRenameData.Emplace(Asset, TargetDirectoryOfAsset, TargetAssetName);
		OutOldPackageNames.Add(OldPackageName);
		print(Core, Display, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::CollectRenameData queue %s -> %s"),
			*OldPackageName, *NewPackageName);
	}

	return FailCount;
}
//*******************************************************************迁移数据收集*******************************************************************//


//*******************************************************************落盘与引用修复*******************************************************************//
bool UCleanSoftTissueBattleAssetMigrationCommandlet::SavePackageOfAsset(UObject* Asset) const
{
	UPackage* Package = Asset ? Asset->GetOutermost() : nullptr;
	if (!Package)
	{
		print(Core, Error, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::SavePackageOfAsset package unavailable"));
		return false;
	}

	//地图保存在 .umap，其余资产在 .uasset，扩展名必须按包内容判断
	const FString Extension = Package->ContainsMap() ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension();
	const FString FileName = FPackageName::LongPackageNameToFilename(Package->GetName(), Extension);

	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.Error = GError;

	const bool bSaved = UPackage::SavePackage(Package, nullptr, *FileName, SaveArgs);
	//日志级别不能走三元表达式：print宏要求Level是字面枚举名
	if (bSaved)
	{
		print(Core, Display, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::SavePackageOfAsset %s -> OK"), *Package->GetName());
	}
	else
	{
		print(Core, Error, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::SavePackageOfAsset %s -> FAIL"), *Package->GetName());
	}
	return bSaved;
}

void UCleanSoftTissueBattleAssetMigrationCommandlet::FixupRedirectors(const TArray<FString>& OldPackageNames) const
{
	if (OldPackageNames.Num() == 0)
	{
		return;
	}

	//重命名会在旧路径留下重定向器，把它们收集起来交给AssetTools修复引用方
	TArray<UObjectRedirector*> Redirectors;
	for (const FString& OldPackageName : OldPackageNames)
	{
		UObjectRedirector* Redirector = Cast<UObjectRedirector>(LoadObject<UObject>(nullptr, *OldPackageName));
		if (Redirector)
		{
			Redirectors.Add(Redirector);
		}
	}

	if (Redirectors.Num() == 0)
	{
		print(Core, Display, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::FixupRedirectors no redirector left, nothing to fix"));
		return;
	}

	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
	AssetTools.FixupReferencers(Redirectors, false);
	print(Core, Display, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::FixupRedirectors fixed=%d"), Redirectors.Num());
}

#else //非编辑器target：占位实现（类在所有target都声明，满足UHT生成的构造调用）

UCleanSoftTissueBattleAssetMigrationCommandlet::UCleanSoftTissueBattleAssetMigrationCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
	ShowErrorCount = true;
}

int32 UCleanSoftTissueBattleAssetMigrationCommandlet::Main(const FString& Params)
{
	print(Core, Error, TEXT("UCleanSoftTissueBattleAssetMigrationCommandlet::Main editor-only commandlet, unavailable on this target"));
	return 1;
}

#endif
//*******************************************************************落盘与引用修复*******************************************************************//
