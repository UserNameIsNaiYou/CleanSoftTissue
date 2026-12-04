#include "Base/Support/Library/CleanSoftTissueCommonLibrary.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"

#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Components/Widget.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformFileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "UObject/TextProperty.h"
#include "UObject/UnrealType.h"

namespace
{
	//按弱引用缓存运行时加载的磁盘PNG纹理，避免切换列表时重复IO解码
	TMap<FString, TWeakObjectPtr<UTexture2D>>& GetRuntimeTextureCache()
	{
		static TMap<FString, TWeakObjectPtr<UTexture2D>> TextureCache;
		return TextureCache;
	}

	//统一解析/Game或相对Content目录的磁盘文件路径
	FString ResolveDiskFilePath(const FString& FilePath)
	{
		FString Resolved = FilePath;
		if (Resolved.StartsWith(TEXT("/Game/"), ESearchCase::IgnoreCase))
		{
			Resolved = FPaths::ProjectContentDir() / Resolved.RightChop(6);
		}
		else if (!Resolved.Contains(TEXT(":")) && !Resolved.StartsWith(TEXT("/")))
		{
			Resolved = FPaths::ProjectContentDir() / Resolved;
		}
		return FPaths::ConvertRelativePathToFull(Resolved);
	}

	//提取DataTable行中单个属性为字符串，保持字符串无多余引号
	FString ExtractPropertyAsString(const FProperty* Property, const void* RowMemory)
	{
		if (!Property || !RowMemory)
		{
			return FString();
		}
		const void* ValuePtr = Property->ContainerPtrToValuePtr<void>(RowMemory);

		//嵌套结构体导出为 (Field=Value,...) 文本，供Lua侧解析战斗面板
		if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			FString StructText;
			StructProperty->ExportTextItem_Direct(StructText, ValuePtr, nullptr, nullptr, PPF_None);
			return StructText;
		}
		if (const FStrProperty* StrProperty = CastField<FStrProperty>(Property))
		{
			return StrProperty->GetPropertyValue(ValuePtr);
		}
		if (const FNameProperty* NameProperty = CastField<FNameProperty>(Property))
		{
			return NameProperty->GetPropertyValue(ValuePtr).ToString();
		}
		if (const FTextProperty* TextProperty = CastField<FTextProperty>(Property))
		{
			return TextProperty->GetPropertyValue(ValuePtr).ToString();
		}
		if (const FIntProperty* IntProperty = CastField<FIntProperty>(Property))
		{
			return FString::FromInt(IntProperty->GetPropertyValue(ValuePtr));
		}
		if (const FInt64Property* Int64Property = CastField<FInt64Property>(Property))
		{
			return FString::Printf(TEXT("%lld"), Int64Property->GetPropertyValue(ValuePtr));
		}
		if (const FFloatProperty* FloatProperty = CastField<FFloatProperty>(Property))
		{
			return FString::SanitizeFloat(FloatProperty->GetPropertyValue(ValuePtr));
		}
		if (const FDoubleProperty* DoubleProperty = CastField<FDoubleProperty>(Property))
		{
			return FString::SanitizeFloat(DoubleProperty->GetPropertyValue(ValuePtr));
		}
		if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(Property))
		{
			return BoolProperty->GetPropertyValue(ValuePtr) ? TEXT("true") : TEXT("false");
		}
		FString ExportedValue;
		Property->ExportTextItem_Direct(ExportedValue, ValuePtr, nullptr, nullptr, PPF_None);
		return ExportedValue;
	}
}

//==================== 贴图加载 ====================

//*******************************************************************磁盘纹理*******************************************************************//
UTexture2D* UCleanSoftTissueCommonLibrary::LoadPNG(const FString& FilePath)
{
	//路径归一：/Game/... 或Content相对路径（如Art/icons/x.png）都解析到ProjectContentDir；盘符绝对路径原样使用
	FString Resolved = FilePath;
	if (Resolved.StartsWith(TEXT("/Game/"), ESearchCase::IgnoreCase))
	{
		Resolved = FPaths::ProjectContentDir() / Resolved.RightChop(6);
	}
	else if (!Resolved.Contains(TEXT(":")) && !Resolved.StartsWith(TEXT("/")))
	{
		Resolved = FPaths::ProjectContentDir() / Resolved;
	}

	TArray<uint8> Raw;
	if (!FFileHelper::LoadFileToArray(Raw, *Resolved))
	{
		print(Core, Error,
			TEXT("UCleanSoftTissueCommonLibrary::LoadPNG read file failed: %s"), *Resolved);
		return nullptr;
	}
	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
	TSharedPtr<IImageWrapper> Wrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
	if (!Wrapper.IsValid() || !Wrapper->SetCompressed(Raw.GetData(), Raw.Num()))
	{
		print(Core, Error,
			TEXT("UCleanSoftTissueCommonLibrary::LoadPNG decode failed: %s"), *FilePath);
		return nullptr;
	}
	TArray64<uint8> Decoded;
	if (!Wrapper->GetRaw(ERGBFormat::BGRA, 8, Decoded))
	{
		print(Core, Error,
			TEXT("UCleanSoftTissueCommonLibrary::LoadPNG raw extract failed: %s"), *FilePath);
		return nullptr;
	}
	const int32 WidthPx = (int32)Wrapper->GetWidth();
	const int32 HeightPx = (int32)Wrapper->GetHeight();
	if (WidthPx <= 0 || HeightPx <= 0)
	{
		print(Core, Error,
			TEXT("UCleanSoftTissueCommonLibrary::LoadPNG invalid size: %s"), *FilePath);
		return nullptr;
	}
	UTexture2D* Texture = UTexture2D::CreateTransient(WidthPx, HeightPx, PF_B8G8R8A8);
	if (!Texture) return nullptr;
	void* MipData = Texture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(MipData, Decoded.GetData(), FMath::Min<int64>(Decoded.Num(), (int64)WidthPx * HeightPx * 4));
	Texture->GetPlatformData()->Mips[0].BulkData.Unlock();
	Texture->NeverStream = true;
	Texture->UpdateResource();
	print(Core, Display,
		TEXT("UCleanSoftTissueCommonLibrary::LoadPNG ok %s (%dx%d)"), *FilePath, WidthPx, HeightPx);
	return Texture;
}

