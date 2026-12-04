//无头烤UI命令：按2560x1440（16:9）与Hallmark v2.0宋院宣卷视觉规范烤制WBP_MainShell, WBP_BattleHUD与WBP_GM
#include "Z_Editor/CleanSoftTissueBakeUICommandlet.h"

#if WITH_EDITOR

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AutomatedAssetImportData.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UnLuaInterface.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectGlobals.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"

namespace
{
	//2560x1440原生16:9画布
	constexpr float CanvasWidth = 2560.0f;
	constexpr float CanvasHeight = 1440.0f;
	constexpr float SafeMargin = 58.0f;
	constexpr float ShellMargin = 48.0f;
	constexpr int32 BattleLogLineCount = 8;
	constexpr int32 PrepPoolCapacity = 84;
	constexpr int32 OccChipCapacity = 54;

	//UMG pt字号与1920x1080 CSS px对齐
	constexpr int32 FontSizeMicro = 12;
	constexpr int32 FontSizeCaption = 14;
	constexpr int32 FontSizeBody = 16;
	constexpr int32 FontSizeTitle = 20;
	constexpr int32 FontSizeHero = 28;
	constexpr int32 FontSizeDisplay = 38;

	//sRGB转为UE线性色
	FLinearColor FromSrgb(uint8 Red, uint8 Green, uint8 Blue, uint8 Alpha = 255)
	{
		return FLinearColor::FromSRGBColor(FColor(Red, Green, Blue, Alpha));
	}

