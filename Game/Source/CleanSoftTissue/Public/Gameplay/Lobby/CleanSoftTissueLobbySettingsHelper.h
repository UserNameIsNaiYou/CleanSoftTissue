#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"

class UImage;
class UWorld;

//本地用户设置数据结构（音频与画面配置）
struct CLEANSOFTTISSUE_API FCleanSoftTissueUserSettingsData
{
	int32 MasterVolume = 80; //主音量（0至100）
	int32 BgmVolume = 80; //背景音乐音量（0至100）
	int32 SfxVolume = 80; //战斗音效音量（0至100）
	bool bMuted = false; //是否静音
	EWindowMode::Type WindowMode = EWindowMode::WindowedFullscreen; //显示窗口模式
	FIntPoint Resolution = FIntPoint(1920, 1080); //窗口分辨率
	bool bVSyncEnabled = true; //是否开启垂直同步
	float FrameRateLimit = 60.0f; //帧率上限（0表示不限）

	bool operator==(const FCleanSoftTissueUserSettingsData& Other) const
	{
		return MasterVolume == Other.MasterVolume
			&& BgmVolume == Other.BgmVolume
			&& SfxVolume == Other.SfxVolume
			&& bMuted == Other.bMuted
			&& WindowMode == Other.WindowMode
			&& Resolution == Other.Resolution
			&& bVSyncEnabled == Other.bVSyncEnabled
			&& FMath::IsNearlyEqual(FrameRateLimit, Other.FrameRateLimit, 0.5f);
	}

	bool operator!=(const FCleanSoftTissueUserSettingsData& Other) const
	{
		return !(*this == Other);
	}
};

//本地公告条目数据结构
struct CLEANSOFTTISSUE_API FCleanSoftTissueAnnouncementItem
{
	FString Id; //公告唯一标识
	FString Tag; //分类标签
	FString Title; //公告标题
	FString Date; //发布日期
	FString Summary; //列表摘要
	FString Body; //公告正文
	bool bPinned = false; //是否置顶
};

//大厅设置持久化、公告读取、版本查询与贴图加载辅助工具
class CLEANSOFTTISSUE_API FCleanSoftTissueLobbySettingsHelper
{
public:

	//用户设置读写与应用
	static TArray<FIntPoint> GetAvailableResolutions(); //按当前桌面分辨率过滤预设16:9档位
	static FCleanSoftTissueUserSettingsData MakeDefaultSettings(const TArray<FIntPoint>& AvailableResolutions); //生成默认设置快照
	static FCleanSoftTissueUserSettingsData LoadCurrentSettings(const TArray<FIntPoint>& AvailableResolutions); //读取当前落盘音频与画面设置
	static void ApplyAudioTransientVolume(UWorld* World, int32 MasterVolume, bool bMuted); //实时应用主音量与静音状态
	static void LoadAndApplyAudioSettings(UWorld* World); //冷启动加载并应用本地音频设置
	static void SaveAndApplySettings(UWorld* World, const FCleanSoftTissueUserSettingsData& Data); //保存并应用音频与画面设置（兼容PIE降级）
	//用户设置读写与应用

	//公告与版本信息
	static TArray<FCleanSoftTissueAnnouncementItem> LoadAnnouncements(); //读取并排序Game/Config/Announcements.json
	static FString GetProjectVersionText(); //读取项目版本号（为空回退默认版本）
	static FString GetBuildConfigurationTag(); //返回当前构建配置标记（Shipping为空）
	static FString GetFormattedVersionBadge(); //拼装大厅角标版本文本
	//公告与版本信息

	//纹理加载
	static bool LoadPngFirstToImage(UImage* ImageWidget, const FString& RelativePngPath, const FString& FallbackAssetPath = FString()); //优先从磁盘PNG加载纹理并支持资产兜底
	static bool LoadAssetFirstToImage(UImage* ImageWidget, const FString& AssetPath, const FString& FallbackRelativePngPath = FString()); //优先从UE资产加载纹理并支持磁盘PNG兜底
	//纹理加载
};