//==================== 存档文件 ====================
//*******************************************************************磁盘纹理*******************************************************************//


//*******************************************************************存档与路径*******************************************************************//
FString UCleanSoftTissueCommonLibrary::SaveRead()
{
	const FString SavePath = FPaths::ProjectSavedDir() / TEXT("CleanSoftTissue") / TEXT("save.json");
	FString Content;
	FFileHelper::LoadFileToString(Content, *SavePath);
	return Content;
}

void UCleanSoftTissueCommonLibrary::SaveWrite(const FString& Content)
{
	const FString SaveDir = FPaths::ProjectSavedDir() / TEXT("CleanSoftTissue");
	const FString SavePath = SaveDir / TEXT("save.json");
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	if (!PlatformFile.CreateDirectoryTree(*SaveDir))
	{
		print(Core, Error,
			TEXT("UCleanSoftTissueCommonLibrary::SaveWrite create directory failed: %s"), *SaveDir);
		return;
	}
	FFileHelper::SaveStringToFile(Content, *SavePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

//==================== 路径 ====================

FString UCleanSoftTissueCommonLibrary::ArtDir()
{
	//返回绝对路径：LoadPNG对"不含盘符"的路径会自动再拼一次ProjectContentDir,
	//而 -game下ProjectContentDir() 本身是相对路径（.../Content/），拼两次就成了 .../Content/.../Content/Art.
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Art"));
}

FString UCleanSoftTissueCommonLibrary::SavedDir()
{
	return FPaths::ProjectSavedDir();
}

//==================== 时间 ====================

int64 UCleanSoftTissueCommonLibrary::GetUnixTimestamp()
{
	return (int64)FDateTime::UtcNow().ToUnixTimestamp();
}

//==================== 系统交互 ====================
//*******************************************************************存档与路径*******************************************************************//


//*******************************************************************平台交互*******************************************************************//
void UCleanSoftTissueCommonLibrary::ShowMouse(const UObject* WorldContext, bool bShow)
{
	if (UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull) : nullptr)
	{
		if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(World, 0))
		{
			PlayerController->bShowMouseCursor = bShow;
			FInputModeGameAndUI InputMode;
			InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			PlayerController->SetInputMode(InputMode);
		}
	}
}

void UCleanSoftTissueCommonLibrary::QuitGame(const UObject* WorldContext)
{
	if (UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull) : nullptr)
	{
		if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(World, 0))
		{
			PlayerController->ConsoleCommand(TEXT("quit"));
		}
	}
}

void UCleanSoftTissueCommonLibrary::ExecCmd(const FString& Command)
{
	//优先走玩家控制器（带正确World上下文，HighResShot等渲染命令依赖它）；无可用PC时回退引擎级Exec
	bool bHandled = false;
	if (GEngine)
	{
		for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
		{
			UWorld* World = WorldContext.World();
			if (!World) continue;
			if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(World, 0))
			{
				PlayerController->ConsoleCommand(Command);
				bHandled = true;
				break;
			}
		}
	}
	if (!bHandled && GEngine)
	{
		GEngine->Exec(nullptr, *Command);
	}
}

FString UCleanSoftTissueCommonLibrary::GetMapName(const UObject* WorldContext)
{
	if (UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull) : nullptr)
	{
		return World->GetMapName();   //UE5.8返回FString短名
	}
	return FString();
}

//==================== 文本落点（战报导出/复制） ====================
//*******************************************************************平台交互*******************************************************************//


//*******************************************************************文本落点*******************************************************************//
void UCleanSoftTissueCommonLibrary::CopyToClipboard(const FString& Text)
{
	FPlatformApplicationMisc::ClipboardCopy(*Text);
}

