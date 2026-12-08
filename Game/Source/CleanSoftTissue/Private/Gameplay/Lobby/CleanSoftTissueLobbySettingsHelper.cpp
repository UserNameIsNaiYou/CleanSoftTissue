#include "Gameplay/Lobby/CleanSoftTissueLobbySettingsHelper.h"

#include "AudioDevice.h"
#include "Base/Support/Library/CleanSoftTissueCommonLibrary.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Components/Image.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace CleanSoftTissueLobbySettingsPrivate
{
	const TCHAR* AudioSettingsSection = TEXT("CleanSoftTissue.AudioSettings"); //本地音频配置节名
	const TCHAR* DefaultProjectVersion = TEXT("v0.1.0-alpha"); //默认版本号兜底

	int32 ClampVolume(int32 Volume)
	{
		return FMath::Clamp(Volume, 0, 100);
	}

	float SnapFrameRateLimit(float RawLimit)
	{
		if (RawLimit <= 0.5f)
		{
			return 0.0f;
		}
		if (RawLimit <= 45.0f)
		{
			return 30.0f;
		}
		if (RawLimit <= 90.0f)
		{
			return 60.0f;
		}
		return 120.0f;
	}

	FIntPoint SelectBestResolution(const FIntPoint& Desired, const TArray<FIntPoint>& Available)
	{
		if (Available.Num() == 0)
		{
			return FIntPoint(1920, 1080);
		}
		for (const FIntPoint& Candidate : Available)
		{
			if (Candidate == Desired)
			{
				return Candidate;
			}
		}
		for (int32 Index = Available.Num() - 1; Index >= 0; --Index)
		{
			if (Available[Index].X <= Desired.X && Available[Index].Y <= Desired.Y)
			{
				return Available[Index];
			}
		}
		return Available[0];
	}
}

//*******************************************************************用户设置读写与应用*******************************************************************//
//按当前桌面分辨率过滤预设16:9档位
TArray<FIntPoint> FCleanSoftTissueLobbySettingsHelper::GetAvailableResolutions()
{
	FIntPoint DesktopRes(1920, 1080);
	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const FIntPoint Queried = UserSettings->GetDesktopResolution();
		if (Queried.X > 0 && Queried.Y > 0)
		{
			DesktopRes = Queried;
		}
	}

	const FIntPoint Presets[4] = {
		FIntPoint(1280, 720),
		FIntPoint(1600, 900),
		FIntPoint(1920, 1080),
		FIntPoint(2560, 1440)
	};

	TArray<FIntPoint> Result;
	for (const FIntPoint& Preset : Presets)
	{
		if (Preset.X <= DesktopRes.X && Preset.Y <= DesktopRes.Y)
		{
			Result.Add(Preset);
		}
	}
	if (Result.Num() == 0)
	{
		Result.Add(DesktopRes);
	}
	return Result;
}

//生成默认设置快照
FCleanSoftTissueUserSettingsData FCleanSoftTissueLobbySettingsHelper::MakeDefaultSettings(const TArray<FIntPoint>& AvailableResolutions)
{
	FCleanSoftTissueUserSettingsData Defaults;
	Defaults.MasterVolume = 80;
	Defaults.BgmVolume = 80;
	Defaults.SfxVolume = 80;
	Defaults.bMuted = false;
	Defaults.WindowMode = EWindowMode::WindowedFullscreen;
	Defaults.Resolution = CleanSoftTissueLobbySettingsPrivate::SelectBestResolution(FIntPoint(1920, 1080), AvailableResolutions);
	Defaults.bVSyncEnabled = true;
	Defaults.FrameRateLimit = 60.0f;
	return Defaults;
}