	//Hallmark v2.0宋院宣卷 （Atelier / 千里青绿） 色板
	const FLinearColor ColorPaper = FromSrgb(0xF6, 0xF0, 0xE3);
	const FLinearColor ColorPaper2 = FromSrgb(0xED, 0xE6, 0xD5);
	const FLinearColor ColorPaper3 = FromSrgb(0xE2, 0xD9, 0xC5);
	const FLinearColor ColorSheet = FromSrgb(0xFC, 0xF9, 0xF1);
	const FLinearColor ColorSheetHUD = FLinearColor(0.975f, 0.955f, 0.905f, 0.95f);
	const FLinearColor ColorSilkBg = ColorPaper;
	const FLinearColor ColorSilkPanel = ColorSheet;
	const FLinearColor ColorInk = FromSrgb(0x11, 0x1B, 0x1C);
	const FLinearColor ColorInkMid = FromSrgb(0x2B, 0x3B, 0x3C);
	const FLinearColor ColorInkDim = FromSrgb(0x56, 0x67, 0x68);
	const FLinearColor ColorRule = FromSrgb(0xC8, 0xC0, 0xAF);
	const FLinearColor ColorRule2 = FromSrgb(0x1D, 0x56, 0x58);
	const FLinearColor ColorQingluDeep = FromSrgb(0x0F, 0x38, 0x3A);
	const FLinearColor ColorQinglu = FromSrgb(0x1B, 0x5D, 0x60);
	const FLinearColor ColorQingluBorder = ColorRule2;
	const FLinearColor ColorQingluFill = FromSrgb(0xD3, 0xE9, 0xE5);
	const FLinearColor ColorQingluHover = FromSrgb(0xC3, 0xE0, 0xDB);
	const FLinearColor ColorQingluPress = FromSrgb(0xB0, 0xD4, 0xCE);
	const FLinearColor ColorAccentInk = FromSrgb(0xFB, 0xF8, 0xF0);
	const FLinearColor ColorGoldFill = FromSrgb(0xF9, 0xF2, 0xDF);
	const FLinearColor ColorGoldHover = FromSrgb(0xFF, 0xF9, 0xEB);
	const FLinearColor ColorGoldPress = FromSrgb(0xEC, 0xDC, 0xB8);
	const FLinearColor ColorGoldBorder = FromSrgb(0xB9, 0x8B, 0x38);
	const FLinearColor ColorGoldText = FromSrgb(0x8F, 0x60, 0x12);
	const FLinearColor ColorGoldTrail = FromSrgb(0xB9, 0x8B, 0x38);
	const FLinearColor ColorOchre = FromSrgb(0xA9, 0x7D, 0x47);
	const FLinearColor ColorSeal = FromSrgb(0xB3, 0x34, 0x29);
	const FLinearColor ColorSealBg = FromSrgb(0xF6, 0xDF, 0xDB);
	const FLinearColor ColorGuide = FLinearColor(0.06f, 0.24f, 0.25f, 0.28f);
	const FLinearColor ColorScrimBanner = FLinearColor(0.96f, 0.94f, 0.89f, 0.90f);
	const FLinearColor ColorGhostBorder = FLinearColor(0.11f, 0.34f, 0.35f, 0.38f);
	const FLinearColor ColorCardHover = FLinearColor(0.11f, 0.36f, 0.38f, 0.08f);
	const FLinearColor ColorCardPress = FLinearColor(0.11f, 0.36f, 0.38f, 0.16f);
	const FLinearColor ColorDivider = ColorRule;
	const FLinearColor ColorScrimMask = FLinearColor(0.07f, 0.11f, 0.11f, 0.40f);
	const FLinearColor ColorClear = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);

	FVector2D Vec2(float X, float Y)
	{
		return FVector2D(X, Y);
	}

	template <typename WidgetType, typename NameType>
	WidgetType* CreateTreeWidget(UWidgetTree* WidgetTree, NameType&& WidgetName)
	{
		return NewObject<WidgetType>(WidgetTree, FName(Forward<NameType>(WidgetName)));
	}

	UTexture2D* GetWhiteSquareTexture()
	{
		static UTexture2D* WhiteTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
		if (!WhiteTex)
		{
			WhiteTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
		}
		return WhiteTex;
	}

	//保存单个对象包到磁盘
	bool SaveAssetPackage(UObject* AssetObject)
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
		return UPackage::SavePackage(Package, nullptr, *FileName, SaveArgs);
	}

	//从Content/Art/ui批量导入最新PNG贴图到/Game/Art/ui并应用UI纹理设置
	TMap<FString, UTexture2D*>& GetUITextureCache()
	{
		static TMap<FString, UTexture2D*> TextureCache;
		return TextureCache;
	}

	bool ImportAllUITextures()
	{
		GetUITextureCache().Reset();
		const FString SourceDirectory = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Art/ui"));
		TArray<FString> PngFiles;
		IFileManager::Get().FindFiles(PngFiles, *(SourceDirectory / TEXT("*.png")), true, false);
		if (PngFiles.Num() == 0)
		{
			print(UI, Warning, TEXT("UCleanSoftTissueBakeUICommandlet::ImportAllUITextures no png files in %s"), *SourceDirectory);
			return true;
		}

		TArray<FString> FullFilenames;
		for (const FString& FileName : PngFiles)
		{
			FullFilenames.Add(SourceDirectory / FileName);
		}

		UAutomatedAssetImportData* ImportData = NewObject<UAutomatedAssetImportData>();
		ImportData->bReplaceExisting = true;
		ImportData->bSkipReadOnly = false;
		ImportData->DestinationPath = TEXT("/Game/Art/ui");
		ImportData->Filenames = FullFilenames;

		FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"));
		AssetToolsModule.Get().ImportAssetsAutomated(ImportData);

		for (const FString& FileName : PngFiles)
		{
			const FString BaseName = FPaths::GetBaseFilename(FileName);
			const FString ObjectPath = FString::Printf(TEXT("/Game/Art/ui/%s.%s"), *BaseName, *BaseName);
			UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *ObjectPath);
			if (!Texture)
			{
				print(UI, Error, TEXT("UCleanSoftTissueBakeUICommandlet::ImportAllUITextures load failed path=%s"), *ObjectPath);
				return false;
			}
			Texture->LODGroup = TEXTUREGROUP_UI;
			Texture->MipGenSettings = TMGS_NoMipmaps;
			Texture->SRGB = true;
			Texture->NeverStream = true;
			Texture->UpdateResource();
			Texture->MarkPackageDirty();
			SaveAssetPackage(Texture);
			GetUITextureCache().Add(BaseName, Texture);
		}
		print(UI, Display, TEXT("UCleanSoftTissueBakeUICommandlet::ImportAllUITextures imported count=%d"), GetUITextureCache().Num());
		return true;
	}

	UTexture2D* GetUITexture(const FString& AssetShortName)
	{
		if (UTexture2D* const* Found = GetUITextureCache().Find(AssetShortName))
		{
			return *Found;
		}
		const FString ObjectPath = FString::Printf(TEXT("/Game/Art/ui/%s.%s"), *AssetShortName, *AssetShortName);
		UTexture2D* Loaded = LoadObject<UTexture2D>(nullptr, *ObjectPath);
		if (Loaded)
		{
			GetUITextureCache().Add(AssetShortName, Loaded);
		}
		return Loaded;
	}

	FSlateBrush MakeRoundedBrush(const FLinearColor& FillColor, float Radius,
		const FLinearColor& OutlineColor = ColorClear, float OutlineWidth = 0.0f)
	{
		FSlateBrush Brush;
		if (UTexture2D* Texture = GetWhiteSquareTexture())
		{
			Brush.SetResourceObject(Texture);
		}
		if (Radius <= 0.0f && OutlineWidth <= 0.0f)
		{
			Brush.DrawAs = ESlateBrushDrawType::Box;
		}
		else
		{
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
			Brush.OutlineSettings.Color = OutlineColor;
			Brush.OutlineSettings.Width = OutlineWidth;
		}
		Brush.TintColor = FSlateColor(FillColor);
		return Brush;
	}

	FSlateBrush MakeTextureBrush(const FString& AssetShortName, ESlateBrushDrawType::Type DrawType = ESlateBrushDrawType::Image,
		const FMargin& NineSliceMargin = FMargin(0.0f), const FLinearColor& Tint = FLinearColor::White)
	{
		FSlateBrush Brush;
		UTexture2D* Texture = GetUITexture(AssetShortName);
		if (Texture)
		{
			Brush.SetResourceObject(Texture);
			Brush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
		}
		else if (UTexture2D* Fallback = GetWhiteSquareTexture())
		{
			Brush.SetResourceObject(Fallback);
		}
		Brush.DrawAs = DrawType;
		Brush.Margin = NineSliceMargin;
		Brush.TintColor = FSlateColor(Tint);
		return Brush;
	}

	UCanvasPanelSlot* AddToCanvas(UCanvasPanel* Canvas, UWidget* ChildWidget, FVector2D Position, FVector2D Size, int32 ZOrder)
	{
		UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(ChildWidget);
		if (CanvasSlot)
		{
			CanvasSlot->SetPosition(Position);
			CanvasSlot->SetSize(Size);
			CanvasSlot->SetZOrder(ZOrder);
		}
		return CanvasSlot;
	}

	//创建静态或占位文本控件（允许可选换行）
	UTextBlock* MakeText(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FString& TextValue, int32 FontSize, const FLinearColor& TextColor,
		FVector2D Position, FVector2D Size, int32 ZOrder,
		ETextJustify::Type Justification = ETextJustify::Left, bool bAutoWrap = false)
	{
		UTextBlock* TextWidget = CreateTreeWidget<UTextBlock>(Tree, Name);
		TextWidget->SetText(FText::FromString(TextValue));
		FSlateFontInfo FontInfo = TextWidget->GetFont();
		FontInfo.Size = FontSize;
		TextWidget->SetFont(FontInfo);
		TextWidget->SetColorAndOpacity(FSlateColor(TextColor));
		TextWidget->SetAutoWrapText(bAutoWrap);
		TextWidget->SetJustification(Justification);
		TextWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		AddToCanvas(Canvas, TextWidget, Position, Size, ZOrder);
		return TextWidget;
	}

	UImage* MakeFlatImage(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FLinearColor& Color, FVector2D Position, FVector2D Size, int32 ZOrder)
	{
		UImage* ImageWidget = CreateTreeWidget<UImage>(Tree, Name);
		FSlateBrush Brush;
		if (UTexture2D* Texture = GetWhiteSquareTexture())
		{
			Brush.SetResourceObject(Texture);
		}
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.TintColor = FSlateColor(Color);
		ImageWidget->SetBrush(Brush);
		ImageWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		AddToCanvas(Canvas, ImageWidget, Position, Size, ZOrder);
		return ImageWidget;
	}

	UImage* MakeTexturedImage(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FString& TextureShortName, FVector2D Position, FVector2D Size, int32 ZOrder,
		ESlateBrushDrawType::Type DrawType = ESlateBrushDrawType::Image,
		const FMargin& NineSliceMargin = FMargin(0.0f), const FLinearColor& Tint = FLinearColor::White)
	{
		UImage* ImageWidget = CreateTreeWidget<UImage>(Tree, Name);
		ImageWidget->SetBrush(MakeTextureBrush(TextureShortName, DrawType, NineSliceMargin, Tint));
		ImageWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		AddToCanvas(Canvas, ImageWidget, Position, Size, ZOrder);
		return ImageWidget;
	}

	//宋刻双线装裱栏线（--rule-double）
	void MakeDoubleRule(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& NamePrefix,
		FVector2D Position, float Width, const FLinearColor& RuleColor, int32 ZOrder)
	{
		MakeFlatImage(Tree, Canvas, NamePrefix + TEXT("_Top"), RuleColor, Position, Vec2(Width, 2.0f), ZOrder);
		MakeFlatImage(Tree, Canvas, NamePrefix + TEXT("_Bot"), RuleColor, Vec2(Position.X, Position.Y + 5.0f), Vec2(Width, 1.5f), ZOrder);
	}

	//矩形1px/2px边框线框（无底色，仅四边细线）
	void MakeBoxHairline(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& NamePrefix,
		FVector2D Position, FVector2D Size, const FLinearColor& LineColor, float Thickness, int32 ZOrder)
	{
		MakeFlatImage(Tree, Canvas, NamePrefix + TEXT("_T"), LineColor, Position, Vec2(Size.X, Thickness), ZOrder);
		MakeFlatImage(Tree, Canvas, NamePrefix + TEXT("_B"), LineColor, Vec2(Position.X, Position.Y + Size.Y - Thickness), Vec2(Size.X, Thickness), ZOrder);
		MakeFlatImage(Tree, Canvas, NamePrefix + TEXT("_L"), LineColor, Position, Vec2(Thickness, Size.Y), ZOrder);
		MakeFlatImage(Tree, Canvas, NamePrefix + TEXT("_R"), LineColor, Vec2(Position.X + Size.X - Thickness, Position.Y), Vec2(Thickness, Size.Y), ZOrder);
	}

	//宋院宣卷外框与6px内嵌双线装裱细框（中心透明，不遮挡舞台）
	void MakeFramePerimeter(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& NamePrefix, int32 ZOrder)
	{
		MakeBoxHairline(Tree, Canvas, NamePrefix + TEXT("_Outer"), Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), ColorRule2, 2.0f, ZOrder);
		MakeBoxHairline(Tree, Canvas, NamePrefix + TEXT("_Inner"), Vec2(8.0f, 8.0f), Vec2(CanvasWidth - 16.0f, CanvasHeight - 16.0f), ColorGuide, 1.0f, ZOrder);
	}

	//朱砂/石青方印标签（.seal-chop）
	UTextBlock* MakeSealChop(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& NamePrefix,
		const FString& LabelText, FVector2D Position, FVector2D Size, int32 ZOrder,
		bool bOutline = false, const FLinearColor& FillColor = ColorSeal, int32 FontSize = FontSizeMicro)
	{
		const FLinearColor BgCol = bOutline ? ColorSealBg : FillColor;
		const FLinearColor TxtCol = bOutline ? FillColor : ColorAccentInk;
		MakeFlatImage(Tree, Canvas, TEXT("Bg_") + NamePrefix, BgCol, Position, Size, ZOrder);
		if (bOutline)
		{
			MakeBoxHairline(Tree, Canvas, TEXT("Border_") + NamePrefix, Position, Size, FillColor, 1.0f, ZOrder + 1);
		}
		return MakeText(Tree, Canvas, TEXT("Txt_") + NamePrefix, LabelText, FontSize, TxtCol,
			Vec2(Position.X, Position.Y + FMath::Max(1.0f, (Size.Y - FontSize * 1.4f) * 0.5f - 1.0f)),
			Vec2(Size.X, Size.Y), ZOrder + 2, ETextJustify::Center);
	}

	//纯色底与边框的圆角纸面井（替代厚重9-slice木轴卡片）
	UImage* MakeOutlinedSurface(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FLinearColor& FillColor, const FLinearColor& OutlineColor, float OutlineWidth, float Radius,
		FVector2D Position, FVector2D Size, int32 ZOrder)
	{
		UImage* ImageWidget = CreateTreeWidget<UImage>(Tree, Name);
		ImageWidget->SetBrush(MakeRoundedBrush(FillColor, Radius, OutlineColor, OutlineWidth));
		ImageWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		AddToCanvas(Canvas, ImageWidget, Position, Size, ZOrder);
		return ImageWidget;
	}

	//纯色扁平血条（支持枯金缓降残影与左右镜像）
	UProgressBar* MakeFlatProgressBar(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FLinearColor& FillColor, const FLinearColor& TrackColor,
		FVector2D Position, FVector2D Size, int32 ZOrder, float InitialPercent = 1.0f,
		EProgressBarFillType::Type FillType = EProgressBarFillType::LeftToRight)
	{
		UProgressBar* BarWidget = CreateTreeWidget<UProgressBar>(Tree, Name);
		FProgressBarStyle Style;
		if (TrackColor.A <= 0.0f)
		{
			Style.BackgroundImage.DrawAs = ESlateBrushDrawType::NoDrawType;
		}
		else if (UTexture2D* WhiteTex = GetWhiteSquareTexture())
		{
			Style.BackgroundImage.SetResourceObject(WhiteTex);
			Style.BackgroundImage.DrawAs = ESlateBrushDrawType::Image;
			Style.BackgroundImage.TintColor = FSlateColor(TrackColor);
		}
		if (UTexture2D* WhiteTex = GetWhiteSquareTexture())
		{
			Style.FillImage.SetResourceObject(WhiteTex);
			Style.FillImage.DrawAs = ESlateBrushDrawType::Image;
			Style.FillImage.TintColor = FSlateColor(FillColor);
		}
		Style.MarqueeImage = Style.FillImage;
		BarWidget->SetWidgetStyle(Style);
		BarWidget->SetFillColorAndOpacity(FLinearColor::White);
		BarWidget->SetBarFillType(FillType);
		BarWidget->SetPercent(InitialPercent);
		BarWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		AddToCanvas(Canvas, BarWidget, Position, Size, ZOrder);
		return BarWidget;
	}

	//构建带上下乌木玉牙轴杆的宋画立轴面板容器
	UCanvasPanel* MakeScrollMountPanel(UWidgetTree* Tree, UCanvasPanel* ParentCanvas, const FString& Name,
		const FString& BgTextureName, FVector2D Position, FVector2D Size, int32 ZOrder, bool bWithRods = true)
	{
		UCanvasPanel* Panel = CreateTreeWidget<UCanvasPanel>(Tree, Name);
		AddToCanvas(ParentCanvas, Panel, Position, Size, ZOrder);
		const FMargin BoxMargin(16.0f / 256.0f);
		MakeTexturedImage(Tree, Panel, TEXT("Bg_") + Name, BgTextureName, Vec2(0.0f, 0.0f), Size, 0, ESlateBrushDrawType::Box, BoxMargin);
		if (bWithRods)
		{
			const FMargin RodMargin(32.0f / 1024.0f, 0.0f);
			MakeTexturedImage(Tree, Panel, TEXT("RodTop_") + Name, TEXT("ui_rod_bar"),
				Vec2(-18.0f, -10.0f), Vec2(Size.X + 36.0f, 24.0f), 8, ESlateBrushDrawType::Box, RodMargin);
			MakeTexturedImage(Tree, Panel, TEXT("RodBot_") + Name, TEXT("ui_rod_bar"),
				Vec2(-18.0f, Size.Y - 14.0f), Vec2(Size.X + 36.0f, 24.0f), 8, ESlateBrushDrawType::Box, RodMargin);
		}
		return Panel;
	}

	struct FButtonSkin
	{
		FLinearColor NormalFill;
		FLinearColor HoverFill;
		FLinearColor PressedFill;
		FLinearColor OutlineColor;
		FLinearColor TextColor;
		float Radius;
		float OutlineWidth;
	};

	//Hallmark v2.0宋院宣卷矩形按钮样式（Radius=0+FixedRadius，全底色响应悬停/按下）
	const FButtonSkin SkinSealSolid { ColorSeal, ColorInk, ColorInkMid, ColorSeal, ColorAccentInk, 0.0f, 2.0f };
	const FButtonSkin SkinPillWhite { FLinearColor::White, FLinearColor(0.95f, 0.94f, 0.91f, 1.0f), FLinearColor(0.89f, 0.87f, 0.83f, 1.0f), ColorRule, ColorInkMid, 0.0f, 1.0f };
	const FButtonSkin SkinSealLight { ColorQingluFill, ColorQingluHover, ColorQingluPress, ColorQingluBorder, ColorQingluDeep, 0.0f, 1.5f };
	const FButtonSkin SkinGoldLight { ColorGoldFill, ColorGoldHover, ColorGoldPress, ColorGoldBorder, ColorInkMid, 0.0f, 1.0f };
	const FButtonSkin SkinGhostLight { ColorPaper, ColorPaper2, ColorPaper3, ColorRule, ColorInkMid, 0.0f, 1.0f };
	const FButtonSkin SkinDangerLight { ColorSheet, ColorSealBg, ColorSealBg, ColorSeal, ColorSeal, 0.0f, 1.0f };
	const FButtonSkin SkinTransparentCard { ColorClear, ColorCardHover, ColorCardPress, ColorClear, ColorInk, 0.0f, 0.0f };

	UButton* MakeButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FString& LabelText, FVector2D Position, FVector2D Size, int32 ZOrder,
		const FButtonSkin& Skin, int32 FontSize = FontSizeBody)
	{
		UButton* ButtonWidget = CreateTreeWidget<UButton>(Tree, Name);
		FButtonStyle Style;
		Style.Normal = MakeRoundedBrush(Skin.NormalFill, Skin.Radius, Skin.OutlineColor, Skin.OutlineWidth);
		Style.Hovered = MakeRoundedBrush(Skin.HoverFill, Skin.Radius, Skin.OutlineColor, Skin.OutlineWidth);
		Style.Pressed = MakeRoundedBrush(Skin.PressedFill, Skin.Radius, Skin.OutlineColor, Skin.OutlineWidth);
		Style.Disabled = Style.Normal;
		Style.NormalPadding = FMargin(6.0f, 3.0f);
		Style.PressedPadding = FMargin(6.0f, 3.0f);
		ButtonWidget->SetStyle(Style);

		UTextBlock* TextWidget = CreateTreeWidget<UTextBlock>(Tree, TEXT("Txt_") + Name);
		TextWidget->SetText(FText::FromString(LabelText));
		FSlateFontInfo FontInfo = TextWidget->GetFont();
		FontInfo.Size = FontSize;
		TextWidget->SetFont(FontInfo);
		TextWidget->SetColorAndOpacity(FSlateColor(Skin.TextColor));
		TextWidget->SetJustification(ETextJustify::Center);
		ButtonWidget->AddChild(TextWidget);
		if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(TextWidget->Slot))
		{
			ButtonSlot->SetHorizontalAlignment(HAlign_Center);
			ButtonSlot->SetVerticalAlignment(VAlign_Center);
		}

		AddToCanvas(Canvas, ButtonWidget, Position, Size, ZOrder);
		return ButtonWidget;
	}

	//创建透明矩形覆盖点击热区（全块底色改变，无椭圆高亮）
	UButton* MakeOverlayButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		FVector2D Position, FVector2D Size, int32 ZOrder)
	{
		UButton* ButtonWidget = CreateTreeWidget<UButton>(Tree, Name);
		FButtonStyle Style;
		Style.Normal = MakeRoundedBrush(ColorClear, 0.0f);
		Style.Hovered = MakeRoundedBrush(ColorCardHover, 0.0f, ColorQingluBorder, 1.0f);
		Style.Pressed = MakeRoundedBrush(ColorCardPress, 0.0f, ColorQinglu, 1.5f);
		Style.Disabled = Style.Normal;
		Style.NormalPadding = FMargin(0.0f);
		Style.PressedPadding = FMargin(0.0f);
		ButtonWidget->SetStyle(Style);
		AddToCanvas(Canvas, ButtonWidget, Position, Size, ZOrder);
		return ButtonWidget;
	}

	UEditableTextBox* MakeEditableBox(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FString& InitialText, const FString& HintText, FVector2D Position, FVector2D Size, int32 ZOrder, int32 FontSize = FontSizeMicro)
	{
		UEditableTextBox* BoxWidget = CreateTreeWidget<UEditableTextBox>(Tree, Name);
		if (!InitialText.IsEmpty())
		{
			BoxWidget->SetText(FText::FromString(InitialText));
		}
		if (!HintText.IsEmpty())
		{
			BoxWidget->SetHintText(FText::FromString(HintText));
		}
		BoxWidget->WidgetStyle.TextStyle.Font.Size = FontSize;
		BoxWidget->WidgetStyle.TextStyle.ColorAndOpacity = FSlateColor(ColorInk);
		BoxWidget->WidgetStyle.BackgroundColor = FSlateColor(FLinearColor::White);
		BoxWidget->WidgetStyle.ForegroundColor = FSlateColor(ColorInk);
		BoxWidget->WidgetStyle.BackgroundImageNormal = MakeRoundedBrush(ColorSheet, 0.0f, ColorRule2, 1.0f);
		BoxWidget->WidgetStyle.BackgroundImageHovered = MakeRoundedBrush(ColorSheet, 0.0f, ColorQinglu, 1.0f);
		BoxWidget->WidgetStyle.BackgroundImageFocused = MakeRoundedBrush(ColorSheet, 0.0f, ColorSeal, 1.5f);
		BoxWidget->WidgetStyle.Padding = FMargin(10.0f, 6.0f);
		AddToCanvas(Canvas, BoxWidget, Position, Size, ZOrder);
		return BoxWidget;
	}

	UComboBoxString* MakeComboBox(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const TArray<FString>& Options, const FString& DefaultOption, FVector2D Position, FVector2D Size, int32 ZOrder)
	{
		UComboBoxString* ComboWidget = CreateTreeWidget<UComboBoxString>(Tree, Name);
		for (const FString& Option : Options)
		{
			ComboWidget->AddOption(Option);
		}
		ComboWidget->SetSelectedOption(DefaultOption);
		AddToCanvas(Canvas, ComboWidget, Position, Size, ZOrder);
		return ComboWidget;
	}

	//=====================================================================================
	//WBP_MainShell顶栏：宋院宣卷双线卷首题跋（移除左侧废弃导轨与空壳分页）
	//=====================================================================================
	void BuildMainChrome(UWidgetTree* Tree, UCanvasPanel* Root)
	{
		MakeFlatImage(Tree, Root, TEXT("Bg_MainPaper"), ColorPaper, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);
		MakeTexturedImage(Tree, Root, TEXT("Img_MainBgScroll"), TEXT("ui_bg_qianli"),
			Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 1, ESlateBrushDrawType::Image,
			FMargin(0.0f), FLinearColor(1.0f, 1.0f, 1.0f, 0.18f));
		MakeFramePerimeter(Tree, Root, TEXT("Frame_MainShell"), 40);

		const float HeaderWidth = CanvasWidth - ShellMargin * 2.0f;
		UCanvasPanel* PoemHeader = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("PoemHeader"));
		AddToCanvas(Root, PoemHeader, Vec2(ShellMargin, 36.0f), Vec2(HeaderWidth, 86.0f), 26);

		MakeSealChop(Tree, PoemHeader, TEXT("HdrChop"), TEXT("论剑"), Vec2(0.0f, 14.0f), Vec2(70.0f, 38.0f), 2, false, ColorSeal, FontSizeCaption);
		MakeText(Tree, PoemHeader, TEXT("Txt_HdrTitle"), TEXT("寒潭论剑 / 演武布阵台"), 32, ColorInk,
			Vec2(88.0f, 6.0f), Vec2(480.0f, 52.0f), 2);
		MakeText(Tree, PoemHeader, TEXT("Txt_HdrSub"), TEXT("携 1 只灵宠与 1 门主动招式, 任意搭配心法秘术, 择定强敌后即可开战"), FontSizeCaption, ColorInkDim,
			Vec2(576.0f, 22.0f), Vec2(1280.0f, 32.0f), 2);

		MakeDoubleRule(Tree, PoemHeader, TEXT("Img_HdrDivider"), Vec2(0.0f, 76.0f), HeaderWidth, ColorRule2, 2);
	}

	//=====================================================================================
	//WBP_MainShell主体：双栏黄金分割（5 : 6.5）零套娃乌丝栏演武配装台
	//=====================================================================================
	void BuildMainBattlePrepPage(UWidgetTree* Tree, UCanvasPanel* Root)
	{
		UCanvasPanel* PagePrep = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Page_BattlePrep"));
		AddToCanvas(Root, PagePrep, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 12);

		const float WorkspaceTop = 142.0f;
		const float WorkspaceHeight = 1246.0f;
		const float LeftWidth = 1052.0f;
		const float ColumnGap = 32.0f;
		const float RightLeft = ShellMargin + LeftWidth + ColumnGap;
		const float RightWidth = CanvasWidth - ShellMargin - RightLeft;

		//-------------------- 左栏：对弈预览井 + 三象出战槽 + 秘术横卷带 + 回合命令行 --------------------
		UCanvasPanel* PrepLeft = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_PrepLeft"));
		AddToCanvas(PagePrep, PrepLeft, Vec2(ShellMargin, WorkspaceTop), Vec2(LeftWidth, WorkspaceHeight), 2);

		//1. 对弈预览井 （Rung 3: Sheet well + 顶2px/底1px线 + 4项数值对比带）
		UCanvasPanel* DuelBanner = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_PrepDuel"));
		AddToCanvas(PrepLeft, DuelBanner, Vec2(0.0f, 0.0f), Vec2(LeftWidth, 312.0f), 2);
		MakeFlatImage(Tree, DuelBanner, TEXT("Img_PrepDuelBg"), ColorSheet, Vec2(0.0f, 0.0f), Vec2(LeftWidth, 312.0f), 0);
		MakeFlatImage(Tree, DuelBanner, TEXT("Line_PrepDuelTop"), ColorRule2, Vec2(0.0f, 0.0f), Vec2(LeftWidth, 2.0f), 4);
		MakeFlatImage(Tree, DuelBanner, TEXT("Line_PrepDuelBot"), ColorRule, Vec2(0.0f, 311.0f), Vec2(LeftWidth, 1.0f), 4);

		//我方对弈簇
		MakeTexturedImage(Tree, DuelBanner, TEXT("Frame_PrepDuelHero"), TEXT("ui_circle_frame_qinglu"),
			Vec2(24.0f, 40.0f), Vec2(96.0f, 96.0f), 2);
		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelHero"), TEXT("ui_ico_home"),
			Vec2(32.0f, 48.0f), Vec2(80.0f, 80.0f), 3);
		MakeTexturedImage(Tree, DuelBanner, TEXT("Frame_PrepDuelPet"), TEXT("ui_circle_frame_qinglu"),
			Vec2(92.0f, 88.0f), Vec2(50.0f, 50.0f), 4);
		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelPet"), TEXT("ui_ico_home"),
			Vec2(97.0f, 93.0f), Vec2(40.0f, 40.0f), 5);

		MakeSealChop(Tree, DuelBanner, TEXT("PrepAllyChop"), TEXT("我方"), Vec2(158.0f, 40.0f), Vec2(54.0f, 28.0f), 3, false, ColorQinglu, FontSizeMicro);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepAllyTitle"), TEXT("无名剑修 / 灵狐"), 19, ColorInk,
			Vec2(222.0f, 36.0f), Vec2(232.0f, 36.0f), 3);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepAllySub"), TEXT("招式: 斩仙剑诀 / 秘术 0 门"), 13, ColorInkMid,
			Vec2(158.0f, 80.0f), Vec2(296.0f, 30.0f), 3);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepAllyPower"), TEXT("我方综合评估 12,480"), 15, ColorQinglu,
			Vec2(158.0f, 114.0f), Vec2(296.0f, 32.0f), 3);

		//中央弈印与先手提示
		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelCenterSeal"), TEXT("ui_circle_frame_qinglu"),
			Vec2(488.0f, 38.0f), Vec2(76.0f, 76.0f), 3);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepDuelCenterSeal"), TEXT("弈"), 26, ColorSeal,
			Vec2(488.0f, 50.0f), Vec2(76.0f, 52.0f), 4, ETextJustify::Center);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepSpeedHint"), TEXT("我方先手 (320:260)"), 12, ColorInkDim,
			Vec2(436.0f, 124.0f), Vec2(180.0f, 28.0f), 3, ETextJustify::Center);

		//敌方对弈簇
		MakeTexturedImage(Tree, DuelBanner, TEXT("Frame_PrepDuelEnemy"), TEXT("ui_circle_frame_seal"),
			Vec2(LeftWidth - 120.0f, 40.0f), Vec2(96.0f, 96.0f), 2);
		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelEnemy"), TEXT("ui_ico_battle"),
			Vec2(LeftWidth - 112.0f, 48.0f), Vec2(80.0f, 80.0f), 3);
		UImage* DuelFoePetFrame = MakeTexturedImage(Tree, DuelBanner, TEXT("Frame_PrepDuelFoePet"), TEXT("ui_circle_frame_seal"),
			Vec2(LeftWidth - 148.0f, 88.0f), Vec2(50.0f, 50.0f), 4);
		UImage* DuelFoePetImg = MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelFoePet"), TEXT("ui_ico_battle"),
			Vec2(LeftWidth - 143.0f, 93.0f), Vec2(40.0f, 40.0f), 5);
		DuelFoePetFrame->SetVisibility(ESlateVisibility::Collapsed);
		DuelFoePetImg->SetVisibility(ESlateVisibility::Collapsed);

		MakeSealChop(Tree, DuelBanner, TEXT("PrepEnemyChop"), TEXT("强敌"), Vec2(LeftWidth - 212.0f, 40.0f), Vec2(54.0f, 28.0f), 3, false, ColorSeal, FontSizeMicro);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepEnemyTitle"), TEXT("镇双山 / 白泽"), 19, ColorInk,
			Vec2(LeftWidth - 454.0f, 36.0f), Vec2(232.0f, 36.0f), 3, ETextJustify::Right);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepEnemySub"), TEXT("敌方绝技: 青莲断岳剑诀 / 秘术 2 门"), 13, ColorInkMid,
			Vec2(LeftWidth - 454.0f, 80.0f), Vec2(296.0f, 30.0f), 3, ETextJustify::Right);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepEnemyPower"), TEXT("敌方综合评估 18,420"), 15, ColorSeal,
			Vec2(LeftWidth - 454.0f, 114.0f), Vec2(296.0f, 32.0f), 3, ETextJustify::Right);

		//4格数值对比带
		const float StripTop = 206.0f;
		const float StripWidth = LeftWidth - 48.0f;
		const float ColWidth = StripWidth / 4.0f;
		MakeFlatImage(Tree, DuelBanner, TEXT("Line_PrepStatStrip"), ColorRule, Vec2(24.0f, StripTop), Vec2(StripWidth, 1.0f), 3);

		struct FStatPairDef { const TCHAR* Label; const TCHAR* AllyKey; const TCHAR* FoeKey; const TCHAR* InitAlly; const TCHAR* InitFoe; bool bFoeMuted; };
		const FStatPairDef StatPairs[4] = {
			{ TEXT("攻击 (我方 / 敌方)"), TEXT("Txt_CmpAtkAlly"), TEXT("Txt_CmpAtkFoe"), TEXT("2,460"), TEXT("2,350"), false },
			{ TEXT("防御 (我方 / 敌方)"), TEXT("Txt_CmpDefAlly"), TEXT("Txt_CmpDefFoe"), TEXT("885"),   TEXT("1,180"), false },
			{ TEXT("气血 (我方 / 敌方)"), TEXT("Txt_CmpHpAlly"),  TEXT("Txt_CmpHpFoe"),  TEXT("12,450"),TEXT("21,500"),false },
			{ TEXT("速度与满怒阈值"),     TEXT("Txt_CmpSpdPair"), TEXT("Txt_CmpRageCap"),TEXT("320 vs 275"), TEXT("怒 10,000"), true },
		};
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const float ColX = 24.0f + Index * ColWidth;
			const float PadX = (Index == 0) ? 0.0f : 12.0f;
			if (Index > 0)
			{
				MakeFlatImage(Tree, DuelBanner, FString::Printf(TEXT("Line_PrepStatCol_%d"), Index),
					ColorRule, Vec2(ColX, StripTop + 14.0f), Vec2(1.0f, 70.0f), 3);
			}
			MakeText(Tree, DuelBanner, FString::Printf(TEXT("Lbl_CmpStat_%d"), Index), StatPairs[Index].Label, 12, ColorInkDim,
				Vec2(ColX + PadX, StripTop + 14.0f), Vec2(ColWidth - PadX - 10.0f, 26.0f), 3);
			MakeText(Tree, DuelBanner, StatPairs[Index].AllyKey, StatPairs[Index].InitAlly, 16, ColorQinglu,
				Vec2(ColX + PadX, StripTop + 48.0f), Vec2((ColWidth - PadX - 10.0f) * 0.56f, 32.0f), 3);
			MakeText(Tree, DuelBanner, StatPairs[Index].FoeKey, StatPairs[Index].InitFoe, StatPairs[Index].bFoeMuted ? 13 : 16,
				StatPairs[Index].bFoeMuted ? ColorInkDim : ColorSeal,
				Vec2(ColX + PadX + (ColWidth - PadX - 10.0f) * 0.44f, StripTop + (StatPairs[Index].bFoeMuted ? 51.0f : 48.0f)),
				Vec2((ColWidth - PadX - 10.0f) * 0.56f, 32.0f), 3, ETextJustify::Right);
		}

		//2. 三象核心出战槽Section Header
		const float SectionTop = 330.0f;
		MakeFlatImage(Tree, PrepLeft, TEXT("Line_PrepSlotsTop"), ColorInk, Vec2(0.0f, SectionTop), Vec2(LeftWidth, 2.0f), 3);
		MakeFlatImage(Tree, PrepLeft, TEXT("Img_PrepSlotsLine"), ColorRule, Vec2(0.0f, SectionTop + 45.0f), Vec2(LeftWidth, 1.0f), 3);
		MakeSealChop(Tree, PrepLeft, TEXT("PrepSlots"), TEXT("阵席"), Vec2(0.0f, SectionTop + 9.0f), Vec2(62.0f, 28.0f), 3, true, ColorSeal, FontSizeMicro);
		MakeText(Tree, PrepLeft, TEXT("Txt_PrepSlotsHdr"), TEXT("出战配置 (点击下方槽位切换右侧列表)"), 17, ColorInk,
			Vec2(74.0f, SectionTop + 8.0f), Vec2(720.0f, 32.0f), 3);

		//3. 三象核心出战槽Matrix （零卡片套娃：乌丝栏三格直拼）
		const float TrioTop = 376.0f;
		const float TrioHeight = 162.0f;
		const float CellWidth = LeftWidth / 3.0f;
		UCanvasPanel* TrioPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_LoadoutTrio"));
		AddToCanvas(PrepLeft, TrioPanel, Vec2(0.0f, TrioTop), Vec2(LeftWidth, TrioHeight), 2);
		MakeFlatImage(Tree, TrioPanel, TEXT("Bg_LoadoutTrio"), ColorSheet, Vec2(0.0f, 0.0f), Vec2(LeftWidth, TrioHeight), 0);
		MakeFlatImage(Tree, TrioPanel, TEXT("Line_LoadoutTrioBot"), ColorRule, Vec2(0.0f, TrioHeight - 1.0f), Vec2(LeftWidth, 1.0f), 5);
		MakeFlatImage(Tree, TrioPanel, TEXT("Line_LoadoutSep1"), ColorRule, Vec2(CellWidth, 0.0f), Vec2(1.0f, TrioHeight), 5);
		MakeFlatImage(Tree, TrioPanel, TEXT("Line_LoadoutSep2"), ColorRule, Vec2(CellWidth * 2.0f, 0.0f), Vec2(1.0f, TrioHeight), 5);

		struct FSlotMatrixDef
		{
			const TCHAR* Key;
			const TCHAR* TopLabel;
			const TCHAR* TopRightName;
			const TCHAR* TopRightInit;
			const TCHAR* FallbackName;
			const TCHAR* FallbackSub;
			bool bIsEnemy;
		};
		const FSlotMatrixDef SlotMatrixDefs[3] = {
			{ TEXT("Pet"),   TEXT("随行灵宠"), TEXT("Txt_PrepSlotPetQuality"), TEXT("品阶 1"),    TEXT("灵狐"),     TEXT("攻+60 防+25 / 每3回合"), false },
			{ TEXT("Hero"),  TEXT("主动招式"), TEXT("Txt_PrepSlotTrickRage"),  TEXT("满怒释放"), TEXT("斩仙剑诀"), TEXT("倍率 180% / 满怒释放"), false },
			{ TEXT("Enemy"), TEXT("当前对手"), TEXT("Txt_PrepSlotEnemyBadge"), TEXT("妖王"),      TEXT("镇双山"),   TEXT("血 21,500 / 攻 2,350"), true },
		};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FSlotMatrixDef& Def = SlotMatrixDefs[Index];
			const float CellX = Index * CellWidth;
			UCanvasPanel* Cell = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("Panel_PrepSlot%s"), Def.Key));
			AddToCanvas(TrioPanel, Cell, Vec2(CellX, 0.0f), Vec2(CellWidth, TrioHeight), 2);

			MakeFlatImage(Tree, Cell, FString::Printf(TEXT("Bg_PrepSlot%s"), Def.Key),
				Index == 0 ? ColorQingluFill : ColorClear, Vec2(0.0f, 0.0f), Vec2(CellWidth, TrioHeight), 0);
			UImage* FocusBar = MakeFlatImage(Tree, Cell, FString::Printf(TEXT("Bar_PrepSlot%s"), Def.Key),
				Def.bIsEnemy ? ColorSeal : ColorQinglu, Vec2(0.0f, TrioHeight - 3.0f), Vec2(CellWidth, 3.0f), 4);
			FocusBar->SetVisibility(Index == 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

			MakeText(Tree, Cell, FString::Printf(TEXT("Txt_PrepRole_%s"), Def.Key), Def.TopLabel, 12, ColorInkDim,
				Vec2(16.0f, 14.0f), Vec2(236.0f, 24.0f), 2);
			if (Def.bIsEnemy)
			{
				MakeSealChop(Tree, Cell, TEXT("PrepSlotEnemyBadge"), Def.TopRightInit,
					Vec2(CellWidth - 78.0f, 12.0f), Vec2(62.0f, 24.0f), 3, false, ColorSeal, 11);
			}
			else
			{
				MakeText(Tree, Cell, Def.TopRightName, Def.TopRightInit, 12, ColorInkDim,
					Vec2(CellWidth - 108.0f, 14.0f), Vec2(92.0f, 24.0f), 2, ETextJustify::Right);
			}

			MakeTexturedImage(Tree, Cell, FString::Printf(TEXT("Frame_PrepSlot%s"), Def.Key),
				Def.bIsEnemy ? TEXT("ui_circle_frame_seal") : TEXT("ui_circle_frame_qinglu"),
				Vec2(16.0f, 54.0f), Vec2(70.0f, 70.0f), 2);
			MakeTexturedImage(Tree, Cell, FString::Printf(TEXT("Img_PrepSlot%s"), Def.Key),
				Def.bIsEnemy ? TEXT("ui_ico_battle") : TEXT("ui_ico_home"),
				Vec2(23.0f, 61.0f), Vec2(56.0f, 56.0f), 3);
			MakeText(Tree, Cell, FString::Printf(TEXT("Txt_PrepSlot%sName"), Def.Key), Def.FallbackName, 18, ColorInk,
				Vec2(98.0f, 56.0f), Vec2(CellWidth - 114.0f, 34.0f), 2);
			MakeText(Tree, Cell, FString::Printf(TEXT("Txt_PrepSlot%sSub"), Def.Key), Def.FallbackSub, 12, ColorInkMid,
				Vec2(98.0f, 94.0f), Vec2(CellWidth - 114.0f, 44.0f), 2, ETextJustify::Left, true);

			MakeOverlayButton(Tree, Cell, FString::Printf(TEXT("Btn_PrepSlot%s"), Def.Key), Vec2(0.0f, 0.0f), Vec2(CellWidth, TrioHeight), 6);
		}

		//4. 已携被动秘术横卷带 （任意数量秘术印章网格 + 快捷操作）
		const float RibbonTop = 538.0f;
		const float RibbonHeight = 576.0f;
		UCanvasPanel* DetailPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_PrepSelectedDetail"));
		AddToCanvas(PrepLeft, DetailPanel, Vec2(0.0f, RibbonTop), Vec2(LeftWidth, RibbonHeight), 2);
		MakeFlatImage(Tree, DetailPanel, TEXT("Bg_OccRibbon"), ColorPaper2, Vec2(0.0f, 0.0f), Vec2(LeftWidth, RibbonHeight), 0);
		MakeFlatImage(Tree, DetailPanel, TEXT("Line_OccRibbonBot"), ColorRule, Vec2(0.0f, RibbonHeight - 1.0f), Vec2(LeftWidth, 1.0f), 4);

		MakeSealChop(Tree, DetailPanel, TEXT("OccRibbonChop"), TEXT("秘术卷"), Vec2(20.0f, 16.0f), Vec2(68.0f, 28.0f), 3, true, ColorSeal, FontSizeMicro);
		MakeText(Tree, DetailPanel, TEXT("Txt_PrepDetailTitle"), TEXT("已携秘术 (点击下方可卸下)"), 16, ColorInk,
			Vec2(98.0f, 15.0f), Vec2(436.0f, 32.0f), 3);
		MakeText(Tree, DetailPanel, TEXT("Txt_OccCountBadge"), TEXT("已携 0 / 51"), 13, ColorSeal,
			Vec2(538.0f, 18.0f), Vec2(108.0f, 28.0f), 3, ETextJustify::Right);

		MakeButton(Tree, DetailPanel, TEXT("Btn_OccPreset4"), TEXT("推荐四秘术"), Vec2(660.0f, 12.0f), Vec2(124.0f, 36.0f), 4, SkinGhostLight, 12);
		MakeButton(Tree, DetailPanel, TEXT("Btn_OccSelectAll"), TEXT("全选秘术"), Vec2(794.0f, 12.0f), Vec2(114.0f, 36.0f), 4, SkinGhostLight, 12);
		MakeButton(Tree, DetailPanel, TEXT("Btn_OccClear"), TEXT("全部卸下"), Vec2(918.0f, 12.0f), Vec2(114.0f, 36.0f), 4, SkinGhostLight, 12);

		MakeText(Tree, DetailPanel, TEXT("Txt_OccEmptyHint"),
			TEXT("当前未携带秘术 - 点击右侧「选秘术(多选)」自由搭配任意数量"),
			14, ColorInkDim, Vec2(20.0f, 88.0f), Vec2(LeftWidth - 40.0f, 44.0f), 3);

		UScrollBox* OccScroll = CreateTreeWidget<UScrollBox>(Tree, TEXT("Scroll_EquippedOcc"));
		AddToCanvas(DetailPanel, OccScroll, Vec2(20.0f, 64.0f), Vec2(LeftWidth - 40.0f, 448.0f), 3);
		UUniformGridPanel* OccGrid = CreateTreeWidget<UUniformGridPanel>(Tree, TEXT("Grid_EquippedOcc"));
		OccGrid->SetSlotPadding(FMargin(5.0f, 5.0f));
		OccScroll->AddChild(OccGrid);

		for (int32 Index = 0; Index < OccChipCapacity; ++Index)
		{
			USizeBox* ChipBox = CreateTreeWidget<USizeBox>(Tree, FString::Printf(TEXT("OccChip_%d"), Index));
			ChipBox->SetWidthOverride(324.0f);
			ChipBox->SetHeightOverride(52.0f);
			UUniformGridSlot* GridSlot = OccGrid->AddChildToUniformGrid(ChipBox, Index / 3, Index % 3);
			GridSlot->SetHorizontalAlignment(HAlign_Fill);
			GridSlot->SetVerticalAlignment(VAlign_Fill);

			UCanvasPanel* ChipCanvas = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("OccChipCanvas_%d"), Index));
			ChipBox->AddChild(ChipCanvas);

			MakeOutlinedSurface(Tree, ChipCanvas, FString::Printf(TEXT("Bg_OccChip_%d"), Index),
				ColorSheet, ColorRule2, 1.0f, 0.0f, Vec2(0.0f, 0.0f), Vec2(324.0f, 52.0f), 0);
			MakeTexturedImage(Tree, ChipCanvas, FString::Printf(TEXT("Img_OccChipIcon_%d"), Index), TEXT("ui_ico_codex"),
				Vec2(10.0f, 9.0f), Vec2(34.0f, 34.0f), 2);
			MakeText(Tree, ChipCanvas, FString::Printf(TEXT("Txt_OccChipName_%d"), Index), TEXT("秘术"), 14, ColorInk,
				Vec2(52.0f, 14.0f), Vec2(138.0f, 26.0f), 2);
			MakeText(Tree, ChipCanvas, FString::Printf(TEXT("Txt_OccChipTiming_%d"), Index), TEXT("[开战常驻] x"), 12, ColorInkDim,
				Vec2(188.0f, 16.0f), Vec2(124.0f, 24.0f), 2, ETextJustify::Right);
			MakeOverlayButton(Tree, ChipCanvas, FString::Printf(TEXT("Btn_OccChip_%d"), Index), Vec2(0.0f, 0.0f), Vec2(324.0f, 52.0f), 5);
			ChipBox->SetVisibility(ESlateVisibility::Collapsed);
		}

		MakeText(Tree, DetailPanel, TEXT("Txt_PrepDetailStats"),
			TEXT("招式: 斩仙剑诀 | 敌宠: 无 (敌方秘术 0 门)"),
			13, ColorInkMid, Vec2(20.0f, 524.0f), Vec2(LeftWidth - 40.0f, 36.0f), 3);

		//5. 底部命令栏 （回合上限 + 挥墨拔剑CTA）
		const float CommandTop = 1134.0f;
		MakeFlatImage(Tree, PrepLeft, TEXT("Line_PrepCommandTop"), ColorRule, Vec2(0.0f, CommandTop), Vec2(LeftWidth, 1.0f), 3);
		MakeText(Tree, PrepLeft, TEXT("Txt_PrepRoundLbl"), TEXT("回合上限:"), 14, ColorInkDim,
			Vec2(0.0f, CommandTop + 36.0f), Vec2(96.0f, 34.0f), 2);
		MakeButton(Tree, PrepLeft, TEXT("Btn_PrepRound_10"), TEXT("10 回合"), Vec2(104.0f, CommandTop + 26.0f), Vec2(108.0f, 52.0f), 3, SkinPillWhite, FontSizeCaption);
		MakeButton(Tree, PrepLeft, TEXT("Btn_PrepRound_20"), TEXT("20 回合"), Vec2(222.0f, CommandTop + 26.0f), Vec2(108.0f, 52.0f), 3, SkinPillWhite, FontSizeCaption);
		MakeButton(Tree, PrepLeft, TEXT("Btn_PrepRound_30"), TEXT("30 回合"), Vec2(340.0f, CommandTop + 26.0f), Vec2(108.0f, 52.0f), 3, SkinPillWhite, FontSizeCaption);

		MakeButton(Tree, PrepLeft, TEXT("Btn_EnterCombat"), TEXT("挥墨拔剑 / 进入实战演武"),
			Vec2(LeftWidth - 400.0f, CommandTop + 18.0f), Vec2(400.0f, 74.0f), 4, SkinSealSolid, 21);

		//-------------------- 右栏：四卷乌丝栏百宝名录谱 （双列2px/1px细线网格式） --------------------
		UCanvasPanel* PrepRight = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_PrepRight"));
		AddToCanvas(PagePrep, PrepRight, Vec2(RightLeft, WorkspaceTop), Vec2(RightWidth, WorkspaceHeight), 2);
		MakeFlatImage(Tree, PrepRight, TEXT("Bg_PrepRightSheet"), ColorSheet, Vec2(0.0f, 0.0f), Vec2(RightWidth, WorkspaceHeight), 0);
		MakeDoubleRule(Tree, PrepRight, TEXT("Line_CatalogTop"), Vec2(0.0f, 0.0f), RightWidth, ColorRule2, 6);
		MakeFlatImage(Tree, PrepRight, TEXT("Line_CatalogBot"), ColorRule2, Vec2(0.0f, WorkspaceHeight - 2.0f), Vec2(RightWidth, 2.0f), 6);

		//四卷切换栏
		const float TabsTop = 7.0f;
		const float TabsHeight = 64.0f;
		MakeFlatImage(Tree, PrepRight, TEXT("Bg_CatalogTabsBar"), ColorPaper2, Vec2(0.0f, TabsTop), Vec2(RightWidth, TabsHeight), 1);
		MakeFlatImage(Tree, PrepRight, TEXT("Img_PrepTabLine"), ColorInk, Vec2(0.0f, TabsTop + TabsHeight), Vec2(RightWidth, 2.0f), 5);

		struct FTabDef { const TCHAR* Key; const TCHAR* Label; float Width; };
		const FTabDef TabDefs[4] = {
			{ TEXT("pets"),       TEXT("选灵宠"),      216.0f },
			{ TEXT("techniques"), TEXT("选招式"),      216.0f },
			{ TEXT("occultisms"), TEXT("选秘术(多选)"),252.0f },
			{ TEXT("enemies"),    TEXT("择强敌"),      216.0f },
		};
		float TabCursorX = 0.0f;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FTabDef& Tab = TabDefs[Index];
			MakeFlatImage(Tree, PrepRight, FString::Printf(TEXT("Bg_PrepTab_%s"), Tab.Key),
				Index == 0 ? ColorSheet : ColorClear, Vec2(TabCursorX, TabsTop), Vec2(Tab.Width, TabsHeight), 2);
			UImage* TabBar = MakeFlatImage(Tree, PrepRight, FString::Printf(TEXT("Bar_PrepTab_%s"), Tab.Key),
				ColorSeal, Vec2(TabCursorX, TabsTop), Vec2(Tab.Width, 3.0f), 4);
			TabBar->SetVisibility(Index == 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
			MakeFlatImage(Tree, PrepRight, FString::Printf(TEXT("Sep_PrepTab_%d"), Index),
				ColorRule, Vec2(TabCursorX + Tab.Width, TabsTop), Vec2(1.0f, TabsHeight), 4);
			MakeButton(Tree, PrepRight, FString::Printf(TEXT("Btn_PrepTab_%s"), Tab.Key),
				Tab.Label, Vec2(TabCursorX, TabsTop), Vec2(Tab.Width, TabsHeight), 3, SkinTransparentCard, 18);
			TabCursorX += Tab.Width + 1.0f;
		}
		MakeText(Tree, PrepRight, TEXT("Txt_PrepPoolHint"), TEXT("单选 1 只随行灵宠"), 13, ColorQinglu,
			Vec2(TabCursorX + 12.0f, TabsTop + 18.0f), Vec2(RightWidth - TabCursorX - 28.0f, 30.0f), 3, ETextJustify::Right);

		//检索工具条
		const float ToolbarTop = TabsTop + TabsHeight + 2.0f;
		const float ToolbarHeight = 56.0f;
		MakeFlatImage(Tree, PrepRight, TEXT("Bg_CatalogToolbar"), ColorPaper, Vec2(0.0f, ToolbarTop), Vec2(RightWidth, ToolbarHeight), 1);
		MakeFlatImage(Tree, PrepRight, TEXT("Line_CatalogToolbarBot"), ColorRule, Vec2(0.0f, ToolbarTop + ToolbarHeight), Vec2(RightWidth, 1.0f), 4);
		MakeEditableBox(Tree, PrepRight, TEXT("Input_PrepSearch"), FString(), TEXT("搜索名称或效果..."),
			Vec2(20.0f, ToolbarTop + 9.0f), Vec2(620.0f, 38.0f), 3, 13);
		MakeText(Tree, PrepRight, TEXT("Txt_PrepCatalogCount"), TEXT("共 12 项"), 12, ColorInkDim,
			Vec2(660.0f, ToolbarTop + 15.0f), Vec2(RightWidth - 680.0f, 28.0f), 3, ETextJustify::Right);

		//双列乌丝栏名录网格（零嵌套边框，1px内分隔线）
		const float GridTop = ToolbarTop + ToolbarHeight + 1.0f;
		const float GridHeight = WorkspaceHeight - GridTop - 2.0f;
		UScrollBox* PrepScroll = CreateTreeWidget<UScrollBox>(Tree, TEXT("Scroll_PrepPool"));
		AddToCanvas(PrepRight, PrepScroll, Vec2(0.0f, GridTop), Vec2(RightWidth, GridHeight), 3);
		UUniformGridPanel* PrepGrid = CreateTreeWidget<UUniformGridPanel>(Tree, TEXT("Grid_PrepPool"));
		PrepGrid->SetSlotPadding(FMargin(0.0f, 0.0f));
		PrepScroll->AddChild(PrepGrid);

		const float RowCardW = (RightWidth - 20.0f) * 0.5f;
		const float RowCardH = 114.0f;
		for (int32 Index = 0; Index < PrepPoolCapacity; ++Index)
		{
			USizeBox* CardBox = CreateTreeWidget<USizeBox>(Tree, FString::Printf(TEXT("PrepCard_%d"), Index));
			CardBox->SetWidthOverride(RowCardW);
			CardBox->SetHeightOverride(RowCardH);
			UUniformGridSlot* GridSlot = PrepGrid->AddChildToUniformGrid(CardBox, Index / 2, Index % 2);
			GridSlot->SetHorizontalAlignment(HAlign_Fill);
			GridSlot->SetVerticalAlignment(VAlign_Fill);

			UCanvasPanel* CardCanvas = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("PrepCardCanvas_%d"), Index));
			CardBox->AddChild(CardCanvas);

			MakeFlatImage(Tree, CardCanvas, FString::Printf(TEXT("Img_PrepBg_%d"), Index),
				ColorClear, Vec2(0.0f, 0.0f), Vec2(RowCardW, RowCardH), 0);
			MakeFlatImage(Tree, CardCanvas, FString::Printf(TEXT("Line_PrepRowBot_%d"), Index),
				ColorRule, Vec2(0.0f, RowCardH - 1.0f), Vec2(RowCardW, 1.0f), 4);
			if (Index % 2 == 0)
			{
				MakeFlatImage(Tree, CardCanvas, FString::Printf(TEXT("Line_PrepRowRight_%d"), Index),
					ColorRule, Vec2(RowCardW - 1.0f, 0.0f), Vec2(1.0f, RowCardH), 4);
			}

			MakeOutlinedSurface(Tree, CardCanvas, FString::Printf(TEXT("Frame_PrepArt_%d"), Index),
				ColorPaper, ColorRule2, 1.0f, 0.0f, Vec2(18.0f, 29.0f), Vec2(56.0f, 56.0f), 1);
			MakeTexturedImage(Tree, CardCanvas, FString::Printf(TEXT("Img_PrepArt_%d"), Index), TEXT("ui_ico_home"),
				Vec2(22.0f, 33.0f), Vec2(48.0f, 48.0f), 2);
			MakeText(Tree, CardCanvas, FString::Printf(TEXT("Txt_PrepName_%d"), Index), TEXT("条目"), 17, ColorInk,
				Vec2(88.0f, 14.0f), Vec2(RowCardW - 210.0f, 30.0f), 2);
			MakeText(Tree, CardCanvas, FString::Printf(TEXT("Txt_PrepSub_%d"), Index), TEXT("属性"), 12, ColorInkMid,
				Vec2(88.0f, 48.0f), Vec2(RowCardW - 208.0f, 56.0f), 2, ETextJustify::Left, true);

			UCanvasPanel* EqBadge = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("Seal_PrepEq_%d"), Index));
			AddToCanvas(CardCanvas, EqBadge, Vec2(RowCardW - 112.0f, 42.0f), Vec2(94.0f, 30.0f), 3);
			MakeOutlinedSurface(Tree, EqBadge, FString::Printf(TEXT("Bg_PrepEq_%d"), Index),
				FLinearColor::White, ColorRule, 1.0f, 0.0f, Vec2(0.0f, 0.0f), Vec2(94.0f, 30.0f), 0);
			MakeText(Tree, EqBadge, FString::Printf(TEXT("Txt_PrepEq_%d"), Index), TEXT("点选出战"), 11, ColorInkDim,
				Vec2(0.0f, 5.0f), Vec2(94.0f, 22.0f), 1, ETextJustify::Center);

			MakeOverlayButton(Tree, CardCanvas, FString::Printf(TEXT("Btn_PrepCard_%d"), Index), Vec2(0.0f, 0.0f), Vec2(RowCardW, RowCardH), 6);
		}
	}

	//验证WidgetTree包含必需命名控件
	int32 VerifyWidgetNames(UWidgetTree* Tree, const FString& AssetLabel, const TArray<FString>& RequiredNames)
	{
		TArray<UWidget*> AllWidgets;
		Tree->GetAllWidgets(AllWidgets);
		TSet<FString> ExistingNames;
		for (UWidget* Widget : AllWidgets)
		{
			if (Widget)
			{
				ExistingNames.Add(Widget->GetName());
			}
		}
		int32 MissingCount = 0;
		for (const FString& RequiredName : RequiredNames)
		{
			if (!ExistingNames.Contains(RequiredName))
			{
				print(UI, Error, TEXT("UCleanSoftTissueBakeUICommandlet::VerifyWidgetNames missing asset=%s widget=%s"),
					*AssetLabel, *RequiredName);
				++MissingCount;
			}
		}
		return MissingCount;
	}

	//=====================================================================================
	//WBP_MainShell: Hallmark v2.0宋院宣卷 + 双栏黄金分割演武配装主壳
	//=====================================================================================
	bool BuildMainShell(UWidgetTree* Tree)
	{
		UCanvasPanel* Root = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("RootCanvas"));
		Tree->RootWidget = Root;

		BuildMainChrome(Tree, Root);
		BuildMainBattlePrepPage(Tree, Root);

		const TArray<FString> RequiredNames = {
			TEXT("RootCanvas"), TEXT("PoemHeader"), TEXT("Txt_HdrTitle"), TEXT("Txt_HdrChop"), TEXT("Txt_HdrSub"),
			TEXT("Page_BattlePrep"), TEXT("Panel_PrepLeft"),
			TEXT("Panel_PrepDuel"), TEXT("Txt_PrepAllyTitle"), TEXT("Txt_PrepEnemyTitle"), TEXT("Txt_PrepAllyPower"),
			TEXT("Txt_PrepEnemyPower"), TEXT("Txt_PrepSpeedHint"), TEXT("Txt_CmpAtkAlly"), TEXT("Txt_CmpHpFoe"),
			TEXT("Btn_PrepSlotPet"), TEXT("Btn_PrepSlotHero"), TEXT("Btn_PrepSlotEnemy"),
			TEXT("Panel_PrepSelectedDetail"), TEXT("Scroll_EquippedOcc"), TEXT("OccChip_0"),
			TEXT("Btn_OccPreset4"), TEXT("Btn_OccSelectAll"), TEXT("Btn_OccClear"),
			TEXT("Btn_PrepRound_10"), TEXT("Btn_PrepRound_20"), TEXT("Btn_PrepRound_30"), TEXT("Btn_EnterCombat"),
			TEXT("Panel_PrepRight"), TEXT("Btn_PrepTab_pets"), TEXT("Btn_PrepTab_techniques"),
			TEXT("Btn_PrepTab_occultisms"), TEXT("Btn_PrepTab_enemies"), TEXT("Input_PrepSearch"),
			TEXT("Txt_PrepCatalogCount"), TEXT("Scroll_PrepPool"), TEXT("PrepCard_0")
		};
		return VerifyWidgetNames(Tree, TEXT("MainShell"), RequiredNames) == 0;
	}

	//=====================================================================================
	//WBP_BattleHUD: Hallmark v2.0宋院宣卷 + 顶栏三联流觞卷实战演武界面
	//=====================================================================================
	bool BuildBattleHUD(UWidgetTree* Tree)
	{
		UCanvasPanel* Root = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("RootCanvas"));
		Tree->RootWidget = Root;

		//外框双线装裱细框（中心透明，不遮挡Spine2D舞台）
		MakeFramePerimeter(Tree, Root, TEXT("Frame_BattleHUD"), 35);

		//兼容旧PNG舞台占位控件名（运行期由WBP_BattleHUD.lua隐藏，交由Spine2D舞台演绎）
		MakeTexturedImage(Tree, Root, TEXT("Img_BattleBg"), TEXT("ui_bg_qianli"), Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);
		MakeTexturedImage(Tree, Root, TEXT("Img_ArenaGround"), TEXT("ui_arena_ground"), Vec2(270.0f, 960.0f), Vec2(1980.0f, 290.0f), 1);

		//顶栏三联流觞卷 (Left 768 + Gap 24 + Center 864 + Gap 24 + Right 768 = 2448)
		const float HudMargin = 56.0f;
		const float HeaderTop = 42.0f;
		const float SideCardWidth = 768.0f;
		const float SideCardHeight = 176.0f;
		const float CenterWidth = 864.0f;
		const float CenterLeft = HudMargin + SideCardWidth + 24.0f;
		const float FoeLeft = CenterLeft + CenterWidth + 24.0f;

		//1. 顶左：我方宣卷气血卡（枯金缓降残影 + 石青主血条）
		UCanvasPanel* AllyPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Ally"));
		AddToCanvas(Root, AllyPanel, Vec2(HudMargin, HeaderTop), Vec2(SideCardWidth, SideCardHeight), 22);
		MakeFlatImage(Tree, AllyPanel, TEXT("Bg_AllyScroll"), ColorSheetHUD, Vec2(0.0f, 0.0f), Vec2(SideCardWidth, SideCardHeight), 0);
		MakeFlatImage(Tree, AllyPanel, TEXT("Line_AllyTop"), ColorQinglu, Vec2(0.0f, 0.0f), Vec2(SideCardWidth, 3.0f), 5);
		MakeFlatImage(Tree, AllyPanel, TEXT("Line_AllyBot"), ColorRule, Vec2(0.0f, SideCardHeight - 1.0f), Vec2(SideCardWidth, 1.0f), 5);

		MakeTexturedImage(Tree, AllyPanel, TEXT("Img_HeroFrame"), TEXT("ui_circle_frame_qinglu"),
			Vec2(18.0f, 44.0f), Vec2(88.0f, 88.0f), 2);
		MakeTexturedImage(Tree, AllyPanel, TEXT("Img_HeroAvatar"), TEXT("ui_ico_home"),
			Vec2(25.0f, 51.0f), Vec2(74.0f, 74.0f), 3);

		MakeSealChop(Tree, AllyPanel, TEXT("AllyChop"), TEXT("我方"), Vec2(120.0f, 24.0f), Vec2(50.0f, 28.0f), 3, false, ColorQinglu, FontSizeMicro);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroName"), TEXT("无名剑修"), 20, ColorInk,
			Vec2(180.0f, 20.0f), Vec2(180.0f, 36.0f), 2);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroPetTag"), TEXT("伴: 灵狐"), 12, ColorInkDim,
			Vec2(362.0f, 26.0f), Vec2(106.0f, 26.0f), 2);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroHp"), TEXT("12,000 / 12,000"), 15, ColorQinglu,
			Vec2(464.0f, 24.0f), Vec2(130.0f, 30.0f), 2, ETextJustify::Right);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroPct"), TEXT("100%"), 15, ColorQinglu,
			Vec2(598.0f, 24.0f), Vec2(52.0f, 30.0f), 2, ETextJustify::Right);

		MakeFlatImage(Tree, AllyPanel, TEXT("Bg_HeroHpBorder"), ColorRule2, Vec2(120.0f, 74.0f), Vec2(530.0f, 24.0f), 1);
		MakeFlatProgressBar(Tree, AllyPanel, TEXT("PB_HeroTrail"), ColorGoldTrail, ColorPaper3,
			Vec2(121.0f, 75.0f), Vec2(528.0f, 22.0f), 2, 1.0f, EProgressBarFillType::LeftToRight);
		MakeFlatProgressBar(Tree, AllyPanel, TEXT("PB_Hero"), ColorQinglu, ColorClear,
			Vec2(121.0f, 75.0f), Vec2(528.0f, 22.0f), 3, 1.0f, EProgressBarFillType::LeftToRight);

		MakeText(Tree, AllyPanel, TEXT("Txt_HeroTag"), TEXT("攻 2,400 / 速 320 / 怒 0%"), 12, ColorInkMid,
			Vec2(120.0f, 118.0f), Vec2(356.0f, 28.0f), 2);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroStateBadges"), TEXT("秘术 0 门生效中"), 12, ColorInkDim,
			Vec2(478.0f, 118.0f), Vec2(172.0f, 28.0f), 2, ETextJustify::Right);

		UCanvasPanel* AllyPetBadge = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_AllyPetBadge"));
		AddToCanvas(AllyPanel, AllyPetBadge, Vec2(662.0f, 22.0f), Vec2(96.0f, 132.0f), 3);
		MakeFlatImage(Tree, AllyPetBadge, TEXT("Img_AllyPetSep"), ColorRule, Vec2(0.0f, 10.0f), Vec2(1.0f, 112.0f), 0);
		MakeTexturedImage(Tree, AllyPetBadge, TEXT("Img_HeroPetFrame"), TEXT("ui_circle_frame_qinglu"),
			Vec2(16.0f, 14.0f), Vec2(68.0f, 68.0f), 1);
		MakeTexturedImage(Tree, AllyPetBadge, TEXT("Img_HeroPetAvatar"), TEXT("ui_ico_home"),
			Vec2(22.0f, 20.0f), Vec2(56.0f, 56.0f), 2);
		MakeText(Tree, AllyPetBadge, TEXT("Txt_HeroPetName"), TEXT("灵狐"), 11, ColorInkMid,
			Vec2(4.0f, 92.0f), Vec2(88.0f, 24.0f), 2, ETextJustify::Center);

		//2. 顶中：行动进度条
		UCanvasPanel* QueuePanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("RoundPill"));
		AddToCanvas(Root, QueuePanel, Vec2(CenterLeft, HeaderTop), Vec2(CenterWidth, SideCardHeight), 22);
		MakeFlatImage(Tree, QueuePanel, TEXT("Bg_ActionRiver"), ColorSheetHUD, Vec2(0.0f, 0.0f), Vec2(CenterWidth, SideCardHeight), 0);
		MakeDoubleRule(Tree, QueuePanel, TEXT("Line_RiverTop"), Vec2(0.0f, 0.0f), CenterWidth, ColorRule2, 5);
		MakeFlatImage(Tree, QueuePanel, TEXT("Line_RiverBot"), ColorRule, Vec2(0.0f, SideCardHeight - 1.0f), Vec2(CenterWidth, 1.0f), 5);

		MakeText(Tree, QueuePanel, TEXT("Txt_RoundLabel"), TEXT("行动进度"), 13, ColorInkDim,
			Vec2(22.0f, 20.0f), Vec2(330.0f, 28.0f), 2);
		MakeText(Tree, QueuePanel, TEXT("Txt_RoundPrefix"), TEXT("回合"), 13, ColorInkMid,
			Vec2(376.0f, 22.0f), Vec2(48.0f, 26.0f), 2, ETextJustify::Right);
		MakeText(Tree, QueuePanel, TEXT("Txt_Round"), TEXT("01"), 24, ColorSeal,
			Vec2(428.0f, 14.0f), Vec2(54.0f, 38.0f), 2, ETextJustify::Right);
		MakeText(Tree, QueuePanel, TEXT("Txt_RoundCap"), TEXT("/ 30"), 15, ColorInkMid,
			Vec2(486.0f, 21.0f), Vec2(64.0f, 28.0f), 2);
		MakeText(Tree, QueuePanel, TEXT("Txt_StatusNow"), TEXT("蓄势待发"), 14, ColorQinglu,
			Vec2(560.0f, 20.0f), Vec2(282.0f, 30.0f), 2, ETextJustify::Right);

		MakeTexturedImage(Tree, QueuePanel, TEXT("Img_ActionRiver"), TEXT("ui_action_river"),
			Vec2(40.0f, 90.0f), Vec2(746.0f, 52.0f), 1);
		MakeText(Tree, QueuePanel, TEXT("Txt_TriggerMark"), TEXT("出手▲"), 11, ColorSeal,
			Vec2(772.0f, 128.0f), Vec2(74.0f, 24.0f), 2, ETextJustify::Right);

		UCanvasPanel* QAlly = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_Ally"));
		AddToCanvas(QueuePanel, QAlly, Vec2(720.0f, 70.0f), Vec2(66.0f, 66.0f), 6);
		MakeTexturedImage(Tree, QAlly, TEXT("Img_QAllyFrame"), TEXT("ui_circle_frame_qinglu"), Vec2(0.0f, 0.0f), Vec2(66.0f, 66.0f), 0);
		MakeTexturedImage(Tree, QAlly, TEXT("Img_QAllyAvatar"), TEXT("ui_ico_home"), Vec2(6.0f, 6.0f), Vec2(54.0f, 54.0f), 1);

		UCanvasPanel* QFoe = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_Foe"));
		AddToCanvas(QueuePanel, QFoe, Vec2(260.0f, 70.0f), Vec2(66.0f, 66.0f), 5);
		MakeTexturedImage(Tree, QFoe, TEXT("Img_QFoeFrame"), TEXT("ui_circle_frame_seal"), Vec2(0.0f, 0.0f), Vec2(66.0f, 66.0f), 0);
		MakeTexturedImage(Tree, QFoe, TEXT("Img_QFoeAvatar"), TEXT("ui_ico_battle"), Vec2(6.0f, 6.0f), Vec2(54.0f, 54.0f), 1);

		UCanvasPanel* QAllyPet = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_AllyPet"));
		AddToCanvas(QueuePanel, QAllyPet, Vec2(0.0f, 70.0f), Vec2(54.0f, 54.0f), 4);
		QAllyPet->SetVisibility(ESlateVisibility::Collapsed);
		UCanvasPanel* QFoePet = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_FoePet"));
		AddToCanvas(QueuePanel, QFoePet, Vec2(0.0f, 70.0f), Vec2(54.0f, 54.0f), 4);
		QFoePet->SetVisibility(ESlateVisibility::Collapsed);

		//3. 顶右：敌方朱砂宣卷气血卡（镜像布局）
		UCanvasPanel* FoePanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Foe"));
		AddToCanvas(Root, FoePanel, Vec2(FoeLeft, HeaderTop), Vec2(SideCardWidth, SideCardHeight), 22);
		MakeFlatImage(Tree, FoePanel, TEXT("Bg_FoeScroll"), ColorSheetHUD, Vec2(0.0f, 0.0f), Vec2(SideCardWidth, SideCardHeight), 0);
		MakeFlatImage(Tree, FoePanel, TEXT("Line_FoeTop"), ColorSeal, Vec2(0.0f, 0.0f), Vec2(SideCardWidth, 3.0f), 5);
		MakeFlatImage(Tree, FoePanel, TEXT("Line_FoeBot"), ColorRule, Vec2(0.0f, SideCardHeight - 1.0f), Vec2(SideCardWidth, 1.0f), 5);

		MakeTexturedImage(Tree, FoePanel, TEXT("Img_FoeFrame"), TEXT("ui_circle_frame_seal"),
			Vec2(SideCardWidth - 106.0f, 44.0f), Vec2(88.0f, 88.0f), 2);
		MakeTexturedImage(Tree, FoePanel, TEXT("Img_FoeAvatar"), TEXT("ui_ico_battle"),
			Vec2(SideCardWidth - 99.0f, 51.0f), Vec2(74.0f, 74.0f), 3);

		MakeText(Tree, FoePanel, TEXT("Txt_FoePct"), TEXT("100%"), 15, ColorSeal,
			Vec2(118.0f, 24.0f), Vec2(52.0f, 30.0f), 2);
		MakeText(Tree, FoePanel, TEXT("Txt_FoeHp"), TEXT("21,500 / 21,500"), 15, ColorSeal,
			Vec2(174.0f, 24.0f), Vec2(130.0f, 30.0f), 2);
		MakeText(Tree, FoePanel, TEXT("Txt_FoePetTag"), TEXT("伴: 白泽"), 12, ColorInkDim,
			Vec2(306.0f, 26.0f), Vec2(102.0f, 26.0f), 2, ETextJustify::Right);
		MakeText(Tree, FoePanel, TEXT("Txt_FoeName"), TEXT("镇双山"), 20, ColorInk,
			Vec2(410.0f, 20.0f), Vec2(178.0f, 36.0f), 2, ETextJustify::Right);
		MakeSealChop(Tree, FoePanel, TEXT("FoeChop"), TEXT("强敌"), Vec2(598.0f, 24.0f), Vec2(50.0f, 28.0f), 3, false, ColorSeal, FontSizeMicro);

		MakeFlatImage(Tree, FoePanel, TEXT("Bg_FoeHpBorder"), ColorRule2, Vec2(118.0f, 74.0f), Vec2(530.0f, 24.0f), 1);
		MakeFlatProgressBar(Tree, FoePanel, TEXT("PB_FoeTrail"), ColorGoldTrail, ColorPaper3,
			Vec2(119.0f, 75.0f), Vec2(528.0f, 22.0f), 2, 1.0f, EProgressBarFillType::RightToLeft);
		MakeFlatProgressBar(Tree, FoePanel, TEXT("PB_Foe"), ColorSeal, ColorClear,
			Vec2(119.0f, 75.0f), Vec2(528.0f, 22.0f), 3, 1.0f, EProgressBarFillType::RightToLeft);

		MakeText(Tree, FoePanel, TEXT("Txt_FoeStateBadges"), TEXT("[五品妖王]"), 12, ColorInkDim,
			Vec2(118.0f, 118.0f), Vec2(172.0f, 28.0f), 2);
		MakeText(Tree, FoePanel, TEXT("Txt_FoeTag"), TEXT("攻 2,350 / 速 275 / 怒 0%"), 12, ColorInkMid,
			Vec2(292.0f, 118.0f), Vec2(356.0f, 28.0f), 2, ETextJustify::Right);

		UCanvasPanel* FoePetBadge = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_FoePetBadge"));
		AddToCanvas(FoePanel, FoePetBadge, Vec2(10.0f, 22.0f), Vec2(96.0f, 132.0f), 3);
		MakeFlatImage(Tree, FoePetBadge, TEXT("Img_FoePetSep"), ColorRule, Vec2(95.0f, 10.0f), Vec2(1.0f, 112.0f), 0);
		MakeTexturedImage(Tree, FoePetBadge, TEXT("Img_FoePetFrame"), TEXT("ui_circle_frame_seal"),
			Vec2(12.0f, 14.0f), Vec2(68.0f, 68.0f), 1);
		MakeTexturedImage(Tree, FoePetBadge, TEXT("Img_FoePetAvatar"), TEXT("ui_ico_battle"),
			Vec2(18.0f, 20.0f), Vec2(56.0f, 56.0f), 2);
		MakeText(Tree, FoePetBadge, TEXT("Txt_FoePetName"), TEXT("白泽"), 11, ColorInkMid,
			Vec2(0.0f, 92.0f), Vec2(88.0f, 24.0f), 2, ETextJustify::Center);
		FoePetBadge->SetVisibility(ESlateVisibility::Collapsed);

		//中央舞台区：书法招式横幅 + 兼容隐藏占位 + 伤害飘字
		UCanvasPanel* StagePanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_CombatStage"));
		AddToCanvas(Root, StagePanel, Vec2(180.0f, 240.0f), Vec2(2200.0f, 1000.0f), 12);

		const float BannerW = 864.0f;
		const float BannerH = 74.0f;
		UCanvasPanel* BannerPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_SkillBanner"));
		AddToCanvas(StagePanel, BannerPanel, Vec2((2200.0f - BannerW) * 0.5f, 10.0f), Vec2(BannerW, BannerH), 20);
		MakeFlatImage(Tree, BannerPanel, TEXT("Img_SkillBannerBg"), ColorScrimBanner, Vec2(0.0f, 0.0f), Vec2(BannerW, BannerH), 0);
		MakeFlatImage(Tree, BannerPanel, TEXT("Line_BannerTop"), ColorRule2, Vec2(0.0f, 0.0f), Vec2(BannerW, 2.0f), 3);
		MakeFlatImage(Tree, BannerPanel, TEXT("Line_BannerBot"), ColorRule2, Vec2(0.0f, BannerH - 2.0f), Vec2(BannerW, 2.0f), 3);
		MakeSealChop(Tree, BannerPanel, TEXT("BannerSeal"), TEXT("待战"), Vec2(36.0f, 19.0f), Vec2(64.0f, 36.0f), 2, false, ColorSeal, FontSizeCaption);
		MakeText(Tree, BannerPanel, TEXT("Txt_SkillBanner"), TEXT("无名剑修 / 蓄势待发"), 26, ColorInk,
			Vec2(114.0f, 15.0f), Vec2(BannerW - 150.0f, 44.0f), 2, ETextJustify::Center);

		//旧PNG舞台占位控件（仅保留命名兼容，由Lua隐藏）
		MakeTexturedImage(Tree, StagePanel, TEXT("Img_StageAllyPet"), TEXT("ui_circle_frame_qinglu"), Vec2(150.0f, 600.0f), Vec2(228.0f, 228.0f), 4);
		MakeTexturedImage(Tree, StagePanel, TEXT("Img_StageHero"), TEXT("ui_circle_frame_qinglu"), Vec2(410.0f, 440.0f), Vec2(380.0f, 380.0f), 5);
		UImage* AllyOcc = MakeTexturedImage(Tree, StagePanel, TEXT("Img_StageAllyOcc"), TEXT("ui_circle_frame_qinglu"), Vec2(40.0f, 500.0f), Vec2(200.0f, 200.0f), 3);
		AllyOcc->SetVisibility(ESlateVisibility::Collapsed);
		UImage* StageFoe = MakeTexturedImage(Tree, StagePanel, TEXT("Img_StageFoe"), TEXT("ui_circle_frame_seal"), Vec2(1340.0f, 320.0f), Vec2(500.0f, 500.0f), 5);
		StageFoe->SetRenderScale(Vec2(-1.0f, 1.0f));
		UImage* StageFoePet = MakeTexturedImage(Tree, StagePanel, TEXT("Img_StageFoePet"), TEXT("ui_circle_frame_seal"), Vec2(1880.0f, 580.0f), Vec2(160.0f, 160.0f), 4);
		StageFoePet->SetVisibility(ESlateVisibility::Collapsed);
		UImage* SlashImg = MakeTexturedImage(Tree, StagePanel, TEXT("Img_SlashVfx"), TEXT("ui_slash_vfx"), Vec2(1340.0f, 340.0f), Vec2(460.0f, 270.0f), 25);
		SlashImg->SetVisibility(ESlateVisibility::Collapsed);

		UTextBlock* DmgText = MakeText(Tree, StagePanel, TEXT("Txt_Damage"), FString(), 44, ColorSeal,
			Vec2(1260.0f, 240.0f), Vec2(620.0f, 80.0f), 28, ETextJustify::Center);
		DmgText->SetVisibility(ESlateVisibility::Collapsed);

		//底部控制栏与1px分割细线
		const float DockDividerTop = CanvasHeight - 134.0f;
		const float DockTop = CanvasHeight - 116.0f;
		MakeFlatImage(Tree, Root, TEXT("Line_HudDockTop"), ColorRule, Vec2(HudMargin, DockDividerTop), Vec2(CanvasWidth - HudMargin * 2.0f, 1.0f), 22);

		MakeButton(Tree, Root, TEXT("Btn_Start"), TEXT("开始战斗"), Vec2(HudMargin, DockTop), Vec2(196.0f, 66.0f), 24, SkinSealSolid, 18);
		MakeButton(Tree, Root, TEXT("Btn_Pause"), TEXT("暂停"), Vec2(HudMargin + 214.0f, DockTop), Vec2(140.0f, 66.0f), 24, SkinGhostLight, 16);
		MakeButton(Tree, Root, TEXT("Btn_Sp2"), TEXT("倍速 x1"), Vec2(HudMargin + 372.0f, DockTop), Vec2(160.0f, 66.0f), 24, SkinGhostLight, 16);
		MakeButton(Tree, Root, TEXT("Btn_End"), TEXT("中止战斗"), Vec2(HudMargin + 214.0f, DockTop), Vec2(180.0f, 66.0f), 24, SkinDangerLight, 16);
		MakeButton(Tree, Root, TEXT("Btn_BackToPrep"), TEXT("返回配装"), Vec2(HudMargin + 412.0f, DockTop), Vec2(180.0f, 66.0f), 24, SkinGoldLight, 16);

		//右下角战报开关与可折叠战报抽屉
		MakeButton(Tree, Root, TEXT("Btn_LogToggle"), TEXT("战斗日志 (0)"),
			Vec2(CanvasWidth - HudMargin - 210.0f, DockTop), Vec2(210.0f, 66.0f), 24, SkinGhostLight, 16);

		const float LogW = 684.0f;
		const float LogH = 446.0f;
		UCanvasPanel* LogContainer = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("LogPanel"));
		AddToCanvas(Root, LogContainer, Vec2(CanvasWidth - HudMargin - LogW, DockDividerTop - LogH - 12.0f), Vec2(LogW, LogH), 28);
		LogContainer->SetVisibility(ESlateVisibility::Collapsed);

		MakeFlatImage(Tree, LogContainer, TEXT("Bg_LogSheet"), ColorSheet, Vec2(0.0f, 0.0f), Vec2(LogW, LogH), 0);
		MakeBoxHairline(Tree, LogContainer, TEXT("Border_LogSheet"), Vec2(0.0f, 0.0f), Vec2(LogW, LogH), ColorRule2, 2.0f, 6);
		MakeSealChop(Tree, LogContainer, TEXT("LogHdr"), TEXT("战报"), Vec2(24.0f, 20.0f), Vec2(62.0f, 30.0f), 2, false, ColorSeal, FontSizeMicro);
		MakeText(Tree, LogContainer, TEXT("Txt_LogTitle"), TEXT("战斗记录"), 18, ColorInk,
			Vec2(98.0f, 18.0f), Vec2(420.0f, 36.0f), 2);
		MakeButton(Tree, LogContainer, TEXT("Btn_LogClose"), TEXT("收起"),
			Vec2(LogW - 108.0f, 16.0f), Vec2(84.0f, 36.0f), 4, SkinGhostLight, 13);
		MakeFlatImage(Tree, LogContainer, TEXT("Line_LogHdr"), ColorRule, Vec2(24.0f, 64.0f), Vec2(LogW - 48.0f, 1.0f), 2);
		MakeText(Tree, LogContainer, TEXT("Txt_LogEmpty"), TEXT("开战后将在此记录每回合交锋详情"), 14, ColorInkDim,
			Vec2(24.0f, 82.0f), Vec2(LogW - 48.0f, 34.0f), 2);
		for (int32 LineIndex = 0; LineIndex < BattleLogLineCount; ++LineIndex)
		{
			const float LineY = 76.0f + LineIndex * 42.0f;
			MakeText(Tree, LogContainer, FString::Printf(TEXT("Txt_Log_%d"), LineIndex), FString(), 14, ColorInkMid,
				Vec2(24.0f, LineY), Vec2(LogW - 48.0f, 34.0f), 3);
			MakeFlatImage(Tree, LogContainer, FString::Printf(TEXT("Line_Log_%d"), LineIndex), ColorRule,
				Vec2(24.0f, LineY + 38.0f), Vec2(LogW - 48.0f, 1.0f), 2);
		}

		//居中水墨立轴结算弹窗
		UCanvasPanel* ResultOverlay = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("ResultOverlay"));
		AddToCanvas(Root, ResultOverlay, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 48);
		ResultOverlay->SetVisibility(ESlateVisibility::Collapsed);

		MakeFlatImage(Tree, ResultOverlay, TEXT("ResultMask"), ColorScrimMask, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);
		const float CardW = 720.0f;
		const float CardH = 440.0f;
		const float CardX = (CanvasWidth - CardW) * 0.5f;
		const float CardY = (CanvasHeight - CardH) * 0.5f;
		UCanvasPanel* ResultCard = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("ResultCard"));
		AddToCanvas(ResultOverlay, ResultCard, Vec2(CardX, CardY), Vec2(CardW, CardH), 2);
		MakeFlatImage(Tree, ResultCard, TEXT("Bg_ResultCard"), ColorSheet, Vec2(0.0f, 0.0f), Vec2(CardW, CardH), 0);
		MakeDoubleRule(Tree, ResultCard, TEXT("Line_ResultTop"), Vec2(0.0f, 0.0f), CardW, ColorRule2, 4);
		MakeDoubleRule(Tree, ResultCard, TEXT("Line_ResultBot"), Vec2(0.0f, CardH - 7.0f), CardW, ColorRule2, 4);
		MakeFlatImage(Tree, ResultCard, TEXT("Line_ResultL"), ColorRule, Vec2(0.0f, 0.0f), Vec2(1.0f, CardH), 4);
		MakeFlatImage(Tree, ResultCard, TEXT("Line_ResultR"), ColorRule, Vec2(CardW - 1.0f, 0.0f), Vec2(1.0f, CardH), 4);

		MakeFlatImage(Tree, ResultCard, TEXT("ResultBadgeBg"), ColorSeal, Vec2((CardW - 120.0f) * 0.5f, 44.0f), Vec2(120.0f, 54.0f), 2);
		MakeText(Tree, ResultCard, TEXT("Txt_ResultBadge"), TEXT("大捷"), 26, ColorAccentInk,
			Vec2((CardW - 120.0f) * 0.5f, 51.0f), Vec2(120.0f, 42.0f), 3, ETextJustify::Center);
		MakeText(Tree, ResultCard, TEXT("Txt_ResultTitle"), TEXT("战斗胜利"), 32, ColorInk,
			Vec2(40.0f, 134.0f), Vec2(CardW - 80.0f, 60.0f), 3, ETextJustify::Center);
		MakeText(Tree, ResultCard, TEXT("Txt_ResultDetail"), TEXT("第 01 / 30 回合结算"), 17, ColorInkMid,
			Vec2(40.0f, 212.0f), Vec2(CardW - 80.0f, 38.0f), 3, ETextJustify::Center);
		MakeButton(Tree, ResultCard, TEXT("Btn_Rematch"), TEXT("再战一场"),
			Vec2(142.0f, 306.0f), Vec2(226.0f, 68.0f), 4, SkinSealSolid, 18);
		MakeButton(Tree, ResultCard, TEXT("Btn_ResultClose"), TEXT("关闭弹窗"),
			Vec2(396.0f, 306.0f), Vec2(182.0f, 68.0f), 4, SkinGhostLight, 18);

		const TArray<FString> RequiredNames = {
			TEXT("RootCanvas"), TEXT("Panel_Ally"), TEXT("Txt_HeroName"), TEXT("Txt_HeroPetTag"),
			TEXT("Txt_HeroTag"), TEXT("Txt_HeroStateBadges"), TEXT("Txt_HeroHp"), TEXT("Txt_HeroPct"),
			TEXT("PB_Hero"), TEXT("PB_HeroTrail"), TEXT("RoundPill"), TEXT("Txt_Round"),
			TEXT("Txt_RoundCap"), TEXT("Txt_StatusNow"), TEXT("Panel_Q_Ally"), TEXT("Panel_Q_Foe"),
			TEXT("Panel_Foe"), TEXT("Txt_FoeName"), TEXT("Txt_FoePetTag"), TEXT("Txt_FoeTag"),
			TEXT("Txt_FoeStateBadges"), TEXT("Txt_FoeHp"), TEXT("Txt_FoePct"), TEXT("PB_Foe"),
			TEXT("PB_FoeTrail"), TEXT("Panel_FoePetBadge"), TEXT("Txt_FoePetName"),
			TEXT("Panel_SkillBanner"), TEXT("Txt_BannerSeal"), TEXT("Txt_SkillBanner"),
			TEXT("Img_StageHero"), TEXT("Img_StageFoe"), TEXT("Txt_Damage"),
			TEXT("Btn_Start"), TEXT("Btn_Pause"), TEXT("Btn_Sp2"), TEXT("Btn_End"),
			TEXT("Btn_BackToPrep"), TEXT("Btn_LogToggle"), TEXT("Btn_LogClose"), TEXT("LogPanel"),
			TEXT("Txt_Log_0"), TEXT("ResultOverlay"), TEXT("Txt_ResultBadge"),
			TEXT("Txt_ResultTitle"), TEXT("Txt_ResultDetail"), TEXT("Btn_Rematch"), TEXT("Btn_ResultClose")
		};
		return VerifyWidgetNames(Tree, TEXT("BattleHUD"), RequiredNames) == 0;
	}

	//=====================================================================================
	//WBP_GM：千里江山浅色卷轴版GM调试抽屉（保留指令入口，未实装分页隐藏）
	//=====================================================================================
	UCanvasPanel* MakeGMPage(UWidgetTree* Tree, UCanvasPanel* ParentPanel, int32 PageIndex, float PanelWidth)
	{
		UCanvasPanel* PageCanvas = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("Panel_Page_%d"), PageIndex));
		AddToCanvas(ParentPanel, PageCanvas, Vec2(28.0f, 200.0f), Vec2(PanelWidth - 56.0f, 1140.0f), 10);
		return PageCanvas;
	}

	void BuildGMTeamAttributes(UWidgetTree* Tree, UCanvasPanel* Page, int32 TeamIndex, float TopOffset)
	{
		const FString TeamTag = FString::FromInt(TeamIndex);
		const float RowHeight = 44.0f;
		const float NameWidth = 170.0f;
		const float KeyWidth = 140.0f;
		const float ValWidth = 140.0f;

		for (int32 RowIndex = 0; RowIndex < 6; ++RowIndex)
		{
			const FString RowTag = FString::FromInt(RowIndex);
			const float Y = TopOffset + RowIndex * (RowHeight + 10.0f);
			MakeEditableBox(Tree, Page, TEXT("Ed_AName_T") + TeamTag + TEXT("_R") + RowTag, FString(), TEXT("属性名"),
				Vec2(0.0f, Y), Vec2(NameWidth, RowHeight), 12);
			MakeEditableBox(Tree, Page, TEXT("Ed_AKey_T") + TeamTag + TEXT("_R") + RowTag, FString(), TEXT("标识"),
				Vec2(NameWidth + 10.0f, Y), Vec2(KeyWidth, RowHeight), 12);
			MakeEditableBox(Tree, Page, TEXT("Ed_AVal_T") + TeamTag + TEXT("_R") + RowTag, FString(), TEXT("数值"),
				Vec2(NameWidth + KeyWidth + 20.0f, Y), Vec2(ValWidth, RowHeight), 12);
			MakeButton(Tree, Page, TEXT("Btn_ADel_T") + TeamTag + TEXT("_R") + RowTag, TEXT("×"),
				Vec2(NameWidth + KeyWidth + ValWidth + 30.0f, Y), Vec2(48.0f, RowHeight), 12, SkinGhostLight, FontSizeCaption);
		}

		const float NewRowY = TopOffset + 6 * (RowHeight + 10.0f) + 8.0f;
		MakeEditableBox(Tree, Page, TEXT("Ed_ANewName_T") + TeamTag, FString(), TEXT("新属性名"), Vec2(0.0f, NewRowY), Vec2(NameWidth, RowHeight), 12);
		MakeEditableBox(Tree, Page, TEXT("Ed_ANewKey_T") + TeamTag, FString(), TEXT("标识"), Vec2(NameWidth + 10.0f, NewRowY), Vec2(KeyWidth, RowHeight), 12);
		MakeEditableBox(Tree, Page, TEXT("Ed_ANewVal_T") + TeamTag, TEXT("0"), TEXT("数值"), Vec2(NameWidth + KeyWidth + 20.0f, NewRowY), Vec2(ValWidth, RowHeight), 12);
		MakeButton(Tree, Page, TEXT("Btn_AAdd_T") + TeamTag, TEXT("+添加"),
			Vec2(NameWidth + KeyWidth + ValWidth + 30.0f, NewRowY), Vec2(100.0f, RowHeight), 12, SkinGoldLight, FontSizeMicro);
	}

	void BuildGMTeamLoadout(UWidgetTree* Tree, UCanvasPanel* Page, int32 TeamIndex, float TopOffset)
	{
		const FString TeamTag = FString::FromInt(TeamIndex);
		MakeText(Tree, Page, TEXT("Txt_PetTitle_T") + TeamTag, TEXT("灵宠"), FontSizeCaption, ColorInk, Vec2(0.0f, TopOffset), Vec2(120.0f, 30.0f), 12);
		MakeEditableBox(Tree, Page, TEXT("Ed_PetName_T") + TeamTag, FString(), TEXT("灵宠 ID"), Vec2(0.0f, TopOffset + 34.0f), Vec2(240.0f, 44.0f), 12);
		MakeButton(Tree, Page, TEXT("Btn_PickPet_T") + TeamTag, TEXT("设置"), Vec2(256.0f, TopOffset + 34.0f), Vec2(100.0f, 44.0f), 12, SkinGoldLight, FontSizeMicro);

		const float OccTop = TopOffset + 104.0f;
		MakeText(Tree, Page, TEXT("Txt_KfTitle_T") + TeamTag, TEXT("功法"), FontSizeCaption, ColorInk, Vec2(0.0f, OccTop), Vec2(120.0f, 30.0f), 12);
		for (int32 SlotIndex = 0; SlotIndex < 3; ++SlotIndex)
		{
			const FString SlotTag = FString::FromInt(SlotIndex);
			MakeText(Tree, Page, TEXT("Txt_KfChip_T") + TeamTag + TEXT("_C") + SlotTag, FString(), FontSizeMicro, ColorInkMid,
				Vec2(SlotIndex * 190.0f, OccTop + 34.0f), Vec2(140.0f, 28.0f), 12);
			MakeButton(Tree, Page, TEXT("Btn_KfDel_T") + TeamTag + TEXT("_C") + SlotTag, TEXT("×"),
				Vec2(SlotIndex * 190.0f + 144.0f, OccTop + 30.0f), Vec2(36.0f, 34.0f), 12, SkinGhostLight, FontSizeMicro);
		}
		MakeEditableBox(Tree, Page, TEXT("Ed_KfIn_T") + TeamTag, FString(), TEXT("功法 ID"), Vec2(0.0f, OccTop + 74.0f), Vec2(240.0f, 44.0f), 12);
		MakeButton(Tree, Page, TEXT("Btn_KfAdd_T") + TeamTag, TEXT("添加"), Vec2(256.0f, OccTop + 74.0f), Vec2(100.0f, 44.0f), 12, SkinGoldLight, FontSizeMicro);

		const float SkillTop = OccTop + 144.0f;
		MakeText(Tree, Page, TEXT("Txt_PwTitle_T") + TeamTag, TEXT("招式"), FontSizeCaption, ColorInk, Vec2(0.0f, SkillTop), Vec2(120.0f, 30.0f), 12);
		for (int32 SlotIndex = 0; SlotIndex < 3; ++SlotIndex)
		{
			const FString SlotTag = FString::FromInt(SlotIndex);
			MakeText(Tree, Page, TEXT("Txt_PwChip_T") + TeamTag + TEXT("_C") + SlotTag, FString(), FontSizeMicro, ColorInkMid,
				Vec2(SlotIndex * 190.0f, SkillTop + 34.0f), Vec2(140.0f, 28.0f), 12);
			MakeButton(Tree, Page, TEXT("Btn_PwDel_T") + TeamTag + TEXT("_C") + SlotTag, TEXT("×"),
				Vec2(SlotIndex * 190.0f + 144.0f, SkillTop + 30.0f), Vec2(36.0f, 34.0f), 12, SkinGhostLight, FontSizeMicro);
		}
		MakeEditableBox(Tree, Page, TEXT("Ed_PwIn_T") + TeamTag, FString(), TEXT("招式 ID"), Vec2(0.0f, SkillTop + 74.0f), Vec2(240.0f, 44.0f), 12);
		MakeButton(Tree, Page, TEXT("Btn_PwAdd_T") + TeamTag, TEXT("添加"), Vec2(256.0f, SkillTop + 74.0f), Vec2(100.0f, 44.0f), 12, SkinGoldLight, FontSizeMicro);

		MakeButton(Tree, Page, TEXT("Btn_Apply_T") + TeamTag, TEXT("应用本页"), Vec2(0.0f, SkillTop + 140.0f), Vec2(180.0f, 52.0f), 14, SkinSealLight, FontSizeCaption);
	}

	bool BuildGM(UWidgetTree* Tree)
	{
		UCanvasPanel* RootCanvas = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("RootCanvas"));
		Tree->RootWidget = RootCanvas;

		//右上角避让Header与战斗EnemyCard的常驻小印章入口
		MakeButton(Tree, RootCanvas, TEXT("Btn_GMToggle"), TEXT("GM"),
			Vec2(CanvasWidth - SafeMargin - 84.0f, 6.0f), Vec2(84.0f, 32.0f), 30, SkinGhostLight, FontSizeMicro);

		UCanvasPanel* GMWindow = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("GMWindow"));
		AddToCanvas(RootCanvas, GMWindow, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 20);
		GMWindow->SetVisibility(ESlateVisibility::Collapsed);

		const float DrawerWidth = 680.0f;
		const float DrawerLeft = CanvasWidth - DrawerWidth - 28.0f;
		MakeFlatImage(Tree, GMWindow, TEXT("GMMask"), ColorScrimMask, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);

		UCanvasPanel* Drawer = MakeScrollMountPanel(Tree, GMWindow, TEXT("GMDrawer"),
			TEXT("ui_scroll_panel_light"), Vec2(DrawerLeft, 34.0f), Vec2(DrawerWidth, CanvasHeight - 68.0f), 2, true);
		MakeFlatImage(Tree, Drawer, TEXT("GMPanel"), FLinearColor(0.0f, 0.0f, 0.0f, 0.0f),
			Vec2(0.0f, 0.0f), Vec2(DrawerWidth, CanvasHeight - 68.0f), 0);

		MakeText(Tree, Drawer, TEXT("Txt_GMTitle"), TEXT("GM 调试卷"), FontSizeTitle, ColorInk, Vec2(28.0f, 28.0f), Vec2(360.0f, 42.0f), 3);
		MakeText(Tree, Drawer, TEXT("Txt_GMSub"), TEXT("编辑器调试专用 . 支持命令行与玩法指令"), FontSizeMicro, ColorInkDim, Vec2(28.0f, 70.0f), Vec2(500.0f, 28.0f), 3);
		MakeButton(Tree, Drawer, TEXT("Btn_GMClose"), TEXT("×"), Vec2(DrawerWidth - 80.0f, 24.0f), Vec2(52.0f, 52.0f), 3, SkinGhostLight, FontSizeTitle);

		static const TCHAR* PageNames[4] = { TEXT("指令台"), TEXT("我方"), TEXT("敌方"), TEXT("进度") };
		const float TabWidth = (DrawerWidth - 56.0f - 36.0f) / 4.0f;
		for (int32 PageIndex = 0; PageIndex < 4; ++PageIndex)
		{
			UButton* TabBtn = MakeButton(Tree, Drawer, FString::Printf(TEXT("Btn_Page_%d"), PageIndex), PageNames[PageIndex],
				Vec2(28.0f + PageIndex * (TabWidth + 12.0f), 118.0f), Vec2(TabWidth, 52.0f), 3,
				PageIndex == 0 ? SkinSealLight : SkinGhostLight, FontSizeCaption);
			//未实装阵容/进度GM页按钮保持Collapsed，所有功能收敛至Page0命令台
			if (PageIndex > 0)
			{
				TabBtn->SetVisibility(ESlateVisibility::Collapsed);
			}
		}

		//页0：命令台
		UCanvasPanel* Page0 = MakeGMPage(Tree, Drawer, 0, DrawerWidth);
		static const struct { const TCHAR* Name; const TCHAR* Label; bool bHide; } CommandButtons[9] = {
			{ TEXT("Btn_GM_Start"),  TEXT("开战"),     true },
			{ TEXT("Btn_GM_End"),    TEXT("提前结束"), true },
			{ TEXT("Btn_GM_Random"), TEXT("随机阵容"), true },
			{ TEXT("Btn_GM_Reset"),  TEXT("重置阵容"), true },
			{ TEXT("Btn_GM_Roster"), TEXT("阵容摘要"), true },
			{ TEXT("Btn_GM_Round"),  TEXT("回合上限"), true },
			{ TEXT("Btn_GM_Speed"),  TEXT("倍速"),     true },
			{ TEXT("Btn_GM_Sim10"),  TEXT("模拟10场"), true },
			{ TEXT("Btn_GM_Help"),   TEXT("命令帮助"), false },
		};
		for (int32 Index = 0; Index < 9; ++Index)
		{
			const int32 Column = Index % 3;
			const int32 Row = Index / 3;
			UButton* CmdBtn = MakeButton(Tree, Page0, CommandButtons[Index].Name, CommandButtons[Index].Label,
				Vec2(CommandButtons[Index].bHide ? (Column * 208.0f) : 0.0f, CommandButtons[Index].bHide ? (Row * 68.0f) : 0.0f),
				Vec2(196.0f, 56.0f), 12, SkinGoldLight, FontSizeCaption);
			if (CommandButtons[Index].bHide)
			{
				CmdBtn->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		UTextBlock* CapLbl = MakeText(Tree, Page0, TEXT("Txt_CapLbl"), TEXT("回合上限"), FontSizeMicro, ColorInkDim, Vec2(0.0f, 224.0f), Vec2(160.0f, 28.0f), 12);
		CapLbl->SetVisibility(ESlateVisibility::Collapsed);
		UComboBoxString* CmbRound = MakeComboBox(Tree, Page0, TEXT("Cmb_Round"), { TEXT("10"), TEXT("20"), TEXT("30") }, TEXT("30"), Vec2(0.0f, 256.0f), Vec2(180.0f, 48.0f), 12);
		CmbRound->SetVisibility(ESlateVisibility::Collapsed);

		MakeEditableBox(Tree, Page0, TEXT("Input_Command"), FString(), TEXT("输入已注册GM命令, 如 Default.PlayAnim idle1"),
			Vec2(0.0f, 84.0f), Vec2(476.0f, 54.0f), 12, FontSizeCaption);
		MakeButton(Tree, Page0, TEXT("Btn_Exec"), TEXT("执行"), Vec2(492.0f, 84.0f), Vec2(124.0f, 54.0f), 12, SkinSealLight, FontSizeCaption);
		for (int32 LineIndex = 0; LineIndex < 3; ++LineIndex)
		{
			MakeText(Tree, Page0, FString::Printf(TEXT("Txt_Gm_%d"), LineIndex), FString(), FontSizeCaption, ColorInkMid,
				Vec2(0.0f, 166.0f + LineIndex * 42.0f), Vec2(DrawerWidth - 56.0f, 36.0f), 12);
		}

		UCanvasPanel* Page1 = MakeGMPage(Tree, Drawer, 1, DrawerWidth);
		MakeText(Tree, Page1, TEXT("Txt_AttrTitle_T0"), TEXT("我方属性编辑"), FontSizeBody, ColorInk, Vec2(0.0f, 0.0f), Vec2(320.0f, 36.0f), 12);
		BuildGMTeamAttributes(Tree, Page1, 0, 44.0f);
		BuildGMTeamLoadout(Tree, Page1, 0, 440.0f);

		UCanvasPanel* Page2 = MakeGMPage(Tree, Drawer, 2, DrawerWidth);
		MakeText(Tree, Page2, TEXT("Txt_AttrTitle_T1"), TEXT("敌方属性编辑"), FontSizeBody, ColorInk, Vec2(0.0f, 0.0f), Vec2(320.0f, 36.0f), 12);
		BuildGMTeamAttributes(Tree, Page2, 1, 44.0f);
		BuildGMTeamLoadout(Tree, Page2, 1, 440.0f);

		UCanvasPanel* Page3 = MakeGMPage(Tree, Drawer, 3, DrawerWidth);
		MakeButton(Tree, Page3, TEXT("Btn_Give_Stone"), TEXT("灵石 +10000"), Vec2(0.0f, 0.0f), Vec2(240.0f, 56.0f), 12, SkinGhostLight, FontSizeCaption);
		MakeButton(Tree, Page3, TEXT("Btn_Give_Core"), TEXT("妖丹 +50"), Vec2(0.0f, 72.0f), Vec2(240.0f, 56.0f), 12, SkinGhostLight, FontSizeCaption);
		MakeButton(Tree, Page3, TEXT("Btn_Give_Cultivation"), TEXT("修为 +50%"), Vec2(0.0f, 144.0f), Vec2(240.0f, 56.0f), 12, SkinGhostLight, FontSizeCaption);
		MakeButton(Tree, Page3, TEXT("Btn_GM_Secret"), TEXT("秘境 +1 层"), Vec2(0.0f, 216.0f), Vec2(240.0f, 56.0f), 12, SkinGhostLight, FontSizeCaption);
		MakeButton(Tree, Page3, TEXT("Btn_ResetProgress"), TEXT("重置进度"), Vec2(0.0f, 288.0f), Vec2(240.0f, 56.0f), 12, SkinDangerLight, FontSizeCaption);
		MakeText(Tree, Page3, TEXT("Txt_Progress"), TEXT("养成数据层未实装"), FontSizeCaption, ColorInkDim, Vec2(0.0f, 368.0f), Vec2(DrawerWidth - 56.0f, 32.0f), 12);

		for (int32 PageIndex = 0; PageIndex < 4; ++PageIndex)
		{
			if (UWidget* PageWidget = Tree->FindWidget(FName(*FString::Printf(TEXT("Panel_Page_%d"), PageIndex))))
			{
				PageWidget->SetVisibility(PageIndex == 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
			}
		}

		const TArray<FString> RequiredNames = {
			TEXT("RootCanvas"), TEXT("GMWindow"), TEXT("Btn_GMToggle"), TEXT("GMPanel"), TEXT("Txt_GMTitle"), TEXT("Btn_GMClose"),
			TEXT("Btn_Page_0"), TEXT("Btn_Page_3"), TEXT("Panel_Page_0"), TEXT("Panel_Page_3"),
			TEXT("Btn_GM_Start"), TEXT("Btn_GM_End"), TEXT("Btn_GM_Random"), TEXT("Btn_GM_Reset"),
			TEXT("Btn_GM_Roster"), TEXT("Btn_GM_Round"), TEXT("Btn_GM_Speed"), TEXT("Btn_GM_Sim10"), TEXT("Btn_GM_Help"),
			TEXT("Cmb_Round"), TEXT("Input_Command"), TEXT("Btn_Exec"), TEXT("Txt_Gm_0"), TEXT("Txt_Gm_2"),
			TEXT("Ed_AName_T0_R0"), TEXT("Ed_AVal_T1_R5"), TEXT("Ed_PetName_T0"), TEXT("Ed_KfIn_T1"),
			TEXT("Txt_KfChip_T0_C0"), TEXT("Btn_PwDel_T1_C2"), TEXT("Btn_Give_Stone"), TEXT("Txt_Progress")
		};
		return VerifyWidgetNames(Tree, TEXT("GM"), RequiredNames) == 0;
	}

	UWidgetBlueprint* LoadOrCreateWidgetBlueprint(const FString& ObjectPath)
	{
		if (UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *ObjectPath))
		{
			return Existing;
		}
		FString PackageName = ObjectPath;
		FString AssetName;
		if (!ObjectPath.Split(TEXT("."), &PackageName, &AssetName))
		{
			AssetName = FPackageName::GetShortName(ObjectPath);
		}
		UPackage* Package = CreatePackage(*PackageName);
		if (!Package)
		{
			return nullptr;
		}
		UWidgetBlueprintFactory* Factory = NewObject<UWidgetBlueprintFactory>();
		Factory->ParentClass = UUserWidget::StaticClass();
		UObject* CreatedObject = Factory->FactoryCreateNew(UWidgetBlueprint::StaticClass(),
			Package, FName(*AssetName), RF_Public | RF_Standalone, nullptr, GWarn);
		UWidgetBlueprint* CreatedWidget = Cast<UWidgetBlueprint>(CreatedObject);
		if (CreatedWidget)
		{
			FAssetRegistryModule::AssetCreated(CreatedWidget);
			print(UI, Display, TEXT("UCleanSoftTissueBakeUICommandlet::LoadOrCreateWidgetBlueprint created asset=%s"), *ObjectPath);
		}
		return CreatedWidget;
	}
}

