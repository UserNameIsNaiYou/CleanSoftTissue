#include "Z_Editor/CleanSoftTissueAssetSetupCommandlet.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"

#if WITH_EDITOR

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AutomatedAssetImportData.h"
#include "Base/Core/CleanSoftTissueGameMode.h"
#include "Base/Core/CleanSoftTissuePlayerController.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "Base/Support/UI/CleanSoftTissueUITypes.h"
#include "Base/Core/Unit/Character/CleanSoftTissueEnemyCharacter.h"
#include "Base/Core/Unit/Character/CleanSoftTissueFriendlyCharacter.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Core/Unit/Pet/CleanSoftTissuePet.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "GameFramework/WorldSettings.h"
#include "Factories/BlueprintFactory.h"
#include "Factories/DataAssetFactory.h"
#include "Gameplay/Battle/CleanSoftTissueScenarioBattle.h"
#include "Gameplay/XunDao/UI/XunDaoWidgetBase.h"
#include "UnLuaInterface.h"
#include "Gameplay/Default/CleanSoftTissueScenarioDefault.h"
#include "GameplayTagContainer.h"
#include "IAssetTools.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "SpineAtlasAsset.h"
#include "SpineSkeletonAnimationComponent.h"
#include "SpineSkeletonDataAsset.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

namespace
{
	//核心配置资产路径（蓝图只做配置不写逻辑）
	const TCHAR* GameModeBlueprintPath = TEXT("/Game/Blueprints/Core/CleanSoftTissue_GameMode_Base.CleanSoftTissue_GameMode_Base");
	const TCHAR* PlayerControllerBlueprintPath = TEXT("/Game/Blueprints/Core/CleanSoftTissue_PlayerController_Base.CleanSoftTissue_PlayerController_Base");
	const TCHAR* DefaultScenarioBlueprintPath = TEXT("/Game/Blueprints/Gameplay/Default/BP_CleanSoftTissueScenarioDefault.BP_CleanSoftTissueScenarioDefault");
	const TCHAR* BattleScenarioBlueprintPath = TEXT("/Game/Blueprints/Gameplay/Test/BP_CleanSoftTissueScenarioBattle.BP_CleanSoftTissueScenarioBattle");
	const TCHAR* UIListDataTablePath = TEXT("/Game/Data/UIList.UIList");
	const TCHAR* SpineRegistryAssetPath = TEXT("/Game/Data/DA_BattleSpineRegistry.DA_BattleSpineRegistry");
	const TCHAR* FriendlyUnitBlueprintPath = TEXT("/Game/Blueprints/Unit/BP_CleanSoftTissueFriendlyCharacter.BP_CleanSoftTissueFriendlyCharacter");
	const TCHAR* EnemyUnitBlueprintPath = TEXT("/Game/Blueprints/Unit/BP_CleanSoftTissueEnemyCharacter.BP_CleanSoftTissueEnemyCharacter");
	const TCHAR* PetUnitBlueprintPath = TEXT("/Game/Blueprints/Unit/BP_CleanSoftTissuePet.BP_CleanSoftTissuePet");

	void LogSetupMessage(const FString& Message)
	{
		print(Core, Display, TEXT("UCleanSoftTissueAssetSetupCommandlet::Main %s"), *Message);
	}

	//加载已有蓝图资产
	UBlueprint* LoadBlueprintAsset(const FString& ObjectPath)
	{
		return Cast<UBlueprint>(StaticLoadObject(UBlueprint::StaticClass(), nullptr, *ObjectPath));
	}

	//加载或新建全局唯一的Spine总表DataAsset(DA_BattleSpineRegistry)
	UCleanSoftTissueSpineRegistryAsset* LoadOrCreateSpineRegistryAsset()
	{
		if (UCleanSoftTissueSpineRegistryAsset* Existing = LoadObject<UCleanSoftTissueSpineRegistryAsset>(nullptr, SpineRegistryAssetPath))
		{
			return Existing;
		}

		FString PackageName;
		FString AssetName;
		if (!FString(SpineRegistryAssetPath).Split(TEXT("."), &PackageName, &AssetName))
		{
			return nullptr;
		}

		UPackage* Package = CreatePackage(*PackageName);
		if (!Package)
		{
			return nullptr;
		}

		UDataAssetFactory* Factory = NewObject<UDataAssetFactory>();
		Factory->DataAssetClass = UCleanSoftTissueSpineRegistryAsset::StaticClass();
		UObject* CreatedObject = Factory->FactoryCreateNew(UCleanSoftTissueSpineRegistryAsset::StaticClass(),
			Package, FName(*AssetName), RF_Public | RF_Standalone, nullptr, GWarn);
		UCleanSoftTissueSpineRegistryAsset* RegistryAsset = Cast<UCleanSoftTissueSpineRegistryAsset>(CreatedObject);
		if (RegistryAsset)
		{
			FAssetRegistryModule::AssetCreated(RegistryAsset);
			LogSetupMessage(FString::Printf(TEXT("created spine registry asset=%s"), SpineRegistryAssetPath));
		}
		return RegistryAsset;
	}

	//加载或新建指定父类的纯配置壳蓝图
	UBlueprint* LoadOrCreateBlueprintAsset(const FString& ObjectPath, UClass* ParentClass)
	{
		if (!ParentClass)
		{
			return nullptr;
		}
		if (UBlueprint* Existing = LoadBlueprintAsset(ObjectPath))
		{
			return Existing;
		}

		FString PackageName;
		FString AssetName;
		if (!ObjectPath.Split(TEXT("."), &PackageName, &AssetName))
		{
			return nullptr;
		}

		UPackage* Package = CreatePackage(*PackageName);
		if (!Package)
		{
			return nullptr;
		}

		UBlueprintFactory* Factory = NewObject<UBlueprintFactory>();
		Factory->ParentClass = ParentClass;
		UObject* CreatedObject = Factory->FactoryCreateNew(UBlueprint::StaticClass(),
			Package, FName(*AssetName), RF_Public | RF_Standalone, nullptr, GWarn);
		UBlueprint* Blueprint = Cast<UBlueprint>(CreatedObject);
		if (Blueprint)
		{
			FAssetRegistryModule::AssetCreated(Blueprint);
			LogSetupMessage(FString::Printf(TEXT("created blueprint asset=%s"), *ObjectPath));
		}
		return Blueprint;
	}