//读取当前落盘音频与画面设置
FCleanSoftTissueUserSettingsData FCleanSoftTissueLobbySettingsHelper::LoadCurrentSettings(const TArray<FIntPoint>& AvailableResolutions)
{
	using namespace CleanSoftTissueLobbySettingsPrivate;
	FCleanSoftTissueUserSettingsData Data = MakeDefaultSettings(AvailableResolutions);

	if (GConfig)
	{
		int32 SavedMaster = Data.MasterVolume;
		int32 SavedBgm = Data.BgmVolume;
		int32 SavedSfx = Data.SfxVolume;
		bool bSavedMuted = Data.bMuted;

		if (GConfig->GetInt(AudioSettingsSection, TEXT("MasterVolume"), SavedMaster, GGameUserSettingsIni))
		{
			Data.MasterVolume = ClampVolume(SavedMaster);
		}
		if (GConfig->GetInt(AudioSettingsSection, TEXT("BgmVolume"), SavedBgm, GGameUserSettingsIni))
		{
			Data.BgmVolume = ClampVolume(SavedBgm);
		}
		if (GConfig->GetInt(AudioSettingsSection, TEXT("SfxVolume"), SavedSfx, GGameUserSettingsIni))
		{
			Data.SfxVolume = ClampVolume(SavedSfx);
		}
		if (GConfig->GetBool(AudioSettingsSection, TEXT("bMuted"), bSavedMuted, GGameUserSettingsIni))
		{
			Data.bMuted = bSavedMuted;
		}
	}

	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const EWindowMode::Type Mode = UserSettings->GetFullscreenMode();
		if (Mode == EWindowMode::Fullscreen || Mode == EWindowMode::WindowedFullscreen || Mode == EWindowMode::Windowed)
		{
			Data.WindowMode = Mode;
		}
		Data.Resolution = SelectBestResolution(UserSettings->GetScreenResolution(), AvailableResolutions);
		Data.bVSyncEnabled = UserSettings->IsVSyncEnabled();
		Data.FrameRateLimit = SnapFrameRateLimit(UserSettings->GetFrameRateLimit());
	}

	return Data;
}

//实时应用主音量与静音状态
void FCleanSoftTissueLobbySettingsHelper::ApplyAudioTransientVolume(UWorld* World, int32 MasterVolume, bool bMuted)
{
	if (!World)
	{
		return;
	}
	if (FAudioDeviceHandle AudioDevice = World->GetAudioDevice())
	{
		const float NormalizedVolume = bMuted ? 0.0f : (static_cast<float>(CleanSoftTissueLobbySettingsPrivate::ClampVolume(MasterVolume)) / 100.0f);
		AudioDevice->SetTransientPrimaryVolume(NormalizedVolume);
	}
}

//冷启动加载并应用本地音频设置
void FCleanSoftTissueLobbySettingsHelper::LoadAndApplyAudioSettings(UWorld* World)
{
	const TArray<FIntPoint> AvailableResolutions = GetAvailableResolutions();
	const FCleanSoftTissueUserSettingsData Data = LoadCurrentSettings(AvailableResolutions);
	ApplyAudioTransientVolume(World, Data.MasterVolume, Data.bMuted);
	print(UI, Display, TEXT("FCleanSoftTissueLobbySettingsHelper::LoadAndApplyAudioSettings master=%d bgm=%d sfx=%d muted=%d"),
		Data.MasterVolume, Data.BgmVolume, Data.SfxVolume, Data.bMuted ? 1 : 0);
}