bool UCleanSoftTissueCommonLibrary::SaveTextToSaved(const FString& FileName, const FString& Text)
{
	//只认文件名（防路径穿越），统一落Saved根，和旧logexport行为一致
	FString Safe = FileName;
	Safe.ReplaceInline(TEXT("\\"), TEXT("/"));
	if (Safe.Contains(TEXT("/")) || Safe.Contains(TEXT("..")))
	{
		print(Core, Error,
			TEXT("UCleanSoftTissueCommonLibrary::SaveTextToSaved FileName must be a plain name: %s"), *FileName);
		return false;
	}
	const FString Path = FPaths::ProjectSavedDir() / Safe;
	return FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
//*******************************************************************文本落点*******************************************************************//


//*******************************************************************控件工具*******************************************************************//
//按控件名查找UserWidget子控件
UWidget* UCleanSoftTissueCommonLibrary::FindWidgetByName(UUserWidget* HostWidget, FName WidgetName)
{
	if (!HostWidget || WidgetName.IsNone())
	{
		return nullptr;
	}
	return HostWidget->GetWidgetFromName(WidgetName);
}

//从磁盘PNG路径加载纹理并应用到UImage
bool UCleanSoftTissueCommonLibrary::SetImageBrushFromPNG(UImage* ImageWidget, const FString& FilePath, bool bMatchSize)
{
	if (!ImageWidget || FilePath.IsEmpty())
	{
		return false;
	}

	const FString ResolvedPath = ResolveDiskFilePath(FilePath);
	TMap<FString, TWeakObjectPtr<UTexture2D>>& Cache = GetRuntimeTextureCache();
	UTexture2D* Texture = nullptr;
	if (const TWeakObjectPtr<UTexture2D>* Cached = Cache.Find(ResolvedPath))
	{
		Texture = Cached->Get();
	}
	if (!IsValid(Texture))
	{
		if (!FPaths::FileExists(ResolvedPath))
		{
			return false;
		}
		Texture = LoadPNG(ResolvedPath);
		if (IsValid(Texture))
		{
			Cache.Add(ResolvedPath, Texture);
		}
	}
	if (!IsValid(Texture))
	{
		return false;
	}

	ImageWidget->SetBrushFromTexture(Texture, bMatchSize);
	return true;
}

//开关图片控件的圆形裁剪：画笔改为圆角盒绘制并复位轮廓设置，Slate按控件实际高度取半径，正方形控件即得正圆
void UCleanSoftTissueCommonLibrary::SetImageRoundClipping(UImage* ImageWidget, bool bEnable)
{
	if (!ImageWidget)
	{
		return;
	}

	//已是目标绘制类型则不重复写画笔，避免每次刷新头像都触发一次布局失效
	const ESlateBrushDrawType::Type TargetDrawType = bEnable ? ESlateBrushDrawType::RoundedBox : ESlateBrushDrawType::Image;
	const FSlateBrush& CurrentBrush = ImageWidget->GetBrush();
	if (CurrentBrush.DrawAs == TargetDrawType)
	{
		return;
	}

	//默认轮廓设置即半高半径且无描边，只裁形状，不动纹理尺寸与着色
	FSlateBrush Brush = CurrentBrush;
	Brush.DrawAs = TargetDrawType;
	Brush.OutlineSettings = FSlateBrushOutlineSettings();
	ImageWidget->SetBrush(Brush);
}
//*******************************************************************控件工具*******************************************************************//


//*******************************************************************数据表读取*******************************************************************//
//读取UDataTable的全部行名
TArray<FName> UCleanSoftTissueCommonLibrary::GetDataTableRowNames(const FString& TableAssetPath)
{
	TArray<FName> RowNames;
	if (TableAssetPath.IsEmpty())
	{
		return RowNames;
	}
	const UDataTable* DataTable = LoadObject<UDataTable>(nullptr, *TableAssetPath);
	if (!DataTable)
	{
		print(Core, Warning, TEXT("UCleanSoftTissueCommonLibrary::GetDataTableRowNames load failed path=%s"), *TableAssetPath);
		return RowNames;
	}
	DataTable->GetRowMap().GetKeys(RowNames);
	return RowNames;
}

//读取UDataTable单行所有字段并按交替键值对返回
TArray<FString> UCleanSoftTissueCommonLibrary::GetDataTableRowPairs(const FString& TableAssetPath, FName RowName)
{
	TArray<FString> ResultPairs;
	if (TableAssetPath.IsEmpty() || RowName.IsNone())
	{
		return ResultPairs;
	}
	const UDataTable* DataTable = LoadObject<UDataTable>(nullptr, *TableAssetPath);
	if (!DataTable || !DataTable->GetRowStruct())
	{
		return ResultPairs;
	}
	const uint8* RowMemory = DataTable->FindRowUnchecked(RowName);
	if (!RowMemory)
	{
		return ResultPairs;
	}
	for (TFieldIterator<FProperty> It(DataTable->GetRowStruct()); It; ++It)
	{
		const FProperty* Property = *It;
		ResultPairs.Add(Property->GetName());
		ResultPairs.Add(ExtractPropertyAsString(Property, RowMemory));
	}
	return ResultPairs;
}
//*******************************************************************数据表读取*******************************************************************//
