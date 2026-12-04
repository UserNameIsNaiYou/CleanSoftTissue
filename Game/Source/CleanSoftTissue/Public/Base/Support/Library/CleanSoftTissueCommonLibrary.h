#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CleanSoftTissueCommonLibrary.generated.h"

class UImage;
class UTexture2D;
class UUserWidget;
class UWidget;

//通用工具箱（CommonLibrary）：磁盘读PNG，读写存档，路径查询，鼠标，退出等"非玩法"杂活。
//每个函数都是独立小工具，蓝图/Lua可直接调。
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueCommonLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	//磁盘纹理
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static UTexture2D* LoadPNG(const FString& FilePath); //从磁盘加载PNG为UTexture2D
	//磁盘纹理

	//存档与路径
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static FString SaveRead(); //读存档文件，不存在返回空串
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static void SaveWrite(const FString& Content); //写存档文件
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static FString ArtDir(); //项目Content/Art绝对路径
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static FString SavedDir(); //项目Saved目录绝对路径
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static int64 GetUnixTimestamp(); //Unix秒级时间戳
	//存档与路径

	//平台交互
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static void ShowMouse(const UObject* WorldContext, bool bShow); //显示或隐藏鼠标
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static void QuitGame(const UObject* WorldContext); //退出游戏
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static void ExecCmd(const FString& Command); //执行控制台命令
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static FString GetMapName(const UObject* WorldContext); //当前地图短名
	//平台交互

	//文本落点
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static void CopyToClipboard(const FString& Text); //把文本写进系统剪贴板
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue") static bool SaveTextToSaved(const FString& FileName, const FString& Text); //把文本写到Saved目录下某文件
	//文本落点

	//控件工具
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") static UWidget* FindWidgetByName(UUserWidget* HostWidget, FName WidgetName); //按名称从UserWidget控件树查找子控件
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") static bool SetImageBrushFromPNG(UImage* ImageWidget, const FString& FilePath, bool bMatchSize = false); //从磁盘PNG路径加载纹理并设置到UImage控件
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|UI") static void SetImageRoundClipping(UImage* ImageWidget, bool bEnable = true); //开关图片控件的圆形裁剪
	//控件工具

	//数据表读取
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|Data") static TArray<FName> GetDataTableRowNames(const FString& TableAssetPath); //读取UDataTable的全部行名
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|Data") static TArray<FString> GetDataTableRowPairs(const FString& TableAssetPath, FName RowName); //读取UDataTable单行字段，返回交替Key与Value数组
	//数据表读取
};