//保存并应用音频与画面设置（兼容PIE降级）
void FCleanSoftTissueLobbySettingsHelper::SaveAndApplySettings(UWorld* World, const FCleanSoftTissueUserSettingsData& Data)
{
	using namespace CleanSoftTissueLobbySettingsPrivate;

	const int32 SafeMaster = ClampVolume(Data.MasterVolume);
	const int32 SafeBgm = ClampVolume(Data.BgmVolume);
	const int32 SafeSfx = ClampVolume(Data.SfxVolume);

	if (GConfig)
	{
		GConfig->SetInt(AudioSettingsSection, TEXT("MasterVolume"), SafeMaster, GGameUserSettingsIni);
		GConfig->SetInt(AudioSettingsSection, TEXT("BgmVolume"), SafeBgm, GGameUserSettingsIni);
		GConfig->SetInt(AudioSettingsSection, TEXT("SfxVolume"), SafeSfx, GGameUserSettingsIni);
		GConfig->SetBool(AudioSettingsSection, TEXT("bMuted"), Data.bMuted, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}

	ApplyAudioTransientVolume(World, SafeMaster, Data.bMuted);

	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UserSettings->SetVSyncEnabled(Data.bVSyncEnabled);
		UserSettings->SetFrameRateLimit(Data.FrameRateLimit);
		UserSettings->SetFullscreenMode(Data.WindowMode);
		UserSettings->SetScreenResolution(Data.Resolution);

		const bool bIsPie = World && World->IsPlayInEditor();
		if (bIsPie)
		{
			UserSettings->ApplyNonResolutionSettings();
			UserSettings->SaveSettings();
		}
		else
		{
			UserSettings->ApplySettings(false);
			UserSettings->SaveSettings();
		}
	}

	print(UI, Display, TEXT("FCleanSoftTissueLobbySettingsHelper::SaveAndApplySettings saved master=%d muted=%d mode=%d res=%dx%d vsync=%d fps=%.0f pie=%d"),
		SafeMaster, Data.bMuted ? 1 : 0, static_cast<int32>(Data.WindowMode), Data.Resolution.X, Data.Resolution.Y,
		Data.bVSyncEnabled ? 1 : 0, Data.FrameRateLimit, (World && World->IsPlayInEditor()) ? 1 : 0);
}
//*******************************************************************用户设置读写与应用*******************************************************************//


//*******************************************************************公告与版本信息*******************************************************************//
//读取并排序Game/Config/Announcements.json
TArray<FCleanSoftTissueAnnouncementItem> FCleanSoftTissueLobbySettingsHelper::LoadAnnouncements()
{
	TArray<FCleanSoftTissueAnnouncementItem> Items;
	const FString FilePath = FPaths::ConvertRelativePathToFull(FPaths::ProjectConfigDir() / TEXT("Announcements.json"));
	if (!FPaths::FileExists(FilePath))
	{
		print(UI, Warning, TEXT("FCleanSoftTissueLobbySettingsHelper::LoadAnnouncements file missing path=%s"), *FilePath);
		return Items;
	}

	FString RawJson;
	if (!FFileHelper::LoadFileToString(RawJson, *FilePath))
	{
		print(UI, Warning, TEXT("FCleanSoftTissueLobbySettingsHelper::LoadAnnouncements read failed path=%s"), *FilePath);
		return Items;
	}

	TSharedPtr<FJsonObject> RootObj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RawJson);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		print(UI, Warning, TEXT("FCleanSoftTissueLobbySettingsHelper::LoadAnnouncements json parse failed path=%s"), *FilePath);
		return Items;
	}

	const TArray<TSharedPtr<FJsonValue>>* ItemsArray = nullptr;
	if (!RootObj->TryGetArrayField(TEXT("items"), ItemsArray) || !ItemsArray)
	{
		print(UI, Warning, TEXT("FCleanSoftTissueLobbySettingsHelper::LoadAnnouncements missing items array path=%s"), *FilePath);
		return Items;
	}

	for (const TSharedPtr<FJsonValue>& EntryValue : *ItemsArray)
	{
		const TSharedPtr<FJsonObject> EntryObj = EntryValue.IsValid() ? EntryValue->AsObject() : nullptr;
		if (!EntryObj.IsValid())
		{
			continue;
		}

		FCleanSoftTissueAnnouncementItem Item;
		EntryObj->TryGetStringField(TEXT("id"), Item.Id);
		EntryObj->TryGetStringField(TEXT("tag"), Item.Tag);
		EntryObj->TryGetStringField(TEXT("title"), Item.Title);
		EntryObj->TryGetStringField(TEXT("date"), Item.Date);
		EntryObj->TryGetStringField(TEXT("summary"), Item.Summary);
		EntryObj->TryGetStringField(TEXT("body"), Item.Body);
		EntryObj->TryGetBoolField(TEXT("pinned"), Item.bPinned);

		if (Item.Title.IsEmpty() && Item.Body.IsEmpty())
		{
			continue;
		}
		if (Item.Tag.IsEmpty())
		{
			Item.Tag = TEXT("通知");
		}
		if (Item.Title.IsEmpty())
		{
			Item.Title = TEXT("系统公告");
		}
		Items.Add(MoveTemp(Item));
	}

	Items.StableSort([](const FCleanSoftTissueAnnouncementItem& Left, const FCleanSoftTissueAnnouncementItem& Right)
	{
		if (Left.bPinned != Right.bPinned)
		{
			return Left.bPinned;
		}
		return Left.Date > Right.Date;
	});

	return Items;
}

