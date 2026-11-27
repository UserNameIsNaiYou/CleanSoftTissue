#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CleanSoftTissueCommonLibrary.generated.h"

class UImage;
class UTexture2D;
class UUserWidget;
class UWidget;

//通用工具箱(CommonLibrary): 磁盘读 PNG, 读写存档, 路径查询, 鼠标, 退出等"非玩法"杂活.
//每个函数都是独立小工具, 蓝图/Lua 可直接调.
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueCommonLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	//从磁盘加载 PNG 为 UTexture2D(运行时, 无需编辑器导入)
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static UTexture2D* LoadPNG(const FString& FilePath);

	//读存档文件(Saved/CleanSoftTissue/save.json), 不存在返回空串
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static FString SaveRead();

	//写存档文件
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static void SaveWrite(const FString& Content);

	//项目 Content/Art 绝对路径
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static FString ArtDir();

	//项目 Saved 目录绝对路径
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static FString SavedDir();

	//Unix 秒级时间戳
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static int64 GetUnixTimestamp();

	//显示/隐藏鼠标
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static void ShowMouse(const UObject* WorldContext, bool bShow);

	//退出游戏
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static void QuitGame(const UObject* WorldContext);

	//执行控制台命令(自动化截图等)
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static void ExecCmd(const FString& Command);

	//当前地图短名(Entry / TestBattle...), 启动时据此分流界面
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static FString GetMapName(const UObject* WorldContext);

	//---- 文本落点(2026-10-25 UI 迁 Lua 后, 战报导出/复制由 hud Lua 拼好文本调这里) ----

	//把文本写进系统剪贴板(战报 logcopy 用)
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static void CopyToClipboard(const FString& Text);

	//把文本写到 Saved 目录下某文件(战报 logexport 用; FileName 只认文件名, 写到 Saved 根)
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue")
	static bool SaveTextToSaved(const FString& FileName, const FString& Text);

	//按名称从UserWidget控件树查找子控件
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI")
	static UWidget* FindWidgetByName(UUserWidget* HostWidget, FName WidgetName);

	//从磁盘PNG路径加载纹理并直接设置到UImage控件(带弱引用缓存)
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI")
	static bool SetImageBrushFromPNG(UImage* ImageWidget, const FString& FilePath, bool bMatchSize = false);

	//开关图片控件的圆形裁剪(按控件高度自适应成圆, 圆外透明), 用于圆框内的方形头像
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|UI")
	static void SetImageRoundClipping(UImage* ImageWidget, bool bEnable = true);

	//按资产路径读取UDataTable的全部行名
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|Data")
	static TArray<FName> GetDataTableRowNames(const FString& TableAssetPath);

	//按资产路径与行名读取UDataTable单行字段, 返回交替[Key, Value, ...]数组(全构建可用)
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|Data")
	static TArray<FString> GetDataTableRowPairs(const FString& TableAssetPath, FName RowName);
};