	//校正蓝图父类，确保配置属性存在
	bool EnsureBlueprintParentClass(UBlueprint* Blueprint, UClass* ExpectedParentClass, const FString& AssetName)
	{
		if (!Blueprint || !ExpectedParentClass)
		{
			return false;
		}
		if (Blueprint->ParentClass && Blueprint->ParentClass->IsChildOf(ExpectedParentClass))
		{
			return true;
		}
		LogSetupMessage(FString::Printf(TEXT("fixing parent class asset=%s old=%s new=%s"),
			*AssetName,
			Blueprint->ParentClass ? *Blueprint->ParentClass->GetName() : TEXT("null"),
			*ExpectedParentClass->GetName()));
		Blueprint->ParentClass = ExpectedParentClass;
		FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::None);
		return Blueprint->ParentClass && Blueprint->ParentClass->IsChildOf(ExpectedParentClass);
	}

	//给固定Unit配置壳蓝图挂入全局唯一的DA_BattleSpineRegistry总表
	bool ConfigureUnitBlueprint(UBlueprint* Blueprint, UCleanSoftTissueSpineRegistryAsset* RegistryAsset)
	{
		if (!Blueprint || !Blueprint->GeneratedClass || !RegistryAsset)
		{
			return false;
		}
		ACleanSoftTissueUnit* UnitDefault = Cast<ACleanSoftTissueUnit>(Blueprint->GeneratedClass->GetDefaultObject());
		UCleanSoftTissueUnitVisualComponent* VisualDefault = UnitDefault ? UnitDefault->GetVisualComponent() : nullptr;
		if (!VisualDefault)
		{
			return false;
		}
		VisualDefault->SpineRegistry = RegistryAsset;
		UnitDefault->PostEditChange();
		FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::None);
		return Blueprint->Status != BS_Error;
	}

	//导入一组Spine4.3骨骼与图集文件到指定/Game目录并校验运行时解析正常
	bool ImportSpinePairAsset(const FString& SpineFolderName, const FString& TargetContentPath,
		USpineSkeletonDataAsset*& OutSkeletonAsset, USpineAtlasAsset*& OutAtlasAsset, TArray<UObject*>& OutAssetsToSave)
	{
		OutSkeletonAsset = nullptr;
		OutAtlasAsset = nullptr;

		const FString RawDir = FPaths::ConvertRelativePathToFull(
			FPaths::Combine(FPaths::ProjectDir(), TEXT(".."), TEXT("pipeline/out/spine43"), SpineFolderName));
		const FString AtlasSourcePath = FPaths::Combine(RawDir, SpineFolderName + TEXT("-atlas.atlas"));
		const FString SkeletonSourcePath = FPaths::Combine(RawDir, SpineFolderName + TEXT("-data.json"));
		if (!FPaths::FileExists(AtlasSourcePath) || !FPaths::FileExists(SkeletonSourcePath))
		{
			LogSetupMessage(FString::Printf(TEXT("error: spine43 source files missing dir=%s"), *RawDir));
			return false;
		}

		FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"));

		//先无头导入图集（会自动导入atlasPages里的PNG贴图），再导入骨骼JSON（使用不同后缀避免包名冲突）
		UAutomatedAssetImportData* ImportData = NewObject<UAutomatedAssetImportData>();
		ImportData->bReplaceExisting = true;
		ImportData->bSkipReadOnly = false;
		ImportData->DestinationPath = TargetContentPath;
		ImportData->Filenames = { AtlasSourcePath, SkeletonSourcePath };

		const TArray<UObject*> ImportedObjects = AssetToolsModule.Get().ImportAssetsAutomated(ImportData);
		for (UObject* ImportedObject : ImportedObjects)
		{
			if (USpineAtlasAsset* Atlas = Cast<USpineAtlasAsset>(ImportedObject))
			{
				OutAtlasAsset = Atlas;
			}
			else if (USpineSkeletonDataAsset* Skeleton = Cast<USpineSkeletonDataAsset>(ImportedObject))
			{
				OutSkeletonAsset = Skeleton;
			}
		}

		if (!OutAtlasAsset)
		{
			const FString AtlasObjectPath = FString::Printf(TEXT("%s/%s-atlas.%s-atlas"),
				*TargetContentPath, *SpineFolderName, *SpineFolderName);
			OutAtlasAsset = LoadObject<USpineAtlasAsset>(nullptr, *AtlasObjectPath);
		}
		if (!OutSkeletonAsset)
		{
			const FString SkeletonObjectPath = FString::Printf(TEXT("%s/%s-data.%s-data"),
				*TargetContentPath, *SpineFolderName, *SpineFolderName);
			OutSkeletonAsset = LoadObject<USpineSkeletonDataAsset>(nullptr, *SkeletonObjectPath);
		}

		if (!OutAtlasAsset || !OutSkeletonAsset)
		{
			LogSetupMessage(FString::Printf(TEXT("error: import spine pair failed name=%s"), *SpineFolderName));
			return false;
		}

		spine::Atlas* NativeAtlas = OutAtlasAsset->GetAtlas();
		spine::SkeletonData* NativeSkeleton = NativeAtlas ? OutSkeletonAsset->GetSkeletonData(NativeAtlas) : nullptr;
		if (!NativeAtlas || !NativeSkeleton || OutAtlasAsset->atlasPages.Num() == 0 || !OutAtlasAsset->atlasPages[0])
		{
			LogSetupMessage(FString::Printf(TEXT("error: spine native validation failed name=%s"), *SpineFolderName));
			return false;
		}

		for (UTexture2D* PageTexture : OutAtlasAsset->atlasPages)
		{
			if (PageTexture)
			{
				OutAssetsToSave.AddUnique(PageTexture);
			}
		}
		OutAssetsToSave.AddUnique(OutAtlasAsset);
		OutAssetsToSave.AddUnique(OutSkeletonAsset);

		LogSetupMessage(FString::Printf(TEXT("spine imported name=%s bones=%d anims=%d pages=%d"),
			*SpineFolderName, OutSkeletonAsset->Bones.Num(), OutSkeletonAsset->Animations.Num(), OutAtlasAsset->atlasPages.Num()));
		return true;
	}

	//向Spine总表写入一条骨骼标签映射条目
	void SetSpineRegistryEntry(UCleanSoftTissueSpineRegistryAsset* RegistryAsset, const TCHAR* TagName,
		USpineSkeletonDataAsset* SkeletonAsset, USpineAtlasAsset* AtlasAsset, float VisualScale)
	{
		if (!RegistryAsset || !SkeletonAsset || !AtlasAsset)
		{
			return;
		}
		const FGameplayTag SpineTag = FGameplayTag::RequestGameplayTag(FName(TagName), false);
		if (!SpineTag.IsValid())
		{
			LogSetupMessage(FString::Printf(TEXT("warning: spine gameplay tag missing tag=%s"), TagName));
			return;
		}
		FUnitSpineAssetEntry Entry;
		Entry.SkeletonDataAsset = TSoftObjectPtr<UObject>(SkeletonAsset);
		Entry.AtlasDataAsset = TSoftObjectPtr<UObject>(AtlasAsset);
		Entry.VisualScale = VisualScale;
		RegistryAsset->SpineAssetMap.Add(SpineTag, Entry);
	}

	//重新编译玩法蓝图
	bool ConfigureScenarioBlueprint(UBlueprint* ScenarioBlueprint)
	{
		if (!ScenarioBlueprint || !ScenarioBlueprint->GeneratedClass)
		{
			return false;
		}

		FKismetEditorUtilities::CompileBlueprint(ScenarioBlueprint, EBlueprintCompileOptions::None);
		return ScenarioBlueprint->Status != BS_Error;
	}

	//把GameMode启动玩法切换为Scenario.XunDao，并只注册寻道挂机主玩法
	bool ConfigureGameModeBlueprint(UBlueprint* Blueprint, UBlueprint* DefaultScenarioBlueprint, UBlueprint* BattleScenarioBlueprint)
	{
		if (!Blueprint || !Blueprint->GeneratedClass)
		{
			return false;
		}
		UObject* Cdo = Blueprint->GeneratedClass->GetDefaultObject();

		//主形态即寻道挂机，启动玩法固定为Scenario.XunDao
		if (FStructProperty* TagProperty = CastField<FStructProperty>(Cdo->GetClass()->FindPropertyByName(TEXT("StartupScenarioTag"))))
		{
			FGameplayTag* TagValue = TagProperty->ContainerPtrToValuePtr<FGameplayTag>(Cdo);
			*TagValue = FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.XunDao")));
		}
		else
		{
			LogSetupMessage(TEXT("error: StartupScenarioTag property missing on GameMode CDO"));
			return false;
		}

		FMapProperty* MapProperty = CastField<FMapProperty>(Cdo->GetClass()->FindPropertyByName(TEXT("ScenarioClassTable")));
		if (!MapProperty)
		{
			LogSetupMessage(TEXT("error: ScenarioClassTable property missing on GameMode CDO"));
			return false;
		}
		void* MapPtr = MapProperty->ContainerPtrToValuePtr<void>(Cdo);
		FScriptMapHelper MapHelper(MapProperty, MapPtr);
		MapHelper.EmptyValues();

		UClass* XunDaoScenarioClass = StaticLoadClass(ACleanSoftTissueScenarioBase::StaticClass(), nullptr,
			TEXT("/Script/CleanSoftTissue.XunDaoScenario"));
		if (!XunDaoScenarioClass)
		{
			LogSetupMessage(TEXT("error: XunDaoScenario class not found"));
			return false;
		}
		FGameplayTag XunDaoKey = FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.XunDao")));
		TSubclassOf<ACleanSoftTissueScenarioBase> XunDaoValue = XunDaoScenarioClass;
		MapHelper.AddPair(&XunDaoKey, &XunDaoValue);

		//默认展示玩法保留注册，供非战斗展示与骨骼验证使用，但不再作为启动玩法
		UClass* DefaultScenarioClass = (DefaultScenarioBlueprint && DefaultScenarioBlueprint->GeneratedClass)
			? static_cast<UClass*>(DefaultScenarioBlueprint->GeneratedClass)
			: ACleanSoftTissueScenarioDefault::StaticClass();
		FGameplayTag DefaultKey = FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Default")));
		TSubclassOf<ACleanSoftTissueScenarioBase> DefaultValue = DefaultScenarioClass;
		MapHelper.AddPair(&DefaultKey, &DefaultValue);

		Cdo->PostEditChange();
		return true;
	}

	//校对PlayerController蓝图，UIListPath已迁入UISubsystem时按可选属性兼容处理
	bool ConfigurePlayerControllerBlueprint(UBlueprint* Blueprint)
	{
		if (!Blueprint || !Blueprint->GeneratedClass)
		{
			return false;
		}
		UObject* Cdo = Blueprint->GeneratedClass->GetDefaultObject();
		if (FStrProperty* PathProperty = CastField<FStrProperty>(Cdo->GetClass()->FindPropertyByName(TEXT("UIListPath"))))
		{
			FString* PathValue = PathProperty->ContainerPtrToValuePtr<FString>(Cdo);
			*PathValue = TEXT("/Game/Data/UIList.UIList");
			Cdo->PostEditChange();
		}
		else
		{
			LogSetupMessage(TEXT("UIListPath managed by UCleanSoftTissueUISubsystem, PlayerController parent verified"));
		}
		return true;
	}

	//重建UIList数据表：保留主界面MainShell，战斗界面hud与编辑器调试面板GM
	bool RebuildUIListDataTable()
	{
		UDataTable* DataTable = Cast<UDataTable>(StaticLoadObject(UDataTable::StaticClass(), nullptr, UIListDataTablePath));
		if (!DataTable)
		{
			LogSetupMessage(TEXT("error: UIList datatable load failed"));
			return false;
		}
		if (!DataTable->RowStruct)
		{
			DataTable->RowStruct = FUIListRow::StaticStruct();
			LogSetupMessage(TEXT("row struct was missing, assigned FUIListRow"));
		}

		struct FUIListEntry { FString Key; FString WidgetClassPath; int32 ZOrder; };
		const FUIListEntry Entries[] = {
			{ TEXT("MainShell"), TEXT("/Game/UserWidget/Main/WBP_MainShell.WBP_MainShell_C"), 50 },
			{ TEXT("XunDaoHud"), TEXT("/Game/UserWidget/XunDao/WBP_XunDaoHud.WBP_XunDaoHud_C"), 60 },
			{ TEXT("XunDaoGacha"), TEXT("/Game/UserWidget/XunDao/WBP_XunDaoGacha.WBP_XunDaoGacha_C"), 70 },
			{ TEXT("XunDaoEquip"), TEXT("/Game/UserWidget/XunDao/WBP_XunDaoEquip.WBP_XunDaoEquip_C"), 70 },
			{ TEXT("XunDaoSkill"), TEXT("/Game/UserWidget/XunDao/WBP_XunDaoSkill.WBP_XunDaoSkill_C"), 70 },
			{ TEXT("XunDaoArt"), TEXT("/Game/UserWidget/XunDao/WBP_XunDaoArt.WBP_XunDaoArt_C"), 70 },
			{ TEXT("XunDaoPet"), TEXT("/Game/UserWidget/XunDao/WBP_XunDaoPet.WBP_XunDaoPet_C"), 70 },
			{ TEXT("XunDaoMonsterDetail"), TEXT("/Game/UserWidget/XunDao/WBP_XunDaoMonsterDetail.WBP_XunDaoMonsterDetail_C"), 90 },
			{ TEXT("XunDaoBattleReport"), TEXT("/Game/UserWidget/XunDao/WBP_XunDaoBattleReport.WBP_XunDaoBattleReport_C"), 90 },
			{ TEXT("XunDaoEquipDecision"), TEXT("/Game/UserWidget/XunDao/WBP_XunDaoEquipDecision.WBP_XunDaoEquipDecision_C"), 90 },
			{ TEXT("XunDaoMail"), TEXT("/Game/UserWidget/XunDao/WBP_XunDaoMail.WBP_XunDaoMail_C"), 90 },
			{ TEXT("GM"),        TEXT("/Game/UserWidget/Dev/WBP_GM.WBP_GM_C"),                  99 },
		};

		DataTable->EmptyTable();
		for (const FUIListEntry& Entry : Entries)
		{
			FUIListRow Row;
			Row.Path = TSoftClassPtr<UUserWidget>(FSoftObjectPath(Entry.WidgetClassPath));
			Row.ZOrder = Entry.ZOrder;
			DataTable->AddRow(FName(*Entry.Key), Row);
		}
		DataTable->PostEditChange();

		LogSetupMessage(FString::Printf(TEXT("UIList rebuilt rows=%d"), static_cast<int32>(UE_ARRAY_COUNT(Entries))));
		return true;
	}

	//保存指定资产包
	bool SaveObjectPackage(UObject* AssetObject)
	{
		if (!AssetObject)
		{
			return false;
		}
		UPackage* Package = AssetObject->GetOutermost();
		if (!Package)
		{
			return false;
		}
		const FString FileName = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		SaveArgs.Error = GError;
		const bool bSaved = UPackage::SavePackage(Package, nullptr, *FileName, SaveArgs);
		LogSetupMessage(FString::Printf(TEXT("save %s -> %s"), *Package->GetName(), bSaved ? TEXT("OK") : TEXT("FAIL")));
		return bSaved;
	}

	//在临时World中端到端冒烟验证默认玩法加载Spine4.3骨骼，播放非循环动画与播完回调
	bool VerifyDefaultScenarioSpineSmoke(UBlueprint* DefaultScenarioBlueprint)
	{
		if (!DefaultScenarioBlueprint || !DefaultScenarioBlueprint->GeneratedClass)
		{
			LogSetupMessage(TEXT("error: smoke test missing default scenario blueprint"));
			return false;
		}

		UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestWorld)
		{
			LogSetupMessage(TEXT("error: smoke test create world failed"));
			return false;
		}
		TestWorld->InitializeActorsForPlay(FURL());
		//无GameMode的临时测试World需显式触发WorldSettings::NotifyBeginPlay，使World::HasBegunPlay与真实PIE一致
		if (AWorldSettings* WorldSettings = TestWorld->GetWorldSettings())
		{
			WorldSettings->NotifyBeginPlay();
		}
		TestWorld->BeginPlay();

		//统一按UE标准顺序结束临时World生命周期，避免Water等引擎Actor遗留PhysScene回调导致退出GC崩溃
		auto TeardownSmokeWorld = [](UWorld* WorldToDestroy)
		{
			if (!WorldToDestroy)
			{
				return;
			}
			WorldToDestroy->EndPlay(EEndPlayReason::Destroyed);
			WorldToDestroy->DestroyWorld(false);
			CollectGarbage(RF_NoFlags);
		};

		FActorSpawnParameters SpawnParameters;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACleanSoftTissueScenarioDefault* Scenario = TestWorld->SpawnActor<ACleanSoftTissueScenarioDefault>(
			DefaultScenarioBlueprint->GeneratedClass, SpawnParameters);
		if (!Scenario)
		{
			TeardownSmokeWorld(TestWorld);
			LogSetupMessage(TEXT("error: smoke test spawn default scenario failed"));
			return false;
		}

		Scenario->OnEnter();
		ACleanSoftTissueUnit* Unit = Scenario->GetShowcaseUnit();
		UCleanSoftTissueUnitVisualComponent* Visual = Unit ? Unit->GetVisualComponent() : nullptr;
		if (!Unit || !Visual || !Visual->HasLoadedSpineAsset())
		{
			Scenario->OnExit(TEXT("SmokeFail"));
			TeardownSmokeWorld(TestWorld);
			LogSetupMessage(TEXT("error: smoke test showcase unit failed to load spine asset"));
			return false;
		}

		TArray<FName> AnimNames;
		Visual->GetAvailableAnimationNames(AnimNames);
		const bool bHasIdle = AnimNames.Contains(FName(TEXT("idle")));
		const bool bHasAttack = AnimNames.Contains(FName(TEXT("attack")));

		FName CompletedAnim = NAME_None;
		Visual->OnAnimationFinished.AddLambda([&CompletedAnim](FName FinishedAnim)
		{
			CompletedAnim = FinishedAnim;
		});

		const bool bPlayed = Scenario->PlayShowcaseAnimation(FName(TEXT("attack")), false);
		for (int32 StepIndex = 0; StepIndex < 60 && CompletedAnim.IsNone(); ++StepIndex)
		{
			//Commandlet中无主循环递增GFrameCounter，必须手动推进帧号否则FTickTaskManager会因TickVisitedGFrameCounter==0跳过全部组件Tick
			++GFrameCounter;
			TestWorld->Tick(LEVELTICK_All, 0.1f);
		}

		//验证非循环动作attack播完后已自动切回循环待机idle
		FName PostCompleteTrackAnim = NAME_None;
		if (USpineSkeletonAnimationComponent* SpineAnimComp = Unit->FindComponentByClass<USpineSkeletonAnimationComponent>())
		{
			UTrackEntry* Track0 = SpineAnimComp->GetTrack(0);
			if (Track0 && Track0->isValidAnimation())
			{
				PostCompleteTrackAnim = FName(*Track0->getAnimationName());
			}
		}

		const ECleanSoftTissueUnitFacing BeforeFacing = Visual->GetCurrentFacing();
		Scenario->FlipShowcaseFacing();
		const ECleanSoftTissueUnitFacing AfterFacing = Visual->GetCurrentFacing();

		Scenario->OnExit(TEXT("SmokeComplete"));
		TeardownSmokeWorld(TestWorld);

		const bool bReturnedToIdle = PostCompleteTrackAnim == FName(TEXT("idle"));
		const bool bFacingFlipped = BeforeFacing != AfterFacing;
		const bool bPassed = bHasIdle && bHasAttack && bPlayed && CompletedAnim == FName(TEXT("attack"))
			&& bReturnedToIdle && bFacingFlipped;
		LogSetupMessage(FString::Printf(TEXT("default scenario spine smoke ok=%d animCount=%d hasIdle=%d hasAttack=%d played=%d completed=%s postTrack=%s flipped=%d"),
			bPassed ? 1 : 0, AnimNames.Num(), bHasIdle ? 1 : 0, bHasAttack ? 1 : 0,
			bPlayed ? 1 : 0, *CompletedAnim.ToString(), *PostCompleteTrackAnim.ToString(), bFacingFlipped ? 1 : 0));
		return bPassed;
	}

	//战斗资源包批导模式的固定约定路径，全部相对工程目录
	const TCHAR* BattlePackSpine43Root = TEXT("Saved/ImportStaging/spine43");
	const TCHAR* BattlePackCsvRoot = TEXT("Config/Csv");

	//从指定源目录导入一对Spine4.3骨骼与图集资产
	bool ImportSpinePairAssetFromDir(const FString& SourceDir, const FString& SpineFolderName,
		const FString& TargetContentPath, USpineSkeletonDataAsset*& OutSkeletonAsset,
		USpineAtlasAsset*& OutAtlasAsset, TArray<UObject*>& OutAssetsToSave)
	{
		OutSkeletonAsset = nullptr;
		OutAtlasAsset = nullptr;

		const FString AtlasSourcePath = FPaths::Combine(SourceDir, SpineFolderName + TEXT("-atlas.atlas"));
		const FString SkeletonSourcePath = FPaths::Combine(SourceDir, SpineFolderName + TEXT("-data.json"));
		if (!FPaths::FileExists(AtlasSourcePath) || !FPaths::FileExists(SkeletonSourcePath))
		{
			LogSetupMessage(FString::Printf(TEXT("error: battlepack spine files missing name=%s"), *SpineFolderName));
			return false;
		}

		FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"));
		UAutomatedAssetImportData* ImportData = NewObject<UAutomatedAssetImportData>();
		ImportData->bReplaceExisting = true;
		ImportData->bSkipReadOnly = false;
		ImportData->DestinationPath = TargetContentPath;
		ImportData->Filenames = { AtlasSourcePath, SkeletonSourcePath };

		const TArray<UObject*> ImportedObjects = AssetToolsModule.Get().ImportAssetsAutomated(ImportData);
		for (UObject* ImportedObject : ImportedObjects)
		{
			if (USpineAtlasAsset* Atlas = Cast<USpineAtlasAsset>(ImportedObject))
			{
				OutAtlasAsset = Atlas;
			}
			else if (USpineSkeletonDataAsset* Skeleton = Cast<USpineSkeletonDataAsset>(ImportedObject))
			{
				OutSkeletonAsset = Skeleton;
			}
		}

		if (!OutAtlasAsset)
		{
			OutAtlasAsset = LoadObject<USpineAtlasAsset>(nullptr, *FString::Printf(TEXT("%s/%s-atlas.%s-atlas"),
				*TargetContentPath, *SpineFolderName, *SpineFolderName));
		}
		if (!OutSkeletonAsset)
		{
			OutSkeletonAsset = LoadObject<USpineSkeletonDataAsset>(nullptr, *FString::Printf(TEXT("%s/%s-data.%s-data"),
				*TargetContentPath, *SpineFolderName, *SpineFolderName));
		}
		if (!OutAtlasAsset || !OutSkeletonAsset)
		{
			LogSetupMessage(FString::Printf(TEXT("error: battlepack spine import failed name=%s"), *SpineFolderName));
			return false;
		}

		for (UTexture2D* PageTexture : OutAtlasAsset->atlasPages)
		{
			if (PageTexture)
			{
				OutAssetsToSave.AddUnique(PageTexture);
			}
		}
		OutAssetsToSave.AddUnique(OutAtlasAsset);
		OutAssetsToSave.AddUnique(OutSkeletonAsset);
		LogSetupMessage(FString::Printf(TEXT("battlepack spine imported name=%s anims=%d"),
			*SpineFolderName, OutSkeletonAsset->Animations.Num()));
		return true;
	}

	//按CSV重建一张DataTable，行结构必须与CSV列完全对应
	bool RebuildDataTableFromCsv(const FString& CsvRelativePath, const FString& ObjectPath,
		UScriptStruct* RowStruct, TArray<UObject*>& OutAssetsToSave)
	{
		const FString CsvFullPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), CsvRelativePath));
		if (!FPaths::FileExists(CsvFullPath))
		{
			LogSetupMessage(FString::Printf(TEXT("error: csv missing %s"), *CsvFullPath));
			return false;
		}

		FString CsvText;
		if (!FFileHelper::LoadFileToString(CsvText, *CsvFullPath))
		{
			LogSetupMessage(FString::Printf(TEXT("error: csv read failed %s"), *CsvFullPath));
			return false;
		}

		UDataTable* Table = LoadObject<UDataTable>(nullptr, *ObjectPath);
		if (!Table)
		{
			const FString PackageName = FPackageName::ObjectPathToPackageName(ObjectPath);
			const FString AssetName = FPackageName::ObjectPathToObjectName(ObjectPath);
			UPackage* Package = CreatePackage(*PackageName);
			Table = NewObject<UDataTable>(Package, *AssetName, RF_Public | RF_Standalone | RF_Transactional);
			FAssetRegistryModule::AssetCreated(Table);
		}
		if (!Table || !RowStruct)
		{
			LogSetupMessage(FString::Printf(TEXT("error: datatable open failed %s"), *ObjectPath));
			return false;
		}

		Table->RowStruct = RowStruct;
		Table->EmptyTable();
		const TArray<FString> Problems = Table->CreateTableFromCSVString(CsvText);
		if (!Problems.IsEmpty())
		{
			for (const FString& Problem : Problems)
			{
				LogSetupMessage(FString::Printf(TEXT("error: datatable csv problem %s -> %s"), *ObjectPath, *Problem));
			}
			return false;
		}
		const int32 RowCount = Table->GetRowMap().Num();
		if (RowCount == 0)
		{
			LogSetupMessage(FString::Printf(TEXT("error: datatable import produced no rows %s"), *ObjectPath));
			return false;
		}
		Table->PostEditChange();
		Table->MarkPackageDirty();
		OutAssetsToSave.AddUnique(Table);
		LogSetupMessage(FString::Printf(TEXT("datatable rebuilt %s rows=%d"), *ObjectPath, RowCount));
		return true;
	}

	//战斗资源包批导主流程：增量导入新增骨骼 -> 确保既有Spine总表映射与Unit.Spine.Pet回退 -> 重建五表
	int32 RunImportBattlePack()
	{
		int32 FailCount = 0;
		TArray<UObject*> AssetsToSave;

		UCleanSoftTissueSpineRegistryAsset* RegistryAsset = LoadOrCreateSpineRegistryAsset();
		if (!RegistryAsset)
		{
			LogSetupMessage(TEXT("error: battlepack spine registry creation failed"));
			return 1;
		}

		//四类骨骼的目标Content目录与标签前缀，主角骨骼同时登记友方与敌方默认外观
		struct FSpineCategory
		{
			const TCHAR* SourceFolder;
			const TCHAR* TargetContentRoot;
			const TCHAR* TagPrefix;
			bool bStripFirstCharacter;
		};
		const FSpineCategory Categories[] = {
			{ TEXT("players"), TEXT("/Game/Art/spines/players"), TEXT("Unit.Spine.Character."), false },
			{ TEXT("pets"), TEXT("/Game/Art/spines/pets"), TEXT("Unit.Spine.Pet."), false },
			{ TEXT("monsters"), TEXT("/Game/Art/spines/monsters"), TEXT("Unit.Spine.Monster."), false },
			{ TEXT("effects"), TEXT("/Game/Art/spines/effects"), TEXT("Unit.Spine.Effect."), true },
		};

		USpineSkeletonDataAsset* PlayerSkeleton = LoadObject<USpineSkeletonDataAsset>(nullptr,
			TEXT("/Game/Art/spines/players/Friendly-data.Friendly-data"));
		USpineAtlasAsset* PlayerAtlas = LoadObject<USpineAtlasAsset>(nullptr,
			TEXT("/Game/Art/spines/players/Friendly-atlas.Friendly-atlas"));
		USpineSkeletonDataAsset* PetDefaultSkeleton = LoadObject<USpineSkeletonDataAsset>(nullptr,
			TEXT("/Game/Art/spines/pets/P1110010-data.P1110010-data"));
		USpineAtlasAsset* PetDefaultAtlas = LoadObject<USpineAtlasAsset>(nullptr,
			TEXT("/Game/Art/spines/pets/P1110010-atlas.P1110010-atlas"));

		for (const FSpineCategory& Category : Categories)
		{
			const FString SourceRoot = FPaths::ConvertRelativePathToFull(
				FPaths::Combine(FPaths::ProjectDir(), BattlePackSpine43Root, Category.SourceFolder));
			TArray<FString> SkeletonDataFiles;
			IFileManager::Get().FindFiles(SkeletonDataFiles, *(SourceRoot / TEXT("*-data.json")), true, false);
			for (const FString& SkeletonDataFileName : SkeletonDataFiles)
			{
				//批导脚本输出扁平的 <name>-data.json，资源名由文件名反推
				const FString AssetName = FPaths::GetBaseFilename(SkeletonDataFileName).Replace(TEXT("-data"), TEXT(""));
				USpineSkeletonDataAsset* SkeletonAsset = nullptr;
				USpineAtlasAsset* AtlasAsset = nullptr;
				if (!ImportSpinePairAssetFromDir(SourceRoot, AssetName, Category.TargetContentRoot,
					SkeletonAsset, AtlasAsset, AssetsToSave))
				{
					++FailCount;
					continue;
				}
				const FString TagName = FString(Category.TagPrefix)
					+ (Category.bStripFirstCharacter ? AssetName.Mid(1) : AssetName);
				SetSpineRegistryEntry(RegistryAsset, *TagName, SkeletonAsset, AtlasAsset, 1.0f);
				if (FString(Category.SourceFolder) == TEXT("players"))
				{
					PlayerSkeleton = SkeletonAsset;
					PlayerAtlas = AtlasAsset;
				}
				if (AssetName == TEXT("P1110010"))
				{
					PetDefaultSkeleton = SkeletonAsset;
					PetDefaultAtlas = AtlasAsset;
				}
			}
		}

		//敌方默认外观与友方共用同一套主角骨骼，灵宠父级Unit.Spine.Pet作为通用回退骨骼
		if (PlayerSkeleton && PlayerAtlas)
		{
			SetSpineRegistryEntry(RegistryAsset, TEXT("Unit.Spine.Character.Friendly"), PlayerSkeleton, PlayerAtlas, 1.0f);
			SetSpineRegistryEntry(RegistryAsset, TEXT("Unit.Spine.Character.Enemy"), PlayerSkeleton, PlayerAtlas, 1.0f);
		}
		if (PetDefaultSkeleton && PetDefaultAtlas)
		{
			SetSpineRegistryEntry(RegistryAsset, TEXT("Unit.Spine.Pet"), PetDefaultSkeleton, PetDefaultAtlas, 1.0f);
			SetSpineRegistryEntry(RegistryAsset, TEXT("Unit.Spine.Pet.Fly"), PetDefaultSkeleton, PetDefaultAtlas, 1.0f);
		}
		RegistryAsset->PostEditChange();
		AssetsToSave.AddUnique(RegistryAsset);

		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Character_Import.csv"), BattlePackCsvRoot),
			TEXT("/Game/Data/DT_Character.DT_Character"), FCharacterConfigRow::StaticStruct(), AssetsToSave))
		{
			++FailCount;
		}
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Pet_Import.csv"), BattlePackCsvRoot),
			TEXT("/Game/Data/DT_Pet.DT_Pet"), FPetConfigRow::StaticStruct(), AssetsToSave))
		{
			++FailCount;
		}
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Trick_Import.csv"), BattlePackCsvRoot),
			TEXT("/Game/Data/DT_Trick.DT_Trick"), FTrickConfigRow::StaticStruct(), AssetsToSave))
		{
			++FailCount;
		}
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Occultism_Import.csv"), BattlePackCsvRoot),
			TEXT("/Game/Data/DT_Occultism.DT_Occultism"), FOccultismConfigRow::StaticStruct(), AssetsToSave))
		{
			++FailCount;
		}
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_BattleEffect_Import.csv"), BattlePackCsvRoot),
			TEXT("/Game/Data/DT_BattleEffect.DT_BattleEffect"), FBattleEffectConfigRow::StaticStruct(), AssetsToSave))
		{
			++FailCount;
		}
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Pill_Import.csv"), BattlePackCsvRoot),
			TEXT("/Game/Data/DT_Pill.DT_Pill"), FPillConfigRow::StaticStruct(), AssetsToSave))
		{
			++FailCount;
		}
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_DaoBody_Import.csv"), BattlePackCsvRoot),
			TEXT("/Game/Data/DT_DaoBody.DT_DaoBody"), FDaoBodyConfigRow::StaticStruct(), AssetsToSave))
		{
			++FailCount;
		}
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Floor_Import.csv"), BattlePackCsvRoot),
			TEXT("/Game/Data/DT_Floor.DT_Floor"), FXunDaoFloorConfigRow::StaticStruct(), AssetsToSave))
		{
			++FailCount;
		}
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Equipment_Import.csv"), BattlePackCsvRoot),
			TEXT("/Game/Data/DT_Equipment.DT_Equipment"), FXunDaoEquipmentBaseRow::StaticStruct(), AssetsToSave))
		{
			++FailCount;
		}
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_GachaPool_Import.csv"), BattlePackCsvRoot),
			TEXT("/Game/Data/DT_GachaPool.DT_GachaPool"), FXunDaoGachaPoolConfigRow::StaticStruct(), AssetsToSave))
		{
			++FailCount;
		}

		for (UObject* AssetToSave : AssetsToSave)
		{
			if (!SaveObjectPackage(AssetToSave))
			{
				++FailCount;
			}
		}
		return FailCount;
	}
}