//*******************************************************************生命周期*******************************************************************//
UCleanSoftTissueBakeUICommandlet::UCleanSoftTissueBakeUICommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
	ShowErrorCount = true;
}

int32 UCleanSoftTissueBakeUICommandlet::Main(const FString& Params)
{
	if (!ImportAllUITextures())
	{
		return 1;
	}

	static const TCHAR* Targets[] = {
		TEXT("/Game/UserWidget/Main/WBP_MainShell.WBP_MainShell"),
		TEXT("/Game/UserWidget/Battle/WBP_BattleHUD.WBP_BattleHUD"),
		TEXT("/Game/UserWidget/Dev/WBP_GM.WBP_GM"),
	};

	int32 FailCount = 0;
	TArray<UPackage*> PackagesToSave;

	FString AssetFilter;
	FParse::Value(*Params, TEXT("Filter="), AssetFilter);

	for (const TCHAR* TargetPath : Targets)
	{
		UWidgetBlueprint* WidgetBlueprint = LoadOrCreateWidgetBlueprint(TargetPath);
		if (!WidgetBlueprint)
		{
			print(UI, Error, TEXT("UCleanSoftTissueBakeUICommandlet::Main load or create failed path=%s"), TargetPath);
			++FailCount;
			continue;
		}
		if (!AssetFilter.IsEmpty() && WidgetBlueprint->GetName() != AssetFilter)
		{
			continue;
		}
		UWidgetTree* WidgetTree = WidgetBlueprint->WidgetTree;
		if (!WidgetTree)
		{
			print(UI, Error, TEXT("UCleanSoftTissueBakeUICommandlet::Main empty widget tree path=%s"), TargetPath);
			++FailCount;
			continue;
		}

		TArray<UWidget*> OldWidgets;
		WidgetTree->GetAllWidgets(OldWidgets);
		WidgetTree->RootWidget = nullptr;
		WidgetBlueprint->WidgetVariableNameToGuidMap.Reset();
		for (UWidget* OldWidget : OldWidgets)
		{
			if (OldWidget)
			{
				OldWidget->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors);
			}
		}

		const FString AssetName = WidgetBlueprint->GetName();
		bool bBuilt = false;
		if (AssetName == TEXT("WBP_MainShell"))
		{
			bBuilt = BuildMainShell(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_BattleHUD"))
		{
			bBuilt = BuildBattleHUD(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_GM"))
		{
			bBuilt = BuildGM(WidgetTree);
		}

		if (!bBuilt)
		{
			print(UI, Error, TEXT("UCleanSoftTissueBakeUICommandlet::Main build failed asset=%s"), *AssetName);
			++FailCount;
			continue;
		}

		const UClass* UnLuaInterfaceClass = UUnLuaInterface::StaticClass();
		bool bHasUnLuaInterface = false;
		for (const FBPInterfaceDescription& InterfaceDesc : WidgetBlueprint->ImplementedInterfaces)
		{
			if (InterfaceDesc.Interface == UnLuaInterfaceClass)
			{
				bHasUnLuaInterface = true;
				break;
			}
		}
		if (!bHasUnLuaInterface && UnLuaInterfaceClass)
		{
			FBlueprintEditorUtils::ImplementNewInterface(WidgetBlueprint, UnLuaInterfaceClass->GetClassPathName());
			print(UI, Display, TEXT("UCleanSoftTissueBakeUICommandlet::Main implemented UnLuaInterface on asset=%s"), *AssetName);
		}

		FKismetEditorUtilities::CompileBlueprint(WidgetBlueprint, EBlueprintCompileOptions::None);
		if (WidgetBlueprint->Status == BS_Error)
		{
			print(UI, Error, TEXT("UCleanSoftTissueBakeUICommandlet::Main compile error asset=%s"), *AssetName);
			++FailCount;
			continue;
		}

		print(UI, Display, TEXT("UCleanSoftTissueBakeUICommandlet::Main built asset=%s"), *AssetName);
		PackagesToSave.Add(WidgetBlueprint->GetOutermost());
	}

	int32 SavedCount = 0;
	for (UPackage* Package : PackagesToSave)
	{
		const bool bSaved = SaveAssetPackage(Package);
		print(UI, Display, TEXT("UCleanSoftTissueBakeUICommandlet::Main save %s -> %s"),
			Package ? *Package->GetName() : TEXT("null"), bSaved ? TEXT("OK") : TEXT("FAIL"));
		if (bSaved)
		{
			++SavedCount;
		}
	}
	if (SavedCount != PackagesToSave.Num())
	{
		++FailCount;
	}

	print(UI, Display, TEXT("UCleanSoftTissueBakeUICommandlet::Main done fail=%d"), FailCount);
	return FailCount == 0 ? 0 : 1;
}

#else

UCleanSoftTissueBakeUICommandlet::UCleanSoftTissueBakeUICommandlet()
{
}

int32 UCleanSoftTissueBakeUICommandlet::Main(const FString& Params)
{
	print(UI, Error, TEXT("UCleanSoftTissueBakeUICommandlet::Main editor-only commandlet unavailable"));
	return 1;
}

#endif
//*******************************************************************生命周期*******************************************************************//
