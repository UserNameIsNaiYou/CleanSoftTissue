//无头烤UI命令: 按2560x1440(16:9)与v2-3-ink-wash-poetry.html(枯墨留白.千里江山)视觉规范烤制WBP_MainShell, WBP_BattleHUD与WBP_GM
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
	//2560x1440原生16:9画布, 相对于v2-3-ink-wash-poetry.html(1920x1080)尺寸倍率为4/3
	constexpr float CanvasWidth = 2560.0f;
	constexpr float CanvasHeight = 1440.0f;
	constexpr float SafeMargin = 58.0f;
	constexpr int32 BattleLogLineCount = 8;
	constexpr int32 PrepPoolCapacity = 84;
	constexpr int32 CodexPoolCapacity = 88;

	//UMG pt字号与1920x1080 CSS px天然1:1视觉对齐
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

	//枯墨留白.千里江山浅色宋画色板
	const FLinearColor ColorSilkBg = FromSrgb(0xF6, 0xF1, 0xE5);
	const FLinearColor ColorSilkPanel = FromSrgb(0xFC, 0xF9, 0xF2);
	const FLinearColor ColorInk = FromSrgb(0x16, 0x1D, 0x1E);
	const FLinearColor ColorInkMid = FromSrgb(0x3A, 0x4B, 0x4D);
	const FLinearColor ColorInkDim = FromSrgb(0x6F, 0x80, 0x80);
	const FLinearColor ColorQingluDeep = FromSrgb(0x13, 0x45, 0x48);
	const FLinearColor ColorQinglu = FromSrgb(0x1D, 0x5F, 0x60);
	const FLinearColor ColorQingluBorder = FromSrgb(0x3B, 0x7E, 0x7C);
	const FLinearColor ColorQingluFill = FromSrgb(0xE3, 0xF2, 0xED);
	const FLinearColor ColorQingluHover = FromSrgb(0xD5, 0xEC, 0xE5);
	const FLinearColor ColorQingluPress = FromSrgb(0xBF, 0xE0, 0xD6);
	const FLinearColor ColorGoldFill = FromSrgb(0xF9, 0xF2, 0xDF);
	const FLinearColor ColorGoldHover = FromSrgb(0xFF, 0xF9, 0xEB);
	const FLinearColor ColorGoldPress = FromSrgb(0xEC, 0xDC, 0xB8);
	const FLinearColor ColorGoldBorder = FromSrgb(0xBC, 0x9A, 0x5A);
	const FLinearColor ColorGoldText = FromSrgb(0x8F, 0x60, 0x12);
	const FLinearColor ColorOchre = FromSrgb(0xA9, 0x7D, 0x47);
	const FLinearColor ColorSeal = FromSrgb(0xA9, 0x4B, 0x3E);
	const FLinearColor ColorSealBg = FromSrgb(0xF9, 0xEE, 0xEB);
	const FLinearColor ColorGhostBorder = FLinearColor(0.23f, 0.49f, 0.48f, 0.36f);
	const FLinearColor ColorCardHover = FLinearColor(0.11f, 0.37f, 0.38f, 0.08f);
	const FLinearColor ColorCardPress = FLinearColor(0.11f, 0.37f, 0.38f, 0.16f);
	const FLinearColor ColorDivider = FLinearColor(0.08f, 0.11f, 0.12f, 0.16f);
	const FLinearColor ColorScrimMask = FLinearColor(0.12f, 0.17f, 0.17f, 0.42f);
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
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(FillColor);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.Color = OutlineColor;
		Brush.OutlineSettings.Width = OutlineWidth;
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

	//创建静态或占位文本控件(允许可选换行)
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

	//三阶全浅调书法按钮样式
	const FButtonSkin SkinSealLight { ColorQingluFill, ColorQingluHover, ColorQingluPress, ColorQingluBorder, ColorQingluDeep, 4.0f, 1.5f };
	const FButtonSkin SkinGoldLight { ColorGoldFill, ColorGoldHover, ColorGoldPress, ColorGoldBorder, ColorInkMid, 4.0f, 1.5f };
	const FButtonSkin SkinGhostLight { FLinearColor(0.99f, 0.98f, 0.96f, 0.90f), ColorSilkPanel, ColorQingluFill, ColorGhostBorder, ColorQingluDeep, 4.0f, 1.5f };
	const FButtonSkin SkinDangerLight { FLinearColor(0.99f, 0.98f, 0.96f, 0.92f), ColorSealBg, ColorSealBg, ColorSeal, ColorSeal, 4.0f, 1.5f };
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
		Style.NormalPadding = FMargin(6.0f, 3.0f);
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

	//创建透明覆盖点击热区(配合自定义Canvas卡片使用)
	UButton* MakeOverlayButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		FVector2D Position, FVector2D Size, int32 ZOrder)
	{
		UButton* ButtonWidget = CreateTreeWidget<UButton>(Tree, Name);
		FButtonStyle Style;
		Style.Normal = MakeRoundedBrush(ColorClear, 0.0f);
		Style.Hovered = MakeRoundedBrush(ColorCardHover, 2.0f, ColorQingluBorder, 1.0f);
		Style.Pressed = MakeRoundedBrush(ColorCardPress, 2.0f, ColorQinglu, 1.5f);
		ButtonWidget->SetStyle(Style);
		AddToCanvas(Canvas, ButtonWidget, Position, Size, ZOrder);
		return ButtonWidget;
	}

	UProgressBar* MakeBrushProgressBar(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FString& FillTextureName, const FString& TrackTextureName,
		FVector2D Position, FVector2D Size, int32 ZOrder, float InitialPercent = 1.0f,
		EProgressBarFillType::Type FillType = EProgressBarFillType::LeftToRight)
	{
		UProgressBar* BarWidget = CreateTreeWidget<UProgressBar>(Tree, Name);
		FProgressBarStyle Style;
		if (TrackTextureName.IsEmpty())
		{
			Style.BackgroundImage.DrawAs = ESlateBrushDrawType::NoDrawType;
		}
		else
		{
			Style.BackgroundImage = MakeTextureBrush(TrackTextureName, ESlateBrushDrawType::Image);
		}
		Style.FillImage = MakeTextureBrush(FillTextureName, ESlateBrushDrawType::Image);
		Style.MarqueeImage = Style.FillImage;
		BarWidget->SetWidgetStyle(Style);
		BarWidget->SetFillColorAndOpacity(FLinearColor::White);
		BarWidget->SetBarFillType(FillType);
		BarWidget->SetPercent(InitialPercent);
		BarWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		AddToCanvas(Canvas, BarWidget, Position, Size, ZOrder);
		return BarWidget;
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
		BoxWidget->WidgetStyle.BackgroundColor = FSlateColor(ColorSilkPanel);
		BoxWidget->WidgetStyle.ForegroundColor = FSlateColor(ColorInk);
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

	//创建左侧墨竹乌木轴竖签按钮条目
	void MakeBambooNavItem(UWidgetTree* Tree, UCanvasPanel* RailCanvas, const FString& Key,
		const FString& VerticalLabel, const FString& VerticalSeal, const FString& IconTexture, float TopY, bool bActive)
	{
		UCanvasPanel* ItemPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("NavItem_") + Key);
		const float PosX = bActive ? 22.0f : 4.0f;
		const FVector2D CardSize(148.0f, 238.0f);
		AddToCanvas(RailCanvas, ItemPanel, Vec2(PosX, TopY), CardSize, 4);

		MakeTexturedImage(Tree, ItemPanel, TEXT("Img_NavBg_") + Key,
			bActive ? TEXT("ui_nav_active") : TEXT("ui_nav_idle"), Vec2(0.0f, 0.0f), CardSize, 0);
		MakeTexturedImage(Tree, ItemPanel, TEXT("Img_NavIco_") + Key,
			IconTexture, Vec2(52.0f, 34.0f), Vec2(44.0f, 44.0f), 2);
		MakeText(Tree, ItemPanel, TEXT("Txt_NavLbl_") + Key, VerticalLabel, 21,
			bActive ? ColorQingluDeep : ColorInkMid, Vec2(12.0f, 88.0f), Vec2(124.0f, 128.0f), 2, ETextJustify::Center, false);

		UCanvasPanel* SealPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_NavSeal_") + Key);
		AddToCanvas(ItemPanel, SealPanel, Vec2(106.0f, 12.0f), Vec2(32.0f, 58.0f), 4);
		MakeFlatImage(Tree, SealPanel, TEXT("Bg_NavSeal_") + Key, ColorSealBg, Vec2(0.0f, 0.0f), Vec2(32.0f, 58.0f), 0);
		MakeText(Tree, SealPanel, TEXT("Txt_NavSeal_") + Key, VerticalSeal, 10, ColorSeal,
			Vec2(0.0f, 3.0f), Vec2(32.0f, 52.0f), 1, ETextJustify::Center, false);
		SealPanel->SetVisibility(bActive ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

		MakeOverlayButton(Tree, ItemPanel, TEXT("Btn_Nav_") + Key, Vec2(8.0f, 6.0f), Vec2(132.0f, 224.0f), 8);
	}

	//创建左侧导航+顶栏卷首题跋
	void BuildMainChrome(UWidgetTree* Tree, UCanvasPanel* Root)
	{
		MakeTexturedImage(Tree, Root, TEXT("Img_MainBgScroll"), TEXT("ui_bg_qianli"),
			Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);

		//左侧墨竹乌木轴竖排主导航
		UCanvasPanel* BambooRail = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("BambooRail"));
		AddToCanvas(Root, BambooRail, Vec2(34.0f, 36.0f), Vec2(180.0f, 1368.0f), 34);

		MakeTexturedImage(Tree, BambooRail, TEXT("Img_SectSealBg"), TEXT("ui_seal_frame"),
			Vec2(32.0f, 18.0f), Vec2(92.0f, 92.0f), 2);
		MakeText(Tree, BambooRail, TEXT("Txt_SectTitle"), TEXT("太清"), 20, ColorSeal,
			Vec2(32.0f, 38.0f), Vec2(92.0f, 50.0f), 3, ETextJustify::Center);

		MakeBambooNavItem(Tree, BambooRail, TEXT("home"), TEXT("洞\n府"), TEXT("栖\n霞"), TEXT("ui_ico_home"), 148.0f, true);
		MakeBambooNavItem(Tree, BambooRail, TEXT("loadout"), TEXT("仙\n途"), TEXT("问\n道"), TEXT("ui_ico_loadout"), 404.0f, false);
		MakeBambooNavItem(Tree, BambooRail, TEXT("battle"), TEXT("演\n武"), TEXT("论\n剑"), TEXT("ui_ico_battle"), 660.0f, false);
		MakeBambooNavItem(Tree, BambooRail, TEXT("codex"), TEXT("图\n鉴"), TEXT("观\n海"), TEXT("ui_ico_codex"), 916.0f, false);

		//顶栏卷首题跋
		UCanvasPanel* PoemHeader = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("PoemHeader"));
		AddToCanvas(Root, PoemHeader, Vec2(235.0f, 32.0f), Vec2(2267.0f, 92.0f), 26);
		MakeFlatImage(Tree, PoemHeader, TEXT("Img_HdrDivider"), ColorDivider, Vec2(0.0f, 88.0f), Vec2(2267.0f, 2.0f), 1);
		MakeText(Tree, PoemHeader, TEXT("Txt_HdrTitle"), TEXT("青绿静室"), 36, ColorInk,
			Vec2(0.0f, 8.0f), Vec2(360.0f, 68.0f), 2);
		MakeFlatImage(Tree, PoemHeader, TEXT("Img_HdrChopBg"), ColorSealBg, Vec2(368.0f, 22.0f), Vec2(72.0f, 38.0f), 2);
		MakeText(Tree, PoemHeader, TEXT("Txt_HdrChop"), TEXT("洞天"), 14, ColorSeal,
			Vec2(368.0f, 26.0f), Vec2(72.0f, 32.0f), 3, ETextJustify::Center);
		MakeText(Tree, PoemHeader, TEXT("Txt_HdrSub"), TEXT("太清剑修 . 洞天静室"), 15, ColorInkDim,
			Vec2(464.0f, 26.0f), Vec2(960.0f, 36.0f), 2);

		//未实装货币/道行条: 按要求创建并默认Collapsed隐藏
		UCanvasPanel* GlobalResPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_GlobalRes"));
		AddToCanvas(PoemHeader, GlobalResPanel, Vec2(1460.0f, 12.0f), Vec2(800.0f, 64.0f), 3);
		static const TCHAR* ResLabels[4] = { TEXT("灵石 0"), TEXT("灵丹 0"), TEXT("山材 0"), TEXT("道行 0") };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			MakeText(Tree, GlobalResPanel, FString::Printf(TEXT("Txt_Res_%d"), Index), ResLabels[Index],
				FontSizeBody, ColorInkMid, Vec2(Index * 196.0f, 12.0f), Vec2(184.0f, 40.0f), 1);
		}
		GlobalResPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	//构造第1页: 洞府
	void BuildMainHomePage(UWidgetTree* Tree, UCanvasPanel* Root)
	{
		UCanvasPanel* PageHome = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Page_Home"));
		AddToCanvas(Root, PageHome, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 12);

		//左中观山崖台 + 枯墨双圆相 + 角色与灵宠舞台
		UCanvasPanel* HomeStage = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_HomeStage"));
		AddToCanvas(PageHome, HomeStage, Vec2(235.0f, 138.0f), Vec2(1240.0f, 1040.0f), 1);

		MakeTexturedImage(Tree, HomeStage, TEXT("Img_HomeEnso"), TEXT("ui_enso_stage"),
			Vec2(126.0f, 8.0f), Vec2(988.0f, 988.0f), 1);
		MakeTexturedImage(Tree, HomeStage, TEXT("Img_HomeHero"), TEXT("ui_circle_frame_qinglu"),
			Vec2(420.0f, 290.0f), Vec2(394.0f, 394.0f), 4);
		MakeTexturedImage(Tree, HomeStage, TEXT("Img_HomePet"), TEXT("ui_circle_frame_qinglu"),
			Vec2(764.0f, 498.0f), Vec2(228.0f, 228.0f), 5);

		//未实装境界文本节点与飘字提示: 保持Collapsed
		UCanvasPanel* RealmPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_HomeRealmInfo"));
		AddToCanvas(HomeStage, RealmPanel, Vec2(28.0f, 52.0f), Vec2(180.0f, 480.0f), 6);
		MakeText(Tree, RealmPanel, TEXT("Txt_HomeRealm"), TEXT("境界未开"), 28, ColorInk, Vec2(0.0f, 0.0f), Vec2(160.0f, 120.0f), 1);
		RealmPanel->SetVisibility(ESlateVisibility::Collapsed);

		UTextBlock* QiBurst = MakeText(Tree, HomeStage, TEXT("Txt_HomeQiBurst"), TEXT("+0"), 28, ColorSeal,
			Vec2(420.0f, 210.0f), Vec2(360.0f, 56.0f), 6, ETextJustify::Center);
		QiBurst->SetVisibility(ESlateVisibility::Collapsed);

		//未实装修为进度横条与坐忘闭关按钮: Collapsed
		UCanvasPanel* CultBar = MakeScrollMountPanel(Tree, PageHome, TEXT("Panel_HomeCultivationBar"),
			TEXT("ui_silk_veil_card"), Vec2(235.0f, 1190.0f), Vec2(1226.0f, 198.0f), 2, false);
		MakeText(Tree, CultBar, TEXT("Txt_HomeExp"), TEXT("气海修为"), FontSizeBody, ColorInk, Vec2(42.0f, 28.0f), Vec2(520.0f, 40.0f), 2);
		MakeBrushProgressBar(Tree, CultBar, TEXT("PB_HomeExp"), TEXT("ui_hp_fill_ally"), TEXT("ui_hp_track"),
			Vec2(42.0f, 92.0f), Vec2(820.0f, 18.0f), 2, 0.0f);
		MakeButton(Tree, CultBar, TEXT("Btn_HomeCultivate"), TEXT("坐忘闭关"), Vec2(910.0f, 56.0f), Vec2(260.0f, 84.0f), 3, SkinSealLight, FontSizeTitle);
		CultBar->SetVisibility(ESlateVisibility::Collapsed);

		//未实装蜡封云游家书: Collapsed
		UCanvasPanel* OfflineLetter = MakeScrollMountPanel(Tree, PageHome, TEXT("Panel_OfflineLetter"),
			TEXT("ui_scroll_panel_light"), Vec2(1506.0f, 156.0f), Vec2(996.0f, 312.0f), 2, false);
		MakeText(Tree, OfflineLetter, TEXT("Txt_BagReward"), TEXT("+0 修为"), FontSizeDisplay, ColorQingluDeep, Vec2(42.0f, 92.0f), Vec2(620.0f, 70.0f), 2);
		MakeButton(Tree, OfflineLetter, TEXT("Btn_HomeClaim"), TEXT("启"), Vec2(812.0f, 102.0f), Vec2(116.0f, 116.0f), 3, SkinDangerLight, FontSizeTitle);
		OfflineLetter->SetVisibility(ESlateVisibility::Collapsed);

		//右侧洞府装裱立轴(因家书未实装且Collapsed, 立轴铺满右侧展现已落地的真实属性/灵宠/演武邀战与导航)
		UCanvasPanel* RightScroll = MakeScrollMountPanel(Tree, PageHome, TEXT("Panel_HomeRightScroll"),
			TEXT("ui_scroll_panel_light"), Vec2(1506.0f, 168.0f), Vec2(996.0f, 1218.0f), 3, true);

		//未实装灵脉三卡: Collapsed
		UCanvasPanel* VeinPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_HomeVein"));
		AddToCanvas(RightScroll, VeinPanel, Vec2(48.0f, 48.0f), Vec2(900.0f, 220.0f), 2);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			MakeText(Tree, VeinPanel, FString::Printf(TEXT("Txt_Vein_%d"), Index), TEXT("--"), FontSizeBody, ColorInkDim,
				Vec2(Index * 290.0f, 40.0f), Vec2(260.0f, 44.0f), 1);
		}
		VeinPanel->SetVisibility(ESlateVisibility::Collapsed);

		//实装内容1: 本尊真实战备概览 + 随行灵宠
		MakeFlatImage(Tree, RightScroll, TEXT("Img_HomeHdrLine1"), ColorDivider, Vec2(48.0f, 92.0f), Vec2(900.0f, 2.0f), 2);
		MakeFlatImage(Tree, RightScroll, TEXT("Seal_HomeHdr1"), ColorSealBg, Vec2(48.0f, 46.0f), Vec2(66.0f, 34.0f), 2);
		MakeText(Tree, RightScroll, TEXT("Txt_HomeSeal1"), TEXT("道体"), 12, ColorSeal, Vec2(48.0f, 50.0f), Vec2(66.0f, 28.0f), 3, ETextJustify::Center);
		MakeText(Tree, RightScroll, TEXT("Txt_HomeHeroSummaryTitle"), TEXT("太清剑修 . 当前真实战斗属性"), 20, ColorInk,
			Vec2(128.0f, 42.0f), Vec2(780.0f, 44.0f), 2);

		for (int32 Index = 0; Index < 6; ++Index)
		{
			const int32 Col = Index % 3;
			const int32 Row = Index / 3;
			const float BoxX = 48.0f + Col * 306.0f;
			const float BoxY = 122.0f + Row * 116.0f;
			MakeTexturedImage(Tree, RightScroll, FString::Printf(TEXT("Bg_HomeStat_%d"), Index), TEXT("ui_silk_veil_card"),
				Vec2(BoxX, BoxY), Vec2(288.0f, 96.0f), 2, ESlateBrushDrawType::Box, FMargin(16.0f / 256.0f));
			MakeText(Tree, RightScroll, FString::Printf(TEXT("Txt_HomeStat_%d"), Index), TEXT("--"), 16, ColorInk,
				Vec2(BoxX + 18.0f, BoxY + 26.0f), Vec2(252.0f, 44.0f), 3);
		}

		//当前出战灵宠小卡
		MakeTexturedImage(Tree, RightScroll, TEXT("Bg_HomeSummaryPet"), TEXT("ui_scroll_panel_qinglu"),
			Vec2(48.0f, 378.0f), Vec2(900.0f, 154.0f), 2, ESlateBrushDrawType::Box, FMargin(16.0f / 256.0f));
		MakeTexturedImage(Tree, RightScroll, TEXT("Img_HomeSummaryPetFrame"), TEXT("ui_circle_frame_qinglu"),
			Vec2(76.0f, 400.0f), Vec2(110.0f, 110.0f), 3);
		MakeTexturedImage(Tree, RightScroll, TEXT("Img_HomeSummaryPetIcon"), TEXT("ui_ico_home"),
			Vec2(86.0f, 410.0f), Vec2(90.0f, 90.0f), 4);
		MakeText(Tree, RightScroll, TEXT("Txt_HomeSummaryPetName"), TEXT("随行灵宠 . 灵狐"), 22, ColorQingluDeep,
			Vec2(212.0f, 404.0f), Vec2(690.0f, 44.0f), 3);
		MakeText(Tree, RightScroll, TEXT("Txt_HomeSummaryPetDesc"), TEXT("点击右侧仙途或演武可调整并查看配置"), 15, ColorInkMid,
			Vec2(212.0f, 456.0f), Vec2(690.0f, 40.0f), 3);

		//实装内容2: 寒潭论剑 . 演武邀战卡
		MakeFlatImage(Tree, RightScroll, TEXT("Img_HomeHdrLine2"), ColorDivider, Vec2(48.0f, 646.0f), Vec2(900.0f, 2.0f), 2);
		MakeFlatImage(Tree, RightScroll, TEXT("Seal_HomeHdr2"), ColorSealBg, Vec2(48.0f, 600.0f), Vec2(66.0f, 34.0f), 2);
		MakeText(Tree, RightScroll, TEXT("Txt_HomeSeal2"), TEXT("论剑"), 12, ColorSeal, Vec2(48.0f, 604.0f), Vec2(66.0f, 28.0f), 3, ETextJustify::Center);
		MakeText(Tree, RightScroll, TEXT("Txt_HomeBossHdr"), TEXT("寒潭石窟 . 演武挑战目标"), 20, ColorInk,
			Vec2(128.0f, 596.0f), Vec2(780.0f, 44.0f), 2);

		UCanvasPanel* BossCard = MakeScrollMountPanel(Tree, RightScroll, TEXT("Panel_HomeBossCard"),
			TEXT("ui_duel_banner"), Vec2(48.0f, 680.0f), Vec2(900.0f, 224.0f), 3, false);
		MakeTexturedImage(Tree, BossCard, TEXT("Img_HomeBossFrame"), TEXT("ui_circle_frame_seal"),
			Vec2(32.0f, 42.0f), Vec2(140.0f, 140.0f), 2);
		MakeTexturedImage(Tree, BossCard, TEXT("Img_HomeBossIcon"), TEXT("ui_ico_battle"),
			Vec2(46.0f, 56.0f), Vec2(112.0f, 112.0f), 3);
		MakeText(Tree, BossCard, TEXT("Txt_HomeBossName"), TEXT("大孔雀明王"), 26, ColorInk,
			Vec2(198.0f, 58.0f), Vec2(500.0f, 48.0f), 2);
		MakeText(Tree, BossCard, TEXT("Txt_HomeBossSub"), TEXT("前往演武选择灵宠与对手进入GAS实战"), 15, ColorInkMid,
			Vec2(198.0f, 118.0f), Vec2(540.0f, 40.0f), 2);
		MakeText(Tree, BossCard, TEXT("Txt_HomeBossGo"), TEXT("赴约 »"), 20, ColorSeal,
			Vec2(738.0f, 90.0f), Vec2(130.0f, 44.0f), 2, ETextJustify::Right);
		MakeOverlayButton(Tree, BossCard, TEXT("Btn_HomeGoBattle"), Vec2(0.0f, 0.0f), Vec2(900.0f, 224.0f), 6);

		//底部快捷入口
		MakeButton(Tree, RightScroll, TEXT("Btn_HomeGoLoadout"), TEXT("观览仙途 . 根骨灵宠"),
			Vec2(48.0f, 1086.0f), Vec2(436.0f, 76.0f), 4, SkinGhostLight, FontSizeBody);
		MakeButton(Tree, RightScroll, TEXT("Btn_HomeGoCodex"), TEXT("展开《千里山海图谱》"),
			Vec2(512.0f, 1086.0f), Vec2(436.0f, 76.0f), 4, SkinGoldLight, FontSizeBody);
	}

	//构造第2页: 仙途(道体6项真实属性 + 八角月洞花窗 + 技能与随行灵宠, 未实装装备6槽位隐藏)
	void BuildMainLoadoutPage(UWidgetTree* Tree, UCanvasPanel* Root)
	{
		UCanvasPanel* PageLoadout = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Page_Loadout"));
		AddToCanvas(Root, PageLoadout, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 12);
		PageLoadout->SetVisibility(ESlateVisibility::Collapsed);

		//左侧大立轴
		UCanvasPanel* LeftScroll = MakeScrollMountPanel(Tree, PageLoadout, TEXT("Panel_LoadoutLeft"),
			TEXT("ui_scroll_panel_light"), Vec2(235.0f, 155.0f), Vec2(1434.0f, 1040.0f), 2, true);
		MakeFlatImage(Tree, LeftScroll, TEXT("Img_LoadoutLine"), ColorDivider, Vec2(42.0f, 86.0f), Vec2(1350.0f, 2.0f), 2);
		MakeFlatImage(Tree, LeftScroll, TEXT("Seal_LoadoutHdr"), ColorSealBg, Vec2(42.0f, 42.0f), Vec2(66.0f, 34.0f), 2);
		MakeText(Tree, LeftScroll, TEXT("Txt_LoadoutSeal"), TEXT("天工"), 12, ColorSeal, Vec2(42.0f, 46.0f), Vec2(66.0f, 28.0f), 3, ETextJustify::Center);
		MakeText(Tree, LeftScroll, TEXT("Txt_LoadoutLeftHdr"), TEXT("太清仙箓 . 道体根骨与随行"), 20, ColorInk,
			Vec2(122.0f, 38.0f), Vec2(820.0f, 44.0f), 2);

		//八角月洞花窗与主角居于左轴正中
		MakeTexturedImage(Tree, LeftScroll, TEXT("Img_OctagonWindow"), TEXT("ui_octagon_window"),
			Vec2(327.0f, 78.0f), Vec2(780.0f, 715.0f), 1);
		MakeTexturedImage(Tree, LeftScroll, TEXT("Img_LoadoutHero"), TEXT("ui_circle_frame_qinglu"),
			Vec2(542.0f, 176.0f), Vec2(350.0f, 350.0f), 3);
		MakeText(Tree, LeftScroll, TEXT("Txt_LoadoutHeroName"), TEXT("无名剑修"), 28, ColorInk,
			Vec2(417.0f, 558.0f), Vec2(600.0f, 52.0f), 3, ETextJustify::Center);
		UTextBlock* RealmSub = MakeText(Tree, LeftScroll, TEXT("Txt_LoadoutHeroSub"), TEXT("境界未做"), 13, ColorQinglu,
			Vec2(417.0f, 610.0f), Vec2(600.0f, 32.0f), 3, ETextJustify::Center);
		RealmSub->SetVisibility(ESlateVisibility::Collapsed);

		//真实6项C++战斗属性(2x3双栏展示)
		for (int32 Index = 0; Index < 6; ++Index)
		{
			const int32 Col = Index % 2;
			const int32 Row = Index / 2;
			const float PillX = 337.0f + Col * 392.0f;
			const float PillY = 656.0f + Row * 66.0f;
			MakeFlatImage(Tree, LeftScroll, FString::Printf(TEXT("Line_LoadoutStat_%d"), Index), ColorDivider,
				Vec2(PillX, PillY + 48.0f), Vec2(368.0f, 1.5f), 2);
			MakeText(Tree, LeftScroll, FString::Printf(TEXT("Txt_LoadoutStat_%d"), Index), TEXT("--"), 16, ColorInk,
				Vec2(PillX + 8.0f, PillY + 8.0f), Vec2(352.0f, 38.0f), 3);
		}

		//未实装左右6件装备槽 & 6项额外副属性: 保持Collapsed
		UCanvasPanel* EqLeft = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_LoadoutEqLeft"));
		AddToCanvas(LeftScroll, EqLeft, Vec2(42.0f, 120.0f), Vec2(360.0f, 760.0f), 4);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			MakeText(Tree, EqLeft, FString::Printf(TEXT("Txt_EqLeft_%d"), Index), TEXT("--"), FontSizeCaption, ColorInkDim, Vec2(0.0f, Index * 200.0f), Vec2(320.0f, 40.0f), 1);
		}
		EqLeft->SetVisibility(ESlateVisibility::Collapsed);

		UCanvasPanel* EqRight = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_LoadoutEqRight"));
		AddToCanvas(LeftScroll, EqRight, Vec2(1032.0f, 120.0f), Vec2(360.0f, 760.0f), 4);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			MakeText(Tree, EqRight, FString::Printf(TEXT("Txt_EqRight_%d"), Index), TEXT("--"), FontSizeCaption, ColorInkDim, Vec2(0.0f, Index * 200.0f), Vec2(320.0f, 40.0f), 1);
		}
		EqRight->SetVisibility(ESlateVisibility::Collapsed);

		UCanvasPanel* ExtraStats = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_LoadoutStatExtra"));
		AddToCanvas(LeftScroll, ExtraStats, Vec2(337.0f, 880.0f), Vec2(760.0f, 120.0f), 4);
		for (int32 Index = 0; Index < 6; ++Index)
		{
			MakeText(Tree, ExtraStats, FString::Printf(TEXT("Txt_LoadoutStatExtra_%d"), Index), TEXT("--"), FontSizeMicro, ColorInkDim, Vec2(0.0f, 0.0f), Vec2(100.0f, 24.0f), 1);
		}
		ExtraStats->SetVisibility(ESlateVisibility::Collapsed);

		//右侧青绿冷金立轴: 技能与灵宠
		UCanvasPanel* RightScroll = MakeScrollMountPanel(Tree, PageLoadout, TEXT("Panel_LoadoutRight"),
			TEXT("ui_scroll_panel_qinglu"), Vec2(1706.0f, 155.0f), Vec2(795.0f, 1040.0f), 2, true);
		MakeFlatImage(Tree, RightScroll, TEXT("Img_LoadoutRightLine1"), ColorDivider, Vec2(38.0f, 86.0f), Vec2(719.0f, 2.0f), 2);
		MakeFlatImage(Tree, RightScroll, TEXT("Seal_LoadoutRight1"), ColorSealBg, Vec2(38.0f, 42.0f), Vec2(66.0f, 34.0f), 2);
		MakeText(Tree, RightScroll, TEXT("Txt_LoadoutRightSeal1"), TEXT("剑典"), 12, ColorSeal, Vec2(38.0f, 46.0f), Vec2(66.0f, 28.0f), 3, ETextJustify::Center);
		MakeText(Tree, RightScroll, TEXT("Txt_LoadoutRightHdr1"), TEXT("基础招式与DT_Skill"), 20, ColorQingluDeep, Vec2(118.0f, 38.0f), Vec2(620.0f, 44.0f), 2);

		//最多3条技能卡(GAS基础攻击 + DT_Skill实表)
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float CardY = 112.0f + Index * 126.0f;
			UCanvasPanel* SkillCard = MakeScrollMountPanel(Tree, RightScroll, FString::Printf(TEXT("Panel_LoadoutSkill_%d"), Index),
				TEXT("ui_scroll_panel_light"), Vec2(38.0f, CardY), Vec2(719.0f, 110.0f), 3, false);
			MakeTexturedImage(Tree, SkillCard, FString::Printf(TEXT("Img_LoadoutSkillFrame_%d"), Index), TEXT("ui_circle_frame_qinglu"),
				Vec2(18.0f, 19.0f), Vec2(72.0f, 72.0f), 2);
			MakeTexturedImage(Tree, SkillCard, FString::Printf(TEXT("Img_LoadoutSkill_%d"), Index), TEXT("ui_ico_loadout"),
				Vec2(24.0f, 25.0f), Vec2(60.0f, 60.0f), 3);
			MakeText(Tree, SkillCard, FString::Printf(TEXT("Txt_LoadoutSkillName_%d"), Index), TEXT("普通剑击"), 18, ColorInk,
				Vec2(108.0f, 18.0f), Vec2(580.0f, 36.0f), 2);
			MakeText(Tree, SkillCard, FString::Printf(TEXT("Txt_LoadoutSkillMeta_%d"), Index), TEXT("伤害倍率 100%"), 13, ColorInkMid,
				Vec2(108.0f, 58.0f), Vec2(580.0f, 34.0f), 2);
			MakeOverlayButton(Tree, SkillCard, FString::Printf(TEXT("Btn_LoadoutSkill_%d"), Index), Vec2(0.0f, 0.0f), Vec2(719.0f, 110.0f), 6);
		}

		//契约灵宠区
		MakeFlatImage(Tree, RightScroll, TEXT("Img_LoadoutRightLine2"), ColorDivider, Vec2(38.0f, 560.0f), Vec2(719.0f, 2.0f), 2);
		MakeFlatImage(Tree, RightScroll, TEXT("Seal_LoadoutRight2"), ColorSealBg, Vec2(38.0f, 516.0f), Vec2(66.0f, 34.0f), 2);
		MakeText(Tree, RightScroll, TEXT("Txt_LoadoutRightSeal2"), TEXT("契约"), 12, ColorSeal, Vec2(38.0f, 520.0f), Vec2(66.0f, 28.0f), 3, ETextJustify::Center);
		MakeText(Tree, RightScroll, TEXT("Txt_LoadoutRightHdr2"), TEXT("当前选定随行灵宠"), 20, ColorQingluDeep, Vec2(118.0f, 512.0f), Vec2(620.0f, 44.0f), 2);

		for (int32 Index = 0; Index < 2; ++Index)
		{
			const float PetY = 588.0f + Index * 144.0f;
			UCanvasPanel* PetCard = MakeScrollMountPanel(Tree, RightScroll, FString::Printf(TEXT("Panel_LoadoutPet_%d"), Index),
				TEXT("ui_scroll_panel_light"), Vec2(38.0f, PetY), Vec2(719.0f, 128.0f), 3, false);
			MakeTexturedImage(Tree, PetCard, FString::Printf(TEXT("Img_LoadoutPetFrame_%d"), Index), TEXT("ui_circle_frame_qinglu"),
				Vec2(18.0f, 22.0f), Vec2(84.0f, 84.0f), 2);
			MakeTexturedImage(Tree, PetCard, FString::Printf(TEXT("Img_LoadoutPet_%d"), Index), TEXT("ui_ico_home"),
				Vec2(26.0f, 30.0f), Vec2(68.0f, 68.0f), 3);
			MakeText(Tree, PetCard, FString::Printf(TEXT("Txt_LoadoutPetName_%d"), Index), TEXT("灵狐"), 20, ColorInk,
				Vec2(122.0f, 24.0f), Vec2(560.0f, 40.0f), 2);
			MakeText(Tree, PetCard, FString::Printf(TEXT("Txt_LoadoutPetMeta_%d"), Index), TEXT("随行"), 14, ColorInkMid,
				Vec2(122.0f, 68.0f), Vec2(560.0f, 36.0f), 2);
			MakeOverlayButton(Tree, PetCard, FString::Printf(TEXT("Btn_LoadoutPet_%d"), Index), Vec2(0.0f, 0.0f), Vec2(719.0f, 128.0f), 6);
			if (Index == 1)
			{
				PetCard->SetVisibility(ESlateVisibility::Collapsed);
			}
		}

		MakeButton(Tree, RightScroll, TEXT("Btn_LoadoutToBattle"), TEXT("前往演武调整阵容 »"),
			Vec2(38.0f, 922.0f), Vec2(719.0f, 74.0f), 4, SkinSealLight, FontSizeBody);

		//底部铭文详情条
		UCanvasPanel* InspBar = MakeScrollMountPanel(Tree, PageLoadout, TEXT("Panel_LoadoutInspBar"),
			TEXT("ui_silk_veil_card"), Vec2(235.0f, 1236.0f), Vec2(2267.0f, 158.0f), 3, false);
		MakeTexturedImage(Tree, InspBar, TEXT("Img_LoadoutInspFrame"), TEXT("ui_circle_frame_qinglu"),
			Vec2(36.0f, 29.0f), Vec2(100.0f, 100.0f), 2);
		MakeTexturedImage(Tree, InspBar, TEXT("Img_LoadoutInspIcon"), TEXT("ui_ico_loadout"),
			Vec2(48.0f, 41.0f), Vec2(76.0f, 76.0f), 3);
		MakeText(Tree, InspBar, TEXT("Txt_LoadoutInspTitle"), TEXT("普通剑击"), 22, ColorInk,
			Vec2(164.0f, 28.0f), Vec2(640.0f, 44.0f), 2);
		MakeText(Tree, InspBar, TEXT("Txt_LoadoutInspStat"), TEXT("伤害倍率 100%"), 15, ColorQinglu,
			Vec2(164.0f, 80.0f), Vec2(960.0f, 36.0f), 2);
		MakeText(Tree, InspBar, TEXT("Txt_LoadoutInspDesc"), TEXT("点击右侧技能或灵宠查看真实配置参数"), 15, ColorInkMid,
			Vec2(840.0f, 42.0f), Vec2(1380.0f, 84.0f), 2, ETextJustify::Left, true);
	}

	//构造第3页: 演武布阵(对弈预演 + 选灵宠/择对手真实配置 + 进入Scenario.Battle)
	void BuildMainBattlePrepPage(UWidgetTree* Tree, UCanvasPanel* Root)
	{
		UCanvasPanel* PagePrep = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Page_BattlePrep"));
		AddToCanvas(Root, PagePrep, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 12);
		PagePrep->SetVisibility(ESlateVisibility::Collapsed);

		//左侧青绿立轴: 论剑对弈预览 + 阵牌 + 回合数 + 开战入口
		UCanvasPanel* PrepLeft = MakeScrollMountPanel(Tree, PagePrep, TEXT("Panel_PrepLeft"),
			TEXT("ui_scroll_panel_qinglu"), Vec2(235.0f, 155.0f), Vec2(1020.0f, 1235.0f), 2, true);

		UCanvasPanel* DuelBanner = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_PrepDuel"));
		AddToCanvas(PrepLeft, DuelBanner, Vec2(40.0f, 36.0f), Vec2(940.0f, 308.0f), 2);
		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelBg"), TEXT("ui_duel_banner"),
			Vec2(0.0f, 0.0f), Vec2(940.0f, 308.0f), 0, ESlateBrushDrawType::Box, FMargin(16.0f / 256.0f));
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepAllyTitle"), TEXT("无名剑修 . 灵狐"), 14, ColorQingluDeep,
			Vec2(24.0f, 16.0f), Vec2(400.0f, 32.0f), 2);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepEnemyTitle"), TEXT("寒潭妖王 . 大孔雀明王"), 14, ColorSeal,
			Vec2(516.0f, 16.0f), Vec2(400.0f, 32.0f), 2, ETextJustify::Right);

		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelHero"), TEXT("ui_circle_frame_qinglu"),
			Vec2(118.0f, 62.0f), Vec2(198.0f, 198.0f), 3);
		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelPet"), TEXT("ui_circle_frame_qinglu"),
			Vec2(290.0f, 126.0f), Vec2(132.0f, 132.0f), 4);
		UImage* OccPlaceholder = MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelOcc"), TEXT("ui_circle_frame_qinglu"),
			Vec2(16.0f, 136.0f), Vec2(100.0f, 100.0f), 2);
		OccPlaceholder->SetVisibility(ESlateVisibility::Collapsed);

		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelCenterSeal"), TEXT("ui_circle_frame_qinglu"),
			Vec2(426.0f, 110.0f), Vec2(88.0f, 88.0f), 3);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepDuelCenterSeal"), TEXT("弈"), 28, ColorQingluDeep,
			Vec2(426.0f, 126.0f), Vec2(88.0f, 56.0f), 4, ETextJustify::Center);

		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelEnemy"), TEXT("ui_circle_frame_seal"),
			Vec2(624.0f, 54.0f), Vec2(216.0f, 216.0f), 3);

		MakeText(Tree, DuelBanner, TEXT("Txt_PrepAllyPower"), TEXT("我方综合评估 12,480"), 16, ColorQingluDeep,
			Vec2(24.0f, 268.0f), Vec2(420.0f, 32.0f), 3);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepEnemyPower"), TEXT("敌方综合评估 12,100"), 16, ColorSeal,
			Vec2(496.0f, 268.0f), Vec2(420.0f, 32.0f), 3, ETextJustify::Right);

		//阵牌标题
		MakeFlatImage(Tree, PrepLeft, TEXT("Img_PrepSlotsLine"), ColorDivider, Vec2(40.0f, 412.0f), Vec2(940.0f, 2.0f), 2);
		MakeFlatImage(Tree, PrepLeft, TEXT("Seal_PrepSlots"), ColorSealBg, Vec2(40.0f, 368.0f), Vec2(66.0f, 34.0f), 2);
		MakeText(Tree, PrepLeft, TEXT("Txt_PrepSeal"), TEXT("阵牌"), 12, ColorSeal, Vec2(40.0f, 372.0f), Vec2(66.0f, 28.0f), 3, ETextJustify::Center);
		MakeText(Tree, PrepLeft, TEXT("Txt_PrepSlotsHdr"), TEXT("已装配出战配置(主将 + 灵宠 + 挑战对手)"), 19, ColorQingluDeep,
			Vec2(120.0f, 364.0f), Vec2(840.0f, 42.0f), 2);

		//3个真实有效槽位(主将 / 灵宠 / 对手)
		struct FPrepSlotDef { const TCHAR* Key; const TCHAR* Role; const TCHAR* FallbackName; float PosX; };
		const FPrepSlotDef ActiveSlotDefs[3] = {
			{ TEXT("Hero"),  TEXT("主将"), TEXT("无名剑修"), 40.0f },
			{ TEXT("Pet"),   TEXT("灵宠"), TEXT("灵狐"),     360.0f },
			{ TEXT("Enemy"), TEXT("对手"), TEXT("大孔雀明王"), 680.0f },
		};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FPrepSlotDef& Def = ActiveSlotDefs[Index];
			UCanvasPanel* SlotPanel = MakeScrollMountPanel(Tree, PrepLeft, FString::Printf(TEXT("Panel_PrepSlot%s"), Def.Key),
				TEXT("ui_scroll_panel_light"), Vec2(Def.PosX, 438.0f), Vec2(300.0f, 268.0f), 3, false);
			MakeFlatImage(Tree, SlotPanel, FString::Printf(TEXT("Bg_PrepRole_%s"), Def.Key),
				Index == 2 ? ColorSealBg : ColorQingluFill, Vec2(106.0f, 18.0f), Vec2(88.0f, 32.0f), 2);
			MakeText(Tree, SlotPanel, FString::Printf(TEXT("Txt_PrepRole_%s"), Def.Key), Def.Role, 12,
				Index == 2 ? ColorSeal : ColorQingluDeep, Vec2(106.0f, 22.0f), Vec2(88.0f, 26.0f), 3, ETextJustify::Center);
			MakeTexturedImage(Tree, SlotPanel, FString::Printf(TEXT("Frame_PrepSlot%s"), Def.Key),
				Index == 2 ? TEXT("ui_circle_frame_seal") : TEXT("ui_circle_frame_qinglu"),
				Vec2(96.0f, 62.0f), Vec2(108.0f, 108.0f), 2);
			MakeTexturedImage(Tree, SlotPanel, FString::Printf(TEXT("Img_PrepSlot%s"), Def.Key), TEXT("ui_ico_battle"),
				Vec2(106.0f, 72.0f), Vec2(88.0f, 88.0f), 3);
			MakeText(Tree, SlotPanel, FString::Printf(TEXT("Txt_PrepSlot%sName"), Def.Key), Def.FallbackName, 17, ColorInk,
				Vec2(16.0f, 182.0f), Vec2(268.0f, 36.0f), 2, ETextJustify::Center);
			MakeText(Tree, SlotPanel, FString::Printf(TEXT("Txt_PrepSlot%sSub"), Def.Key), TEXT("点击右侧切换"), 12, ColorInkMid,
				Vec2(16.0f, 222.0f), Vec2(268.0f, 30.0f), 2, ETextJustify::Center);
			MakeOverlayButton(Tree, SlotPanel, FString::Printf(TEXT("Btn_PrepSlot%s"), Def.Key), Vec2(0.0f, 0.0f), Vec2(300.0f, 268.0f), 6);
		}

		//未实装功法/精怪阵牌槽位: 保持Collapsed
		static const TCHAR* HiddenSlotKeys[4] = { TEXT("Tech_0"), TEXT("Tech_1"), TEXT("Occ_0"), TEXT("Occ_1") };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			UCanvasPanel* HiddenSlot = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("Panel_PrepSlot%s"), HiddenSlotKeys[Index]));
			AddToCanvas(PrepLeft, HiddenSlot, Vec2(40.0f, 720.0f), Vec2(200.0f, 120.0f), 2);
			HiddenSlot->SetVisibility(ESlateVisibility::Collapsed);
		}

		//选中详情与回合上限选择
		UCanvasPanel* DetailPanel = MakeScrollMountPanel(Tree, PrepLeft, TEXT("Panel_PrepSelectedDetail"),
			TEXT("ui_silk_veil_card"), Vec2(40.0f, 734.0f), Vec2(940.0f, 214.0f), 3, false);
		MakeText(Tree, DetailPanel, TEXT("Txt_PrepDetailTitle"), TEXT("当前对弈参数预览"), 19, ColorInk,
			Vec2(28.0f, 20.0f), Vec2(620.0f, 40.0f), 2);
		MakeText(Tree, DetailPanel, TEXT("Txt_PrepDetailStats"), TEXT("我方与敌方参数将在右侧选定后直接写入FStartBattleData"), 15, ColorInkMid,
			Vec2(28.0f, 68.0f), Vec2(884.0f, 68.0f), 2, ETextJustify::Left, true);
		MakeText(Tree, DetailPanel, TEXT("Txt_PrepRoundLbl"), TEXT("回合上限:"), 15, ColorInk,
			Vec2(28.0f, 152.0f), Vec2(120.0f, 36.0f), 2);
		MakeButton(Tree, DetailPanel, TEXT("Btn_PrepRound_10"), TEXT("10 回合"), Vec2(158.0f, 144.0f), Vec2(130.0f, 48.0f), 3, SkinGhostLight, FontSizeCaption);
		MakeButton(Tree, DetailPanel, TEXT("Btn_PrepRound_20"), TEXT("20 回合"), Vec2(304.0f, 144.0f), Vec2(130.0f, 48.0f), 3, SkinGhostLight, FontSizeCaption);
		MakeButton(Tree, DetailPanel, TEXT("Btn_PrepRound_30"), TEXT("30 回合"), Vec2(450.0f, 144.0f), Vec2(130.0f, 48.0f), 3, SkinGhostLight, FontSizeCaption);

		MakeButton(Tree, PrepLeft, TEXT("Btn_EnterCombat"), TEXT("挥墨拔剑 . 进入实战演武"),
			Vec2(40.0f, 1086.0f), Vec2(940.0f, 92.0f), 4, SkinSealLight, 22);

		//右侧选择池立轴
		UCanvasPanel* PrepRight = MakeScrollMountPanel(Tree, PagePrep, TEXT("Panel_PrepRight"),
			TEXT("ui_scroll_panel_light"), Vec2(1294.0f, 155.0f), Vec2(1208.0f, 1235.0f), 2, true);
		MakeFlatImage(Tree, PrepRight, TEXT("Img_PrepTabLine"), ColorDivider, Vec2(40.0f, 104.0f), Vec2(1128.0f, 2.0f), 2);

		MakeButton(Tree, PrepRight, TEXT("Btn_PrepTab_pets"), TEXT("选灵宠"), Vec2(40.0f, 36.0f), Vec2(180.0f, 56.0f), 3, SkinGhostLight, 18);
		MakeButton(Tree, PrepRight, TEXT("Btn_PrepTab_enemies"), TEXT("择强敌"), Vec2(236.0f, 36.0f), Vec2(180.0f, 56.0f), 3, SkinGhostLight, 18);
		UButton* HiddenTechTab = MakeButton(Tree, PrepRight, TEXT("Btn_PrepTab_techniques"), TEXT("选功法"), Vec2(432.0f, 36.0f), Vec2(180.0f, 56.0f), 3, SkinGhostLight, 18);
		HiddenTechTab->SetVisibility(ESlateVisibility::Collapsed);
		UButton* HiddenOccTab = MakeButton(Tree, PrepRight, TEXT("Btn_PrepTab_occultisms"), TEXT("选精怪"), Vec2(628.0f, 36.0f), Vec2(180.0f, 56.0f), 3, SkinGhostLight, 18);
		HiddenOccTab->SetVisibility(ESlateVisibility::Collapsed);

		MakeText(Tree, PrepRight, TEXT("Txt_PrepPoolHint"), TEXT("点击卡片实时更新左侧阵容与进战参数"), 14, ColorQinglu,
			Vec2(540.0f, 48.0f), Vec2(620.0f, 36.0f), 2, ETextJustify::Right);

		UScrollBox* PrepScroll = CreateTreeWidget<UScrollBox>(Tree, TEXT("Scroll_PrepPool"));
		AddToCanvas(PrepRight, PrepScroll, Vec2(40.0f, 126.0f), Vec2(1128.0f, 1064.0f), 3);
		UUniformGridPanel* PrepGrid = CreateTreeWidget<UUniformGridPanel>(Tree, TEXT("Grid_PrepPool"));
		PrepGrid->SetSlotPadding(FMargin(10.0f, 10.0f));
		PrepScroll->AddChild(PrepGrid);

		for (int32 Index = 0; Index < PrepPoolCapacity; ++Index)
		{
			USizeBox* CardBox = CreateTreeWidget<USizeBox>(Tree, FString::Printf(TEXT("PrepCard_%d"), Index));
			CardBox->SetWidthOverride(534.0f);
			CardBox->SetHeightOverride(148.0f);
			UUniformGridSlot* GridSlot = PrepGrid->AddChildToUniformGrid(CardBox, Index / 2, Index % 2);
			GridSlot->SetHorizontalAlignment(HAlign_Fill);
			GridSlot->SetVerticalAlignment(VAlign_Fill);

			UCanvasPanel* CardCanvas = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("PrepCardCanvas_%d"), Index));
			CardBox->AddChild(CardCanvas);

			MakeTexturedImage(Tree, CardCanvas, FString::Printf(TEXT("Img_PrepBg_%d"), Index), TEXT("ui_scroll_panel_light"),
				Vec2(0.0f, 0.0f), Vec2(534.0f, 148.0f), 0, ESlateBrushDrawType::Box, FMargin(16.0f / 256.0f));
			MakeTexturedImage(Tree, CardCanvas, FString::Printf(TEXT("Frame_PrepArt_%d"), Index), TEXT("ui_circle_frame_qinglu"),
				Vec2(20.0f, 26.0f), Vec2(96.0f, 96.0f), 1);
			MakeTexturedImage(Tree, CardCanvas, FString::Printf(TEXT("Img_PrepArt_%d"), Index), TEXT("ui_ico_home"),
				Vec2(28.0f, 34.0f), Vec2(80.0f, 80.0f), 2);
			MakeText(Tree, CardCanvas, FString::Printf(TEXT("Txt_PrepName_%d"), Index), TEXT("条目"), 18, ColorInk,
				Vec2(134.0f, 24.0f), Vec2(300.0f, 38.0f), 2);
			MakeText(Tree, CardCanvas, FString::Printf(TEXT("Txt_PrepSub_%d"), Index), TEXT("属性"), 13, ColorInkMid,
				Vec2(134.0f, 68.0f), Vec2(376.0f, 62.0f), 2, ETextJustify::Left, true);

			UCanvasPanel* EqBadge = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("Seal_PrepEq_%d"), Index));
			AddToCanvas(CardCanvas, EqBadge, Vec2(436.0f, 14.0f), Vec2(82.0f, 32.0f), 3);
			MakeFlatImage(Tree, EqBadge, FString::Printf(TEXT("Bg_PrepEq_%d"), Index), ColorQingluFill, Vec2(0.0f, 0.0f), Vec2(82.0f, 32.0f), 0);
			MakeText(Tree, EqBadge, FString::Printf(TEXT("Txt_PrepEq_%d"), Index), TEXT("已出战"), 11, ColorQingluDeep,
				Vec2(0.0f, 4.0f), Vec2(82.0f, 24.0f), 1, ETextJustify::Center);
			EqBadge->SetVisibility(ESlateVisibility::Collapsed);

			MakeOverlayButton(Tree, CardCanvas, FString::Printf(TEXT("Btn_PrepCard_%d"), Index), Vec2(0.0f, 0.0f), Vec2(534.0f, 148.0f), 6);
		}
	}

	//构造第4页: 千里山海图谱
	void BuildMainCodexPage(UWidgetTree* Tree, UCanvasPanel* Root)
	{
		UCanvasPanel* PageCodex = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Page_Codex"));
		AddToCanvas(Root, PageCodex, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 12);
		PageCodex->SetVisibility(ESlateVisibility::Collapsed);

		//左侧图鉴册页网格
		UCanvasPanel* CodexLeft = MakeScrollMountPanel(Tree, PageCodex, TEXT("Panel_CodexLeft"),
			TEXT("ui_scroll_panel_light"), Vec2(235.0f, 155.0f), Vec2(1386.0f, 1235.0f), 2, true);
		MakeFlatImage(Tree, CodexLeft, TEXT("Img_CodexTabLine"), ColorDivider, Vec2(42.0f, 108.0f), Vec2(1302.0f, 2.0f), 2);

		MakeButton(Tree, CodexLeft, TEXT("Btn_CodexTab_pets"), TEXT("灵宠画谱"), Vec2(42.0f, 36.0f), Vec2(198.0f, 58.0f), 3, SkinGhostLight, 18);
		MakeButton(Tree, CodexLeft, TEXT("Btn_CodexTab_occultisms"), TEXT("精怪志异"), Vec2(256.0f, 36.0f), Vec2(198.0f, 58.0f), 3, SkinGhostLight, 18);
		MakeButton(Tree, CodexLeft, TEXT("Btn_CodexTab_skills"), TEXT("技能墨卷"), Vec2(470.0f, 36.0f), Vec2(198.0f, 58.0f), 3, SkinGhostLight, 18);
		MakeText(Tree, CodexLeft, TEXT("Txt_CodexCountHint"), TEXT("直读DT_Monster / DT_Skill配置表"), 14, ColorInkDim,
			Vec2(820.0f, 50.0f), Vec2(520.0f, 34.0f), 2, ETextJustify::Right);

		//未实装收集解锁进度条: Collapsed
		UCanvasPanel* CodexProgress = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_CodexProgress"));
		AddToCanvas(CodexLeft, CodexProgress, Vec2(960.0f, 34.0f), Vec2(380.0f, 64.0f), 3);
		MakeText(Tree, CodexProgress, TEXT("Txt_CodexProg"), TEXT("收录 0/0"), FontSizeMicro, ColorQinglu, Vec2(0.0f, 0.0f), Vec2(380.0f, 24.0f), 1, ETextJustify::Right);
		MakeBrushProgressBar(Tree, CodexProgress, TEXT("PB_CodexProg"), TEXT("ui_hp_fill_ally"), TEXT("ui_hp_track"), Vec2(40.0f, 34.0f), Vec2(340.0f, 12.0f), 1, 0.0f);
		CodexProgress->SetVisibility(ESlateVisibility::Collapsed);

		UScrollBox* CodexScroll = CreateTreeWidget<UScrollBox>(Tree, TEXT("Scroll_CodexGrid"));
		AddToCanvas(CodexLeft, CodexScroll, Vec2(42.0f, 130.0f), Vec2(1302.0f, 1060.0f), 3);
		UUniformGridPanel* CodexGrid = CreateTreeWidget<UUniformGridPanel>(Tree, TEXT("Grid_CodexGrid"));
		CodexGrid->SetSlotPadding(FMargin(10.0f, 10.0f));
		CodexScroll->AddChild(CodexGrid);

		for (int32 Index = 0; Index < CodexPoolCapacity; ++Index)
		{
			USizeBox* CardBox = CreateTreeWidget<USizeBox>(Tree, FString::Printf(TEXT("CodexCard_%d"), Index));
			CardBox->SetWidthOverride(300.0f);
			CardBox->SetHeightOverride(288.0f);
			UUniformGridSlot* GridSlot = CodexGrid->AddChildToUniformGrid(CardBox, Index / 4, Index % 4);
			GridSlot->SetHorizontalAlignment(HAlign_Fill);
			GridSlot->SetVerticalAlignment(VAlign_Fill);

			UCanvasPanel* CardCanvas = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("CodexCardCanvas_%d"), Index));
			CardBox->AddChild(CardCanvas);

			MakeTexturedImage(Tree, CardCanvas, FString::Printf(TEXT("Img_CodexBg_%d"), Index), TEXT("ui_scroll_panel_light"),
				Vec2(0.0f, 0.0f), Vec2(300.0f, 288.0f), 0, ESlateBrushDrawType::Box, FMargin(16.0f / 256.0f));
			MakeTexturedImage(Tree, CardCanvas, FString::Printf(TEXT("Img_CodexArt_%d"), Index), TEXT("ui_ico_codex"),
				Vec2(32.0f, 22.0f), Vec2(236.0f, 184.0f), 1);
			MakeText(Tree, CardCanvas, FString::Printf(TEXT("Txt_CodexCardTag_%d"), Index), TEXT("灵宠"), 11, ColorQingluDeep,
				Vec2(14.0f, 14.0f), Vec2(90.0f, 26.0f), 2);
			MakeFlatImage(Tree, CardCanvas, FString::Printf(TEXT("Line_CodexName_%d"), Index), ColorDivider,
				Vec2(18.0f, 218.0f), Vec2(264.0f, 1.5f), 2);
			MakeText(Tree, CardCanvas, FString::Printf(TEXT("Txt_CodexCardName_%d"), Index), TEXT("灵兽"), 16, ColorInk,
				Vec2(14.0f, 232.0f), Vec2(272.0f, 40.0f), 2, ETextJustify::Center);

			UTextBlock* LockTag = MakeText(Tree, CardCanvas, FString::Printf(TEXT("Img_CodexLock_%d"), Index), TEXT("未解锁"), 12, ColorSeal,
				Vec2(204.0f, 14.0f), Vec2(82.0f, 26.0f), 3, ETextJustify::Right);
			LockTag->SetVisibility(ESlateVisibility::Collapsed);

			MakeOverlayButton(Tree, CardCanvas, FString::Printf(TEXT("Btn_CodexCard_%d"), Index), Vec2(0.0f, 0.0f), Vec2(300.0f, 288.0f), 6);
		}

		//右侧团扇立轴鉴赏台
		UCanvasPanel* CodexRight = MakeScrollMountPanel(Tree, PageCodex, TEXT("Panel_CodexRight"),
			TEXT("ui_scroll_panel_qinglu"), Vec2(1658.0f, 155.0f), Vec2(844.0f, 1235.0f), 2, true);

		UTextBlock* CodexBonus = MakeText(Tree, CodexRight, TEXT("Txt_CodexBonus"), TEXT("图鉴加成"), 14, ColorQingluDeep,
			Vec2(48.0f, 40.0f), Vec2(748.0f, 34.0f), 2);
		CodexBonus->SetVisibility(ESlateVisibility::Collapsed);

		MakeTexturedImage(Tree, CodexRight, TEXT("Img_CodexFanHalo"), TEXT("ui_fan_halo"),
			Vec2(162.0f, 76.0f), Vec2(520.0f, 520.0f), 1);
		MakeTexturedImage(Tree, CodexRight, TEXT("Img_CodexShowcaseArt"), TEXT("ui_ico_codex"),
			Vec2(162.0f, 76.0f), Vec2(520.0f, 520.0f), 2);
		MakeButton(Tree, CodexRight, TEXT("Btn_CodexFullArt"), TEXT("清赏全身"),
			Vec2(618.0f, 566.0f), Vec2(176.0f, 54.0f), 4, SkinGhostLight, FontSizeCaption);

		UCanvasPanel* CodexInfo = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_CodexInfo"));
		AddToCanvas(CodexRight, CodexInfo, Vec2(48.0f, 650.0f), Vec2(748.0f, 540.0f), 3);
		MakeText(Tree, CodexInfo, TEXT("Txt_CodexTitle"), TEXT("灵狐"), 34, ColorInk,
			Vec2(0.0f, 0.0f), Vec2(500.0f, 62.0f), 2);
		MakeText(Tree, CodexInfo, TEXT("Txt_CodexTag"), TEXT("pets #111001"), 15, ColorQinglu,
			Vec2(480.0f, 18.0f), Vec2(268.0f, 36.0f), 2, ETextJustify::Right);
		MakeFlatImage(Tree, CodexInfo, TEXT("Img_CodexInfoLine"), ColorDivider, Vec2(0.0f, 72.0f), Vec2(748.0f, 2.0f), 1);

		MakeText(Tree, CodexInfo, TEXT("Txt_CodexLore"), TEXT("源自项目DT_Monster实时配置记录"), 16, ColorInkMid,
			Vec2(0.0f, 96.0f), Vec2(748.0f, 140.0f), 2, ETextJustify::Left, true);

		MakeTexturedImage(Tree, CodexInfo, TEXT("Bg_CodexStatBox"), TEXT("ui_silk_veil_card"),
			Vec2(0.0f, 256.0f), Vec2(748.0f, 240.0f), 1, ESlateBrushDrawType::Box, FMargin(16.0f / 256.0f));
		MakeText(Tree, CodexInfo, TEXT("Txt_CodexSkillTitle"), TEXT("配置数值"), 18, ColorQingluDeep,
			Vec2(26.0f, 278.0f), Vec2(696.0f, 40.0f), 2);
		MakeText(Tree, CodexInfo, TEXT("Txt_CodexSkillDesc"), TEXT("--"), 15, ColorInkMid,
			Vec2(26.0f, 330.0f), Vec2(696.0f, 150.0f), 2, ETextJustify::Left, true);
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
	//WBP_MainShell: 枯墨留白.千里江山主界面(洞府 + 仙途 + 演武布阵 + 山海图鉴)
	//=====================================================================================
	bool BuildMainShell(UWidgetTree* Tree)
	{
		UCanvasPanel* Root = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("RootCanvas"));
		Tree->RootWidget = Root;

		BuildMainChrome(Tree, Root);
		BuildMainHomePage(Tree, Root);
		BuildMainLoadoutPage(Tree, Root);
		BuildMainBattlePrepPage(Tree, Root);
		BuildMainCodexPage(Tree, Root);

		const TArray<FString> RequiredNames = {
			TEXT("RootCanvas"), TEXT("BambooRail"), TEXT("Btn_Nav_home"), TEXT("Btn_Nav_loadout"),
			TEXT("Btn_Nav_battle"), TEXT("Btn_Nav_codex"), TEXT("Txt_HdrTitle"), TEXT("Txt_HdrChop"),
			TEXT("Panel_GlobalRes"), TEXT("Page_Home"), TEXT("Page_Loadout"), TEXT("Page_BattlePrep"),
			TEXT("Page_Codex"), TEXT("Btn_HomeGoBattle"), TEXT("Btn_EnterCombat"), TEXT("Scroll_PrepPool"),
			TEXT("Scroll_CodexGrid"), TEXT("Btn_CodexFullArt")
		};
		return VerifyWidgetNames(Tree, TEXT("MainShell"), RequiredNames) == 0;
	}

	//=====================================================================================
	//WBP_BattleHUD: 枯墨留白.千里江山实战水墨演武界面(兼容原WBP_BattleHUD全部命名并新增序轴与缓降血条)
	//=====================================================================================
	bool BuildBattleHUD(UWidgetTree* Tree)
	{
		UCanvasPanel* Root = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("RootCanvas"));
		Tree->RootWidget = Root;

		//水墨长卷演武背景与地面光环
		MakeTexturedImage(Tree, Root, TEXT("Img_BattleBg"), TEXT("ui_bg_qianli"),
			Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);
		MakeTexturedImage(Tree, Root, TEXT("Img_ArenaGround"), TEXT("ui_arena_ground"),
			Vec2(270.0f, 960.0f), Vec2(1980.0f, 290.0f), 2);

		const float HeaderTop = 44.0f;
		const float SideCardWidth = 760.0f;
		const float SideCardHeight = 174.0f;

		//左上: 我方宣卷血条卡(底层缓降冷金残影 + 顶层石青枯墨血条)
		UCanvasPanel* AllyPanel = MakeScrollMountPanel(Tree, Root, TEXT("Panel_Ally"),
			TEXT("ui_silk_veil_card"), Vec2(SafeMargin, HeaderTop), Vec2(SideCardWidth, SideCardHeight), 22, false);
		MakeTexturedImage(Tree, AllyPanel, TEXT("Img_HeroFrame"), TEXT("ui_circle_frame_qinglu"),
			Vec2(22.0f, 36.0f), Vec2(102.0f, 102.0f), 2);
		MakeTexturedImage(Tree, AllyPanel, TEXT("Img_HeroAvatar"), TEXT("ui_ico_home"),
			Vec2(30.0f, 44.0f), Vec2(86.0f, 86.0f), 3);

		MakeText(Tree, AllyPanel, TEXT("Txt_HeroName"), TEXT("无名剑修"), 22, ColorInk,
			Vec2(142.0f, 24.0f), Vec2(250.0f, 40.0f), 2);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroHp"), TEXT("12,000 / 12,000"), 16, ColorQingluDeep,
			Vec2(392.0f, 30.0f), Vec2(246.0f, 34.0f), 2, ETextJustify::Right);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroTag"), TEXT("攻 2,400 . 防 860 . 速 320"), 12, ColorInkDim,
			Vec2(142.0f, 70.0f), Vec2(410.0f, 28.0f), 2);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroPct"), TEXT("100%"), 12, ColorQinglu,
			Vec2(548.0f, 70.0f), Vec2(90.0f, 28.0f), 2, ETextJustify::Right);

		MakeBrushProgressBar(Tree, AllyPanel, TEXT("PB_HeroTrail"), TEXT("ui_hp_trail"), TEXT("ui_hp_track"),
			Vec2(142.0f, 114.0f), Vec2(496.0f, 24.0f), 2, 1.0f, EProgressBarFillType::LeftToRight);
		MakeBrushProgressBar(Tree, AllyPanel, TEXT("PB_Hero"), TEXT("ui_hp_fill_ally"), FString(),
			Vec2(142.0f, 114.0f), Vec2(496.0f, 24.0f), 3, 1.0f, EProgressBarFillType::LeftToRight);

		UCanvasPanel* AllyPetBadge = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_AllyPetBadge"));
		AddToCanvas(AllyPanel, AllyPetBadge, Vec2(650.0f, 24.0f), Vec2(98.0f, 126.0f), 3);
		MakeFlatImage(Tree, AllyPetBadge, TEXT("Img_AllyPetSep"), ColorDivider, Vec2(0.0f, 12.0f), Vec2(2.0f, 102.0f), 0);
		MakeTexturedImage(Tree, AllyPetBadge, TEXT("Img_HeroPetFrame"), TEXT("ui_circle_frame_qinglu"),
			Vec2(16.0f, 12.0f), Vec2(72.0f, 72.0f), 1);
		MakeTexturedImage(Tree, AllyPetBadge, TEXT("Img_HeroPetAvatar"), TEXT("ui_ico_home"),
			Vec2(22.0f, 18.0f), Vec2(60.0f, 60.0f), 2);
		MakeText(Tree, AllyPetBadge, TEXT("Txt_HeroPetName"), TEXT("灵狐"), 11, ColorInkMid,
			Vec2(4.0f, 92.0f), Vec2(92.0f, 24.0f), 2, ETextJustify::Center);

		//顶中: 流觞曲水行动序轴
		const float CenterLeft = 852.0f;
		const float CenterWidth = 856.0f;
		UCanvasPanel* QueuePanel = MakeScrollMountPanel(Tree, Root, TEXT("RoundPill"),
			TEXT("ui_silk_veil_card"), Vec2(CenterLeft, HeaderTop), Vec2(CenterWidth, SideCardHeight), 22, false);
		MakeText(Tree, QueuePanel, TEXT("Txt_RoundLabel"), TEXT("流觞曲水行动序轴 (路程 10,000)"), 13, ColorInkDim,
			Vec2(26.0f, 18.0f), Vec2(410.0f, 30.0f), 2);
		MakeText(Tree, QueuePanel, TEXT("Txt_Round"), TEXT("01"), 24, ColorSeal,
			Vec2(444.0f, 12.0f), Vec2(64.0f, 40.0f), 2, ETextJustify::Right);
		MakeText(Tree, QueuePanel, TEXT("Txt_RoundCap"), TEXT("/ 30"), 16, ColorInk,
			Vec2(514.0f, 20.0f), Vec2(78.0f, 34.0f), 2);
		MakeText(Tree, QueuePanel, TEXT("Txt_StatusNow"), TEXT("蓄势待发"), 15, ColorQinglu,
			Vec2(600.0f, 18.0f), Vec2(230.0f, 34.0f), 2, ETextJustify::Right);

		MakeTexturedImage(Tree, QueuePanel, TEXT("Img_ActionRiver"), TEXT("ui_action_river"),
			Vec2(40.0f, 88.0f), Vec2(740.0f, 56.0f), 1);
		MakeText(Tree, QueuePanel, TEXT("Txt_TriggerMark"), TEXT("出手▲"), 11, ColorSeal,
			Vec2(764.0f, 126.0f), Vec2(76.0f, 24.0f), 2, ETextJustify::Right);

		UCanvasPanel* QAlly = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_Ally"));
		AddToCanvas(QueuePanel, QAlly, Vec2(720.0f, 70.0f), Vec2(68.0f, 68.0f), 6);
		MakeTexturedImage(Tree, QAlly, TEXT("Img_QAllyFrame"), TEXT("ui_circle_frame_qinglu"), Vec2(0.0f, 0.0f), Vec2(68.0f, 68.0f), 0);
		MakeTexturedImage(Tree, QAlly, TEXT("Img_QAllyAvatar"), TEXT("ui_ico_home"), Vec2(6.0f, 6.0f), Vec2(56.0f, 56.0f), 1);

		UCanvasPanel* QFoe = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_Foe"));
		AddToCanvas(QueuePanel, QFoe, Vec2(260.0f, 70.0f), Vec2(68.0f, 68.0f), 5);
		MakeTexturedImage(Tree, QFoe, TEXT("Img_QFoeFrame"), TEXT("ui_circle_frame_seal"), Vec2(0.0f, 0.0f), Vec2(68.0f, 68.0f), 0);
		MakeTexturedImage(Tree, QFoe, TEXT("Img_QFoeAvatar"), TEXT("ui_ico_battle"), Vec2(6.0f, 6.0f), Vec2(56.0f, 56.0f), 1);

		UCanvasPanel* QAllyPet = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_AllyPet"));
		AddToCanvas(QueuePanel, QAllyPet, Vec2(0.0f, 70.0f), Vec2(56.0f, 56.0f), 4);
		QAllyPet->SetVisibility(ESlateVisibility::Collapsed);
		UCanvasPanel* QFoePet = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_FoePet"));
		AddToCanvas(QueuePanel, QFoePet, Vec2(0.0f, 70.0f), Vec2(56.0f, 56.0f), 4);
		QFoePet->SetVisibility(ESlateVisibility::Collapsed);

		//右上: 敌方淡朱砂晕染宣卷血条卡
		const float FoeLeft = CanvasWidth - SafeMargin - SideCardWidth;
		UCanvasPanel* FoePanel = MakeScrollMountPanel(Tree, Root, TEXT("Panel_Foe"),
			TEXT("ui_scroll_panel_cinnabar"), Vec2(FoeLeft, HeaderTop), Vec2(SideCardWidth, SideCardHeight), 22, false);
		MakeTexturedImage(Tree, FoePanel, TEXT("Img_FoeFrame"), TEXT("ui_circle_frame_seal"),
			Vec2(SideCardWidth - 124.0f, 36.0f), Vec2(102.0f, 102.0f), 2);
		MakeTexturedImage(Tree, FoePanel, TEXT("Img_FoeAvatar"), TEXT("ui_ico_battle"),
			Vec2(SideCardWidth - 116.0f, 44.0f), Vec2(86.0f, 86.0f), 3);

		MakeText(Tree, FoePanel, TEXT("Txt_FoeHp"), TEXT("11,200 / 11,200"), 16, ColorSeal,
			Vec2(122.0f, 30.0f), Vec2(246.0f, 34.0f), 2);
		MakeText(Tree, FoePanel, TEXT("Txt_FoeName"), TEXT("大孔雀明王"), 22, ColorInk,
			Vec2(368.0f, 24.0f), Vec2(250.0f, 40.0f), 2, ETextJustify::Right);
		MakeText(Tree, FoePanel, TEXT("Txt_FoePct"), TEXT("100%"), 12, ColorSeal,
			Vec2(122.0f, 70.0f), Vec2(90.0f, 28.0f), 2);
		MakeText(Tree, FoePanel, TEXT("Txt_FoeTag"), TEXT("攻 1,980 . 防 1,120 . 速 210"), 12, ColorInkDim,
			Vec2(208.0f, 70.0f), Vec2(410.0f, 28.0f), 2, ETextJustify::Right);

		MakeBrushProgressBar(Tree, FoePanel, TEXT("PB_FoeTrail"), TEXT("ui_hp_trail_foe"), TEXT("ui_hp_track"),
			Vec2(122.0f, 114.0f), Vec2(496.0f, 24.0f), 2, 1.0f, EProgressBarFillType::RightToLeft);
		MakeBrushProgressBar(Tree, FoePanel, TEXT("PB_Foe"), TEXT("ui_hp_fill_foe"), FString(),
			Vec2(122.0f, 114.0f), Vec2(496.0f, 24.0f), 3, 1.0f, EProgressBarFillType::RightToLeft);

		UCanvasPanel* FoePetBadge = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_FoePetBadge"));
		AddToCanvas(FoePanel, FoePetBadge, Vec2(12.0f, 24.0f), Vec2(98.0f, 126.0f), 3);
		FoePetBadge->SetVisibility(ESlateVisibility::Collapsed);

		//中央演武舞台: 奥义横幅 + 角色立绘 + 剑气斩击 + 伤害飘字
		UCanvasPanel* StagePanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_CombatStage"));
		AddToCanvas(Root, StagePanel, Vec2(180.0f, 256.0f), Vec2(2200.0f, 980.0f), 12);

		UCanvasPanel* BannerPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_SkillBanner"));
		AddToCanvas(StagePanel, BannerPanel, Vec2(410.0f, 24.0f), Vec2(1380.0f, 96.0f), 20);
		MakeTexturedImage(Tree, BannerPanel, TEXT("Img_SkillBannerBg"), TEXT("ui_skill_banner"),
			Vec2(0.0f, 0.0f), Vec2(1380.0f, 96.0f), 0);
		MakeText(Tree, BannerPanel, TEXT("Txt_SkillBanner"), TEXT("[ 蓄势待发 ]"), 30, ColorInk,
			Vec2(120.0f, 20.0f), Vec2(1140.0f, 56.0f), 1, ETextJustify::Center);

		MakeTexturedImage(Tree, StagePanel, TEXT("Img_StageAllyPet"), TEXT("ui_circle_frame_qinglu"),
			Vec2(150.0f, 600.0f), Vec2(228.0f, 228.0f), 4);
		MakeTexturedImage(Tree, StagePanel, TEXT("Img_StageHero"), TEXT("ui_circle_frame_qinglu"),
			Vec2(410.0f, 440.0f), Vec2(380.0f, 380.0f), 5);
		UImage* AllyOcc = MakeTexturedImage(Tree, StagePanel, TEXT("Img_StageAllyOcc"), TEXT("ui_circle_frame_qinglu"),
			Vec2(40.0f, 500.0f), Vec2(200.0f, 200.0f), 3);
		AllyOcc->SetVisibility(ESlateVisibility::Collapsed);

		UImage* StageFoe = MakeTexturedImage(Tree, StagePanel, TEXT("Img_StageFoe"), TEXT("ui_circle_frame_seal"),
			Vec2(1340.0f, 320.0f), Vec2(500.0f, 500.0f), 5);
		StageFoe->SetRenderScale(Vec2(-1.0f, 1.0f));
		UImage* StageFoePet = MakeTexturedImage(Tree, StagePanel, TEXT("Img_StageFoePet"), TEXT("ui_circle_frame_seal"),
			Vec2(1880.0f, 580.0f), Vec2(160.0f, 160.0f), 4);
		StageFoePet->SetVisibility(ESlateVisibility::Collapsed);

		UImage* SlashImg = MakeTexturedImage(Tree, StagePanel, TEXT("Img_SlashVfx"), TEXT("ui_slash_vfx"),
			Vec2(1340.0f, 340.0f), Vec2(460.0f, 270.0f), 25);
		SlashImg->SetVisibility(ESlateVisibility::Collapsed);

		UTextBlock* DmgText = MakeText(Tree, StagePanel, TEXT("Txt_Damage"), FString(), 48, ColorSeal,
			Vec2(1260.0f, 240.0f), Vec2(620.0f, 84.0f), 28, ETextJustify::Center);
		DmgText->SetVisibility(ESlateVisibility::Collapsed);

		//左下控制按钮群(直接放在画布左下角, 通透无多余白框)
		const float DockTop = CanvasHeight - 124.0f;
		MakeButton(Tree, Root, TEXT("Btn_Start"), TEXT("挥剑开战"), Vec2(SafeMargin, DockTop), Vec2(226.0f, 74.0f), 24, SkinSealLight, 19);
		MakeButton(Tree, Root, TEXT("Btn_Pause"), TEXT("暂停"), Vec2(SafeMargin + 244.0f, DockTop), Vec2(150.0f, 74.0f), 24, SkinGhostLight, 17);
		MakeButton(Tree, Root, TEXT("Btn_Sp2"), TEXT("倍速 ×1"), Vec2(SafeMargin + 412.0f, DockTop), Vec2(174.0f, 74.0f), 24, SkinGhostLight, 17);
		MakeButton(Tree, Root, TEXT("Btn_End"), TEXT("收剑"), Vec2(SafeMargin + 604.0f, DockTop), Vec2(150.0f, 74.0f), 24, SkinDangerLight, 17);
		MakeButton(Tree, Root, TEXT("Btn_BackToPrep"), TEXT("重调阵法"), Vec2(SafeMargin + 772.0f, DockTop), Vec2(214.0f, 74.0f), 24, SkinGoldLight, 17);

		//右下笔录战报开关与可折叠立轴面板
		MakeButton(Tree, Root, TEXT("Btn_LogToggle"), TEXT("笔录战报 ▲"),
			Vec2(CanvasWidth - SafeMargin - 216.0f, DockTop), Vec2(216.0f, 74.0f), 24, SkinGhostLight, 17);

		UCanvasPanel* LogContainer = MakeScrollMountPanel(Tree, Root, TEXT("LogPanel"),
			TEXT("ui_scroll_panel_light"), Vec2(CanvasWidth - SafeMargin - 680.0f, DockTop - 446.0f), Vec2(680.0f, 412.0f), 28, true);
		LogContainer->SetVisibility(ESlateVisibility::Collapsed);
		MakeFlatImage(Tree, LogContainer, TEXT("Seal_LogHdr"), ColorSealBg, Vec2(32.0f, 28.0f), Vec2(66.0f, 32.0f), 2);
		MakeText(Tree, LogContainer, TEXT("Txt_LogSeal"), TEXT("笔录"), 12, ColorSeal, Vec2(32.0f, 32.0f), Vec2(66.0f, 26.0f), 3, ETextJustify::Center);
		MakeText(Tree, LogContainer, TEXT("Txt_LogTitle"), TEXT("演武交锋实录"), 19, ColorInk, Vec2(110.0f, 24.0f), Vec2(320.0f, 40.0f), 2);
		MakeText(Tree, LogContainer, TEXT("Txt_LogEmpty"), TEXT("点击「挥剑开战」以真实GAS战斗序列回放"), 14, ColorInkDim, Vec2(32.0f, 84.0f), Vec2(616.0f, 36.0f), 2);
		for (int32 LineIndex = 0; LineIndex < BattleLogLineCount; ++LineIndex)
		{
			MakeText(Tree, LogContainer, FString::Printf(TEXT("Txt_Log_%d"), LineIndex), FString(), 14, ColorInkMid,
				Vec2(32.0f, 82.0f + LineIndex * 38.0f), Vec2(616.0f, 34.0f), 3);
		}

		//居中水墨立轴结算弹窗
		UCanvasPanel* ResultOverlay = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("ResultOverlay"));
		AddToCanvas(Root, ResultOverlay, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 48);
		ResultOverlay->SetVisibility(ESlateVisibility::Collapsed);

		MakeFlatImage(Tree, ResultOverlay, TEXT("ResultMask"), ColorScrimMask, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);
		const float CardW = 740.0f;
		const float CardH = 470.0f;
		const float CardX = (CanvasWidth - CardW) * 0.5f;
		const float CardY = (CanvasHeight - CardH) * 0.5f;
		UCanvasPanel* ResultCard = MakeScrollMountPanel(Tree, ResultOverlay, TEXT("ResultCard"),
			TEXT("ui_scroll_panel_light"), Vec2(CardX, CardY), Vec2(CardW, CardH), 2, true);
		MakeTexturedImage(Tree, ResultCard, TEXT("ResultBadgeBg"), TEXT("ui_seal_frame"),
			Vec2((CardW - 104.0f) * 0.5f, 42.0f), Vec2(104.0f, 104.0f), 2);
		MakeText(Tree, ResultCard, TEXT("Txt_ResultBadge"), TEXT("大捷"), 28, ColorSeal,
			Vec2((CardW - 104.0f) * 0.5f, 66.0f), Vec2(104.0f, 54.0f), 3, ETextJustify::Center);
		MakeText(Tree, ResultCard, TEXT("Txt_ResultTitle"), TEXT("斩妖除魔 . 大获全胜"), 34, ColorInk,
			Vec2(40.0f, 170.0f), Vec2(CardW - 80.0f, 64.0f), 3, ETextJustify::Center);
		MakeText(Tree, ResultCard, TEXT("Txt_ResultDetail"), TEXT("第 01 / 30 回合"), 17, ColorInkMid,
			Vec2(40.0f, 250.0f), Vec2(CardW - 80.0f, 40.0f), 3, ETextJustify::Center);
		MakeButton(Tree, ResultCard, TEXT("Btn_Rematch"), TEXT("再战一场"),
			Vec2(142.0f, 340.0f), Vec2(236.0f, 70.0f), 4, SkinSealLight, 18);
		MakeButton(Tree, ResultCard, TEXT("Btn_ResultClose"), TEXT("收卷"),
			Vec2(414.0f, 340.0f), Vec2(184.0f, 70.0f), 4, SkinGhostLight, 18);

		const TArray<FString> RequiredNames = {
			TEXT("RootCanvas"), TEXT("Panel_Ally"), TEXT("Txt_HeroName"), TEXT("Txt_HeroTag"),
			TEXT("Txt_HeroHp"), TEXT("Txt_HeroPct"), TEXT("PB_Hero"), TEXT("PB_HeroTrail"),
			TEXT("RoundPill"), TEXT("Txt_Round"), TEXT("Txt_RoundCap"), TEXT("Txt_StatusNow"),
			TEXT("Panel_Q_Ally"), TEXT("Panel_Q_Foe"), TEXT("Panel_Foe"), TEXT("Txt_FoeName"),
			TEXT("Txt_FoeTag"), TEXT("Txt_FoeHp"), TEXT("Txt_FoePct"), TEXT("PB_Foe"), TEXT("PB_FoeTrail"),
			TEXT("Panel_SkillBanner"), TEXT("Txt_SkillBanner"), TEXT("Img_StageHero"), TEXT("Img_StageFoe"),
			TEXT("Txt_Damage"), TEXT("Btn_Start"), TEXT("Btn_Pause"), TEXT("Btn_Sp2"), TEXT("Btn_End"),
			TEXT("Btn_BackToPrep"), TEXT("Btn_LogToggle"), TEXT("LogPanel"), TEXT("Txt_Log_0"),
			TEXT("ResultOverlay"), TEXT("Txt_ResultBadge"), TEXT("Txt_ResultTitle"), TEXT("Txt_ResultDetail"),
			TEXT("Btn_Rematch"), TEXT("Btn_ResultClose")
		};
		return VerifyWidgetNames(Tree, TEXT("BattleHUD"), RequiredNames) == 0;
	}

	//=====================================================================================
	//WBP_GM: 千里江山浅色卷轴版GM调试抽屉(保留指令入口, 未实装分页隐藏)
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
			//未实装阵容/进度GM页按钮保持Collapsed, 所有功能收敛至Page0命令台
			if (PageIndex > 0)
			{
				TabBtn->SetVisibility(ESlateVisibility::Collapsed);
			}
		}

		//页0: 命令台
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