//*******************************************************************生命周期*******************************************************************//
//构造资产配置命令
UCleanSoftTissueAssetSetupCommandlet::UCleanSoftTissueAssetSetupCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
	ShowErrorCount = true;
}

//统一创建与校对Spine总表，3个固定Unit配置蓝图，战斗玩法蓝图，核心GameMode与精简UIList
int32 UCleanSoftTissueAssetSetupCommandlet::Main(const FString& Params)
{
	//战斗资源包批导是独立模式，不参与原有UI与蓝图校对流程
	if (Params.Contains(TEXT("-ImportBattlePack")))
	{
		LogSetupMessage(TEXT("mode=ImportBattlePack"));
		const int32 BattlePackFailCount = RunImportBattlePack();
		LogSetupMessage(FString::Printf(TEXT("ImportBattlePack finished failCount=%d"), BattlePackFailCount));
		return BattlePackFailCount;
	}

	//面板父类修正模式：把寻道挂机十个面板统一挂到UXunDaoWidgetBase以建立Lua绑定
	if (Params.Contains(TEXT("-FixWidgetParent")))
	{
		LogSetupMessage(TEXT("mode=FixWidgetParent"));
		static const TCHAR* XunDaoWidgetPaths[] = {
			TEXT("/Game/UserWidget/XunDao/WBP_XunDaoHud.WBP_XunDaoHud"),
			TEXT("/Game/UserWidget/XunDao/WBP_XunDaoGacha.WBP_XunDaoGacha"),
			TEXT("/Game/UserWidget/XunDao/WBP_XunDaoEquip.WBP_XunDaoEquip"),
			TEXT("/Game/UserWidget/XunDao/WBP_XunDaoSkill.WBP_XunDaoSkill"),
			TEXT("/Game/UserWidget/XunDao/WBP_XunDaoArt.WBP_XunDaoArt"),
			TEXT("/Game/UserWidget/XunDao/WBP_XunDaoPet.WBP_XunDaoPet"),
			TEXT("/Game/UserWidget/XunDao/WBP_XunDaoMonsterDetail.WBP_XunDaoMonsterDetail"),
			TEXT("/Game/UserWidget/XunDao/WBP_XunDaoBattleReport.WBP_XunDaoBattleReport"),
			TEXT("/Game/UserWidget/XunDao/WBP_XunDaoEquipDecision.WBP_XunDaoEquipDecision"),
			TEXT("/Game/UserWidget/XunDao/WBP_XunDaoMail.WBP_XunDaoMail"),
		};
		int32 WidgetFailCount = 0;
		for (const TCHAR* WidgetPath : XunDaoWidgetPaths)
		{
			UBlueprint* WidgetBlueprint = LoadBlueprintAsset(WidgetPath);
			if (!WidgetBlueprint)
			{
				LogSetupMessage(FString::Printf(TEXT("error: widget missing %s"), WidgetPath));
				++WidgetFailCount;
				continue;
			}
			//面板已由烤制命令以UUserWidget父子关系重建，这里只做父类巡检
			//回滚：强制把父类改回UUserWidget，不依赖IsChildOf判断
			WidgetBlueprint->ParentClass = UUserWidget::StaticClass();
			LogSetupMessage(FString::Printf(TEXT("force parent UUserWidget asset=%s"), WidgetPath));
			FKismetEditorUtilities::CompileBlueprint(WidgetBlueprint, EBlueprintCompileOptions::None);
			if (WidgetBlueprint->Status == BS_Error)
			{
				LogSetupMessage(FString::Printf(TEXT("error: widget compile failed %s"), WidgetPath));
				++WidgetFailCount;
				continue;
			}
			if (!SaveObjectPackage(WidgetBlueprint))
			{
				++WidgetFailCount;
			}
		}
		LogSetupMessage(FString::Printf(TEXT("FixWidgetParent finished failCount=%d"), WidgetFailCount));
		return WidgetFailCount;
	}

	//GameMode启动玩法修正模式：只把启动玩法钉到Scenario.XunDao并保存蓝图
	if (Params.Contains(TEXT("-FixGameMode")))
	{
		LogSetupMessage(TEXT("mode=FixGameMode"));
		UBlueprint* GameModeBlueprint = LoadBlueprintAsset(GameModeBlueprintPath);
		if (!GameModeBlueprint)
		{
			LogSetupMessage(TEXT("error: GameMode blueprint asset not found"));
			return 1;
		}
		UBlueprint* DefaultScenarioBlueprint = LoadBlueprintAsset(DefaultScenarioBlueprintPath);
		if (!EnsureBlueprintParentClass(GameModeBlueprint, ACleanSoftTissueGameMode::StaticClass(), TEXT("GameMode"))
			|| !ConfigureGameModeBlueprint(GameModeBlueprint, DefaultScenarioBlueprint, nullptr))
		{
			LogSetupMessage(TEXT("error: GameMode blueprint configure failed"));
			return 1;
		}
		FKismetEditorUtilities::CompileBlueprint(GameModeBlueprint, EBlueprintCompileOptions::None);
		if (GameModeBlueprint->Status == BS_Error)
		{
			LogSetupMessage(TEXT("error: GameMode blueprint compile failed"));
			return 1;
		}
		if (!SaveObjectPackage(GameModeBlueprint))
		{
			LogSetupMessage(TEXT("error: GameMode blueprint save failed"));
			return 1;
		}
		LogSetupMessage(TEXT("FixGameMode finished startup=Scenario.XunDao"));
		return 0;
	}

	//UI注册表单独重建模式：只重建DT_UIList，不触碰Spine导入与蓝图校对
	if (Params.Contains(TEXT("-RebuildUIList")))
	{
		LogSetupMessage(TEXT("mode=RebuildUIList"));
		if (!RebuildUIListDataTable())
		{
			return 1;
		}
		UObject* UIListAsset = StaticLoadObject(UDataTable::StaticClass(), nullptr, UIListDataTablePath);
		if (!UIListAsset || !SaveObjectPackage(UIListAsset))
		{
			LogSetupMessage(TEXT("error: UIList save failed"));
			return 1;
		}
		LogSetupMessage(TEXT("RebuildUIList finished"));
		return 0;
	}

	//数据表单独重建模式：只按CSV重建配置表，不触碰Spine导入与世界资产
	if (Params.Contains(TEXT("-ImportXunDaoTables")))
	{
		LogSetupMessage(TEXT("mode=ImportXunDaoTables"));
		TArray<UObject*> TableAssets;
		int32 TableFailCount = 0;
		const TCHAR* TableCsvRoot = TEXT("Config/Csv");

		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Character_Import.csv"), TableCsvRoot),
			TEXT("/Game/Data/DT_Character.DT_Character"), FCharacterConfigRow::StaticStruct(), TableAssets)) { ++TableFailCount; }
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Pet_Import.csv"), TableCsvRoot),
			TEXT("/Game/Data/DT_Pet.DT_Pet"), FPetConfigRow::StaticStruct(), TableAssets)) { ++TableFailCount; }
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Trick_Import.csv"), TableCsvRoot),
			TEXT("/Game/Data/DT_Trick.DT_Trick"), FTrickConfigRow::StaticStruct(), TableAssets)) { ++TableFailCount; }
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Occultism_Import.csv"), TableCsvRoot),
			TEXT("/Game/Data/DT_Occultism.DT_Occultism"), FOccultismConfigRow::StaticStruct(), TableAssets)) { ++TableFailCount; }
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_BattleEffect_Import.csv"), TableCsvRoot),
			TEXT("/Game/Data/DT_BattleEffect.DT_BattleEffect"), FBattleEffectConfigRow::StaticStruct(), TableAssets)) { ++TableFailCount; }
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Floor_Import.csv"), TableCsvRoot),
			TEXT("/Game/Data/DT_Floor.DT_Floor"), FXunDaoFloorConfigRow::StaticStruct(), TableAssets)) { ++TableFailCount; }
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_Equipment_Import.csv"), TableCsvRoot),
			TEXT("/Game/Data/DT_Equipment.DT_Equipment"), FXunDaoEquipmentBaseRow::StaticStruct(), TableAssets)) { ++TableFailCount; }
		if (!RebuildDataTableFromCsv(FString::Printf(TEXT("%s/DT_GachaPool_Import.csv"), TableCsvRoot),
			TEXT("/Game/Data/DT_GachaPool.DT_GachaPool"), FXunDaoGachaPoolConfigRow::StaticStruct(), TableAssets)) { ++TableFailCount; }

		for (UObject* TableAsset : TableAssets)
		{
			if (!SaveObjectPackage(TableAsset))
			{
				++TableFailCount;
			}
		}
		LogSetupMessage(FString::Printf(TEXT("ImportXunDaoTables finished tables=%d failCount=%d"), TableAssets.Num(), TableFailCount));
		return TableFailCount;
	}

	int32 FailCount = 0;
	TArray<UObject*> AssetsToSave;

	//1）导入Spine4.3骨骼资产并写入全局唯一的Spine总表（DA_BattleSpineRegistry）
	UCleanSoftTissueSpineRegistryAsset* RegistryAsset = LoadOrCreateSpineRegistryAsset();
	if (!RegistryAsset)
	{
		LogSetupMessage(TEXT("error: spine registry asset creation failed"));
		++FailCount;
	}
	else
	{
		//优先复用批导管线洗好的标准主角骨骼，旧player_140501只作兼容回退
		USpineSkeletonDataAsset* PlayerSkeleton = LoadObject<USpineSkeletonDataAsset>(nullptr,
			TEXT("/Game/Art/spines/players/Friendly-data.Friendly-data"));
		USpineAtlasAsset* PlayerAtlas = LoadObject<USpineAtlasAsset>(nullptr,
			TEXT("/Game/Art/spines/players/Friendly-atlas.Friendly-atlas"));
		if (!PlayerSkeleton || !PlayerAtlas)
		{
			PlayerSkeleton = nullptr;
			PlayerAtlas = nullptr;
			ImportSpinePairAsset(TEXT("player_140501"), TEXT("/Game/Art/spines/player_140501"),
				PlayerSkeleton, PlayerAtlas, AssetsToSave);
		}
		if (PlayerSkeleton && PlayerAtlas)
		{
			SetSpineRegistryEntry(RegistryAsset, TEXT("Unit.Spine.Character.Friendly"), PlayerSkeleton, PlayerAtlas, 1.0f);
			SetSpineRegistryEntry(RegistryAsset, TEXT("Unit.Spine.Character.Enemy"), PlayerSkeleton, PlayerAtlas, 1.0f);
		}
		else
		{
			++FailCount;
		}

		//优先复用批导管线洗好的一号灵宠骨骼，旧pet_111001只作兼容回退
		USpineSkeletonDataAsset* PetSkeleton = LoadObject<USpineSkeletonDataAsset>(nullptr,
			TEXT("/Game/Art/spines/pets/P1110010-data.P1110010-data"));
		USpineAtlasAsset* PetAtlas = LoadObject<USpineAtlasAsset>(nullptr,
			TEXT("/Game/Art/spines/pets/P1110010-atlas.P1110010-atlas"));
		if (!PetSkeleton || !PetAtlas)
		{
			PetSkeleton = nullptr;
			PetAtlas = nullptr;
			ImportSpinePairAsset(TEXT("pet_111001"), TEXT("/Game/Art/spines/pet_111001"),
				PetSkeleton, PetAtlas, AssetsToSave);
		}
		if (PetSkeleton && PetAtlas)
		{
			SetSpineRegistryEntry(RegistryAsset, TEXT("Unit.Spine.Pet.Fly"), PetSkeleton, PetAtlas, 1.0f);
		}
		else
		{
			++FailCount;
		}

		RegistryAsset->PostEditChange();
		AssetsToSave.AddUnique(RegistryAsset);
	}

	//2）创建或校正3个固定Unit配置壳蓝图并统一挂入DA_BattleSpineRegistry
	UBlueprint* FriendlyBlueprint = LoadOrCreateBlueprintAsset(FriendlyUnitBlueprintPath, ACleanSoftTissueFriendlyCharacter::StaticClass());
	UBlueprint* EnemyBlueprint = LoadOrCreateBlueprintAsset(EnemyUnitBlueprintPath, ACleanSoftTissueEnemyCharacter::StaticClass());
	UBlueprint* PetBlueprint = LoadOrCreateBlueprintAsset(PetUnitBlueprintPath, ACleanSoftTissuePet::StaticClass());

	if (!EnsureBlueprintParentClass(FriendlyBlueprint, ACleanSoftTissueFriendlyCharacter::StaticClass(), TEXT("FriendlyCharacter"))
		|| !ConfigureUnitBlueprint(FriendlyBlueprint, RegistryAsset))
	{
		LogSetupMessage(TEXT("error: friendly unit blueprint setup failed"));
		++FailCount;
	}
	else
	{
		AssetsToSave.AddUnique(FriendlyBlueprint);
	}

	if (!EnsureBlueprintParentClass(EnemyBlueprint, ACleanSoftTissueEnemyCharacter::StaticClass(), TEXT("EnemyCharacter"))
		|| !ConfigureUnitBlueprint(EnemyBlueprint, RegistryAsset))
	{
		LogSetupMessage(TEXT("error: enemy unit blueprint setup failed"));
		++FailCount;
	}
	else
	{
		AssetsToSave.AddUnique(EnemyBlueprint);
	}

	if (!EnsureBlueprintParentClass(PetBlueprint, ACleanSoftTissuePet::StaticClass(), TEXT("Pet"))
		|| !ConfigureUnitBlueprint(PetBlueprint, RegistryAsset))
	{
		LogSetupMessage(TEXT("error: pet unit blueprint setup failed"));
		++FailCount;
	}
	else
	{
		AssetsToSave.AddUnique(PetBlueprint);
	}

	//3）创建或校正默认玩法蓝图与战斗玩法蓝图
	UBlueprint* DefaultScenarioBlueprint = LoadOrCreateBlueprintAsset(DefaultScenarioBlueprintPath, ACleanSoftTissueScenarioDefault::StaticClass());
	if (!EnsureBlueprintParentClass(DefaultScenarioBlueprint, ACleanSoftTissueScenarioDefault::StaticClass(), TEXT("DefaultScenario"))
		|| !ConfigureScenarioBlueprint(DefaultScenarioBlueprint))
	{
		LogSetupMessage(TEXT("error: default scenario blueprint setup failed"));
		++FailCount;
	}
	else
	{
		AssetsToSave.AddUnique(DefaultScenarioBlueprint);
	}

	UBlueprint* BattleScenarioBlueprint = LoadBlueprintAsset(BattleScenarioBlueprintPath);
	if (!EnsureBlueprintParentClass(BattleScenarioBlueprint, ACleanSoftTissueScenarioBattle::StaticClass(), TEXT("BattleScenario"))
		|| !ConfigureScenarioBlueprint(BattleScenarioBlueprint))
	{
		LogSetupMessage(TEXT("error: battle scenario blueprint setup failed"));
		++FailCount;
	}
	else
	{
		AssetsToSave.AddUnique(BattleScenarioBlueprint);
	}

	//4）配置GameMode蓝图启动进入Scenario.Default并保留Scenario.Battle注册
	if (UBlueprint* GameModeBlueprint = LoadBlueprintAsset(GameModeBlueprintPath))
	{
		if (!EnsureBlueprintParentClass(GameModeBlueprint, ACleanSoftTissueGameMode::StaticClass(), TEXT("GameMode"))
			|| !ConfigureGameModeBlueprint(GameModeBlueprint, DefaultScenarioBlueprint, BattleScenarioBlueprint))
		{
			++FailCount;
		}
		else
		{
			FKismetEditorUtilities::CompileBlueprint(GameModeBlueprint, EBlueprintCompileOptions::None);
			LogSetupMessage(TEXT("GameMode blueprint configured"));
			AssetsToSave.AddUnique(GameModeBlueprint);
		}
	}
	else
	{
		LogSetupMessage(TEXT("error: GameMode blueprint asset not found"));
		++FailCount;
	}

	//5）校对PlayerController蓝图
	if (UBlueprint* PlayerControllerBlueprint = LoadBlueprintAsset(PlayerControllerBlueprintPath))
	{
		if (!EnsureBlueprintParentClass(PlayerControllerBlueprint, ACleanSoftTissuePlayerController::StaticClass(), TEXT("PlayerController"))
			|| !ConfigurePlayerControllerBlueprint(PlayerControllerBlueprint))
		{
			++FailCount;
		}
		else
		{
			FKismetEditorUtilities::CompileBlueprint(PlayerControllerBlueprint, EBlueprintCompileOptions::None);
			LogSetupMessage(TEXT("PlayerController blueprint configured"));
			AssetsToSave.Add(PlayerControllerBlueprint);
		}
	}
	else
	{
		LogSetupMessage(TEXT("error: PlayerController blueprint asset not found"));
		++FailCount;
	}

	//6）重建精简UIList（仅hud与GM）
	if (!RebuildUIListDataTable())
	{
		++FailCount;
	}
	else if (UObject* UIListAsset = StaticLoadObject(UDataTable::StaticClass(), nullptr, UIListDataTablePath))
	{
		AssetsToSave.Add(UIListAsset);
	}

	//7）统一保存全部资产包
	int32 SavedCount = 0;
	for (UObject* AssetObject : AssetsToSave)
	{
		if (SaveObjectPackage(AssetObject))
		{
			++SavedCount;
		}
		else
		{
			++FailCount;
		}
	}
	//8）端到端冒烟验证默认玩法Spine4.3加载，非循环播放，播完回调与朝向翻转
	if (!VerifyDefaultScenarioSpineSmoke(DefaultScenarioBlueprint))
	{
		++FailCount;
	}

	LogSetupMessage(FString::Printf(TEXT("asset setup finished saved=%d/%d failCount=%d"), SavedCount, AssetsToSave.Num(), FailCount));
	return FailCount == 0 ? 0 : 1;
}

#else

//非编辑器target占位构造
UCleanSoftTissueAssetSetupCommandlet::UCleanSoftTissueAssetSetupCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
	ShowErrorCount = true;
}

//非编辑器target占位入口
int32 UCleanSoftTissueAssetSetupCommandlet::Main(const FString& Params)
{
	print(Core, Error, TEXT("UCleanSoftTissueAssetSetupCommandlet::Main editor-only commandlet unavailable"));
	return 1;
}

#endif
//*******************************************************************生命周期*******************************************************************//