//读取项目版本号（为空回退默认版本）
FString FCleanSoftTissueLobbySettingsHelper::GetProjectVersionText()
{
	FString ProjectVersion;
	if (GConfig)
	{
		GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), ProjectVersion, GGameIni);
		ProjectVersion = ProjectVersion.TrimStartAndEnd();
	}
	if (ProjectVersion.IsEmpty())
	{
		ProjectVersion = CleanSoftTissueLobbySettingsPrivate::DefaultProjectVersion;
	}
	return ProjectVersion;
}

//返回当前构建配置标记（Shipping为空）
FString FCleanSoftTissueLobbySettingsHelper::GetBuildConfigurationTag()
{
	const EBuildConfiguration BuildConfig = FApp::GetBuildConfiguration();
	if (BuildConfig == EBuildConfiguration::Shipping)
	{
		return FString();
	}
	return LexToString(BuildConfig);
}

//拼装大厅角标版本文本
FString FCleanSoftTissueLobbySettingsHelper::GetFormattedVersionBadge()
{
	const FString Version = GetProjectVersionText();
	const FString ConfigTag = GetBuildConfigurationTag();
	if (ConfigTag.IsEmpty())
	{
		return Version;
	}
	return FString::Printf(TEXT("%s (%s)"), *Version, *ConfigTag);
}
//*******************************************************************公告与版本信息*******************************************************************//


//*******************************************************************纹理加载*******************************************************************//
//优先从磁盘PNG加载纹理并支持资产兜底
bool FCleanSoftTissueLobbySettingsHelper::LoadPngFirstToImage(UImage* ImageWidget, const FString& RelativePngPath, const FString& FallbackAssetPath)
{
	if (!ImageWidget)
	{
		return false;
	}

	if (!RelativePngPath.IsEmpty() && UCleanSoftTissueCommonLibrary::SetImageBrushFromPNG(ImageWidget, RelativePngPath, false))
	{
		ImageWidget->SetColorAndOpacity(FLinearColor::White);
		return true;
	}

	if (!FallbackAssetPath.IsEmpty())
	{
		if (UTexture2D* FallbackTexture = LoadObject<UTexture2D>(nullptr, *FallbackAssetPath))
		{
			ImageWidget->SetBrushFromTexture(FallbackTexture, false);
			ImageWidget->SetColorAndOpacity(FLinearColor::White);
			return true;
		}
	}

	print(UI, Warning, TEXT("FCleanSoftTissueLobbySettingsHelper::LoadPngFirstToImage load failed png=%s fallback=%s"),
		*RelativePngPath, *FallbackAssetPath);
	return false;
}

//优先从UE资产加载纹理并支持磁盘PNG兜底
bool FCleanSoftTissueLobbySettingsHelper::LoadAssetFirstToImage(UImage* ImageWidget, const FString& AssetPath, const FString& FallbackRelativePngPath)
{
	if (!ImageWidget)
	{
		return false;
	}

	if (!AssetPath.IsEmpty())
	{
		if (UTexture2D* AssetTexture = LoadObject<UTexture2D>(nullptr, *AssetPath))
		{
			ImageWidget->SetBrushFromTexture(AssetTexture, false);
			ImageWidget->SetColorAndOpacity(FLinearColor::White);
			return true;
		}
	}

	if (!FallbackRelativePngPath.IsEmpty() && UCleanSoftTissueCommonLibrary::SetImageBrushFromPNG(ImageWidget, FallbackRelativePngPath, false))
	{
		ImageWidget->SetColorAndOpacity(FLinearColor::White);
		return true;
	}

	print(UI, Warning, TEXT("FCleanSoftTissueLobbySettingsHelper::LoadAssetFirstToImage load failed asset=%s png=%s"),
		*AssetPath, *FallbackRelativePngPath);
	return false;
}
//*******************************************************************纹理加载*******************************************************************//
