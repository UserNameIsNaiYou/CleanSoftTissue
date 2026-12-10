//无头烤UI命令：按2560x1440（16:9）与青岚Bento圆角视觉规范烤制WBP_MainShell, WBP_BattleHUD与WBP_GM
#include "Z_Editor/CleanSoftTissueBakeUICommandlet.h"

#if WITH_EDITOR

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AutomatedAssetImportData.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/UI/CleanSoftTissueUIStyle.h"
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
	using namespace CleanSoftTissueUIStyle;

	constexpr int32 BattleLogLineCount = 8;
	constexpr int32 PrepPoolCapacity = 84;
	constexpr int32 OccChipCapacity = 54;
	constexpr float TintInset = 2.0f;

	FVector2D Vec2(float X, float Y)
	{
		return FVector2D(X, Y);
	}

	template <typename WidgetType, typename NameType>
	WidgetType* CreateTreeWidget(UWidgetTree* WidgetTree, NameType&& WidgetName)
	{
		return NewObject<WidgetType>(WidgetTree, FName(Forward<NameType>(WidgetName)));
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

	//从Content/Sound/SFX批量导入分层战斗音效到/Game/Sound/SFX
	bool ImportAllSfx()
	{
		const FString SourceDirectory = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Sound/SFX"));
		TArray<FString> WaveFiles;
		IFileManager::Get().FindFiles(WaveFiles, *(SourceDirectory / TEXT("*.wav")), true, false);
		if (WaveFiles.Num() == 0)
		{
			print(UI, Warning, TEXT("UCleanSoftTissueBakeUICommandlet::ImportAllSfx no wav files in %s"), *SourceDirectory);
			return true;
		}
		TArray<FString> FullFilenames;
		for (const FString& FileName : WaveFiles)
		{
			FullFilenames.Add(SourceDirectory / FileName);
		}
		UAutomatedAssetImportData* ImportData = NewObject<UAutomatedAssetImportData>();
		ImportData->bReplaceExisting = true;
		ImportData->bSkipReadOnly = false;
		ImportData->DestinationPath = TEXT("/Game/Sound/SFX");
		ImportData->Filenames = FullFilenames;
		FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"));
		AssetToolsModule.Get().ImportAssetsAutomated(ImportData);
		print(UI, Display, TEXT("UCleanSoftTissueBakeUICommandlet::ImportAllSfx imported count=%d"), WaveFiles.Num());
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

	UImage* MakeBrushImage(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name, const FSlateBrush& Brush,
		FVector2D Position, FVector2D Size, int32 ZOrder)
	{
		UImage* ImageWidget = CreateTreeWidget<UImage>(Tree, Name);
		ImageWidget->SetBrush(Brush);
		ImageWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		AddToCanvas(Canvas, ImageWidget, Position, Size, ZOrder);
		return ImageWidget;
	}

	//纯色矩形底面
	UImage* MakeFlatImage(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FLinearColor& Color, FVector2D Position, FVector2D Size, int32 ZOrder)
	{
		return MakeBrushImage(Tree, Canvas, Name, MakeRoundedBrush(Color, 0.0f), Position, Size, ZOrder);
	}

	//白卡底面
	UImage* MakeCardSurface(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		FVector2D Position, FVector2D Size, int32 ZOrder)
	{
		return MakeBrushImage(Tree, Canvas, Name, MakeCardBrush(), Position, Size, ZOrder);
	}

	//圆角底面
	UImage* MakeOutlinedSurface(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FLinearColor& FillColor, const FLinearColor& OutlineColor, float OutlineWidth, float Radius,
		FVector2D Position, FVector2D Size, int32 ZOrder)
	{
		return MakeBrushImage(Tree, Canvas, Name, MakeRoundedBrush(FillColor, Radius, OutlineColor, OutlineWidth), Position, Size, ZOrder);
	}

	//胶囊底面
	UImage* MakePillSurface(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FLinearColor& FillColor, FVector2D Position, FVector2D Size, int32 ZOrder,
		const FLinearColor& OutlineColor = Transparent, float OutlineWidth = 0.0f)
	{
		return MakeBrushImage(Tree, Canvas, Name, MakePillBrush(FillColor, Size.Y, OutlineColor, OutlineWidth), Position, Size, ZOrder);
	}

	//圆形底面
	UImage* MakeCircleSurface(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name, float Diameter,
		const FLinearColor& FillColor, FVector2D Position, int32 ZOrder,
		const FLinearColor& OutlineColor = Transparent, float OutlineWidth = 0.0f)
	{
		return MakeBrushImage(Tree, Canvas, Name, MakeCircleBrush(Diameter, FillColor, OutlineColor, OutlineWidth),
			Position, Vec2(Diameter, Diameter), ZOrder);
	}

	//胶囊标签：Bg_前缀底面加Txt_前缀居中文字
	UTextBlock* MakePillLabel(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& NamePrefix,
		const FString& LabelText, FVector2D Position, FVector2D Size, int32 ZOrder,
		const FLinearColor& FillColor, const FLinearColor& TextColor, int32 FontSize = FontSizeMicro,
		const FLinearColor& OutlineColor = Transparent, float OutlineWidth = 0.0f)
	{
		MakePillSurface(Tree, Canvas, TEXT("Bg_") + NamePrefix, FillColor, Position, Size, ZOrder, OutlineColor, OutlineWidth);
		return MakeText(Tree, Canvas, TEXT("Txt_") + NamePrefix, LabelText, FontSize, TextColor,
			Vec2(Position.X, Position.Y + FMath::Max(1.0f, (Size.Y - FontSize * 1.4f) * 0.5f - 1.0f)),
			Vec2(Size.X, Size.Y), ZOrder + 1, ETextJustify::Center);
	}

	UImage* MakeTexturedImage(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FString& TextureShortName, FVector2D Position, FVector2D Size, int32 ZOrder,
		ESlateBrushDrawType::Type DrawType = ESlateBrushDrawType::Image,
		const FMargin& NineSliceMargin = FMargin(0.0f), const FLinearColor& Tint = FLinearColor::White)
	{
		return MakeBrushImage(Tree, Canvas, Name, MakeTextureBrush(TextureShortName, DrawType, NineSliceMargin, Tint), Position, Size, ZOrder);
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
		else
		{
			Style.BackgroundImage = MakePillBrush(TrackColor, Size.Y);
		}
		Style.FillImage = MakePillBrush(FillColor, Size.Y);
		Style.MarqueeImage = Style.FillImage;
		BarWidget->SetWidgetStyle(Style);
		BarWidget->SetFillColorAndOpacity(FLinearColor::White);
		BarWidget->SetBarFillType(FillType);
		BarWidget->SetPercent(InitialPercent);
		BarWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		AddToCanvas(Canvas, BarWidget, Position, Size, ZOrder);
		return BarWidget;
	}

	struct FButtonSkin
	{
		FLinearColor NormalFill;
		FLinearColor HoverFill;
		FLinearColor PressedFill;
		FLinearColor OutlineColor;
		FLinearColor TextColor;
		float OutlineWidth;
	};

	const FButtonSkin SkinGreenSolid { Green, GreenHover, GreenPress, Green, FLinearColor::White, EmphasisWidth };
	const FButtonSkin SkinVermilionSolid { Vermilion, VermilionHover, Vermilion, Vermilion, FLinearColor::White, EmphasisWidth };
	const FButtonSkin SkinPillWhite { FLinearColor::White, GreenLight, GreenLine, Line, Ink, HairlineWidth };
	const FButtonSkin SkinGreenLight { GreenLight, GreenLine, GreenLine, GreenLine, Green, HairlineWidth };
	const FButtonSkin SkinGoldLight { GoldLight, FLinearColor::White, GoldLight, Gold, GoldText, EmphasisWidth };
	const FButtonSkin SkinCardGhost { Card, CardSub, GreenLight, Line, InkMid, HairlineWidth };
	const FButtonSkin SkinDangerLight { Card, VermilionLight, VermilionLight, Vermilion, Vermilion, HairlineWidth };
	const FButtonSkin SkinTransparentCard { Transparent, GreenLight, GreenLine, Transparent, Ink, 0.0f };

	UButton* MakeButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		const FString& LabelText, FVector2D Position, FVector2D Size, int32 ZOrder,
		const FButtonSkin& Skin, int32 FontSize = FontSizeBody)
	{
		UButton* ButtonWidget = CreateTreeWidget<UButton>(Tree, Name);
		FButtonStyle Style;
		Style.Normal = MakePillBrush(Skin.NormalFill, Size.Y, Skin.OutlineColor, Skin.OutlineWidth);
		Style.Hovered = MakePillBrush(Skin.HoverFill, Size.Y, Skin.OutlineColor, Skin.OutlineWidth);
		Style.Pressed = MakePillBrush(Skin.PressedFill, Size.Y, Skin.OutlineColor, Skin.OutlineWidth);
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

	//创建圆角透明覆盖点击热区
	UButton* MakeOverlayButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Name,
		FVector2D Position, FVector2D Size, int32 ZOrder, float Radius = 0.0f)
	{
		UButton* ButtonWidget = CreateTreeWidget<UButton>(Tree, Name);
		FButtonStyle Style;
		Style.Normal = MakeRoundedBrush(Transparent, Radius);
		Style.Hovered = MakeRoundedBrush(GreenLight, Radius);
		Style.Pressed = MakeRoundedBrush(GreenLine, Radius);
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
		BoxWidget->WidgetStyle.TextStyle.ColorAndOpacity = FSlateColor(Ink);
		BoxWidget->WidgetStyle.BackgroundColor = FSlateColor(FLinearColor::White);
		BoxWidget->WidgetStyle.ForegroundColor = FSlateColor(Ink);
		BoxWidget->WidgetStyle.BackgroundImageNormal = MakePillBrush(CardSub, Size.Y, Line, HairlineWidth);
		BoxWidget->WidgetStyle.BackgroundImageHovered = MakePillBrush(CardSub, Size.Y, GreenLine, HairlineWidth);
		BoxWidget->WidgetStyle.BackgroundImageFocused = MakePillBrush(Card, Size.Y, Green, EmphasisWidth);
		BoxWidget->WidgetStyle.Padding = FMargin(16.0f, 6.0f);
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

	//***WBP_MainShell顶栏***//
	//*******************************************************************寻道挂机白模*******************************************************************//
	//前置声明：白模构建函数需要复用控件名校验
	int32 VerifyWidgetNames(UWidgetTree* Tree, const FString& AssetLabel, const TArray<FString>& RequiredNames);

	//白模坐标系为1920x1080，设计画布为2560x1440，统一按4/3放大
	constexpr float XunDaoWireScale = 4.0f / 3.0f;

	//白模块绘制方式
	enum class EXunDaoWireKind : uint8
	{
		Flat, //纯色块
		Card, //白卡带描边
		Sub, //次级卡
		Text, //文字
		Accent, //主色块
		Frame, //仅描边的空框，用于把3D战场框出来
		Hit, //透明点击热区
	};

	//单个白模块，坐标一律按白模坐标填写
	struct FXunDaoWireBlock
	{
		FString Name; //控件名
		FString Label; //显示文本
		float X = 0.0f;
		float Y = 0.0f;
		float W = 0.0f;
		float H = 0.0f;
		EXunDaoWireKind Kind = EXunDaoWireKind::Card;
		int32 FontSize = FontSizeCaption;
		FLinearColor Color = Ink;
		bool bCenter = false;
	};

	FXunDaoWireBlock WireBlock(EXunDaoWireKind Kind, const FString& Name, float X, float Y, float W, float H)
	{
		FXunDaoWireBlock Block;
		Block.Kind = Kind;
		Block.Name = Name;
		Block.X = X;
		Block.Y = Y;
		Block.W = W;
		Block.H = H;
		return Block;
	}

	FXunDaoWireBlock WireText(const FString& Name, const FString& Label, float X, float Y, float W, float H,
		int32 FontSize, const FLinearColor& Color, bool bCenter = false)
	{
		FXunDaoWireBlock Block = WireBlock(EXunDaoWireKind::Text, Name, X, Y, W, H);
		Block.Label = Label;
		Block.FontSize = FontSize;
		Block.Color = Color;
		Block.bCenter = bCenter;
		return Block;
	}

	FXunDaoWireBlock WireFlat(const FString& Name, float X, float Y, float W, float H, const FLinearColor& Color)
	{
		FXunDaoWireBlock Block = WireBlock(EXunDaoWireKind::Flat, Name, X, Y, W, H);
		Block.Color = Color;
		return Block;
	}

	//按白模坐标逐块落位，统一放大到设计画布
	void BakeXunDaoBlocks(UWidgetTree* WidgetTree, UCanvasPanel* Root, const TArray<FXunDaoWireBlock>& Blocks)
	{
		int32 ZOrder = 0;
		for (const FXunDaoWireBlock& Block : Blocks)
		{
			const FVector2D Position(Block.X * XunDaoWireScale, Block.Y * XunDaoWireScale);
			const FVector2D Size(Block.W * XunDaoWireScale, Block.H * XunDaoWireScale);
			switch (Block.Kind)
			{
			case EXunDaoWireKind::Flat:
				MakeFlatImage(WidgetTree, Root, Block.Name, Block.Color, Position, Size, ZOrder);
				break;
			case EXunDaoWireKind::Card:
				MakeCardSurface(WidgetTree, Root, Block.Name, Position, Size, ZOrder);
				break;
			case EXunDaoWireKind::Sub:
				MakeBrushImage(WidgetTree, Root, Block.Name, MakeSubCardBrush(), Position, Size, ZOrder);
				break;
			case EXunDaoWireKind::Accent:
				MakeOutlinedSurface(WidgetTree, Root, Block.Name, Block.Color, Transparent, 0.0f, SubRadius, Position, Size, ZOrder);
				break;
			case EXunDaoWireKind::Frame:
				//空框不填充，保证底层3D战场可见
				MakeOutlinedSurface(WidgetTree, Root, Block.Name, Transparent, LineStrong, HairlineWidth, SubRadius,
					Position, Size, ZOrder);
				break;
			case EXunDaoWireKind::Text:
				MakeText(WidgetTree, Root, Block.Name, Block.Label, Block.FontSize, Block.Color, Position, Size, ZOrder,
					Block.bCenter ? ETextJustify::Center : ETextJustify::Left);
				break;
			case EXunDaoWireKind::Hit:
				MakeOverlayButton(WidgetTree, Root, Block.Name, Position, Size, ZOrder, SubRadius);
				break;
			default:
				break;
			}
			++ZOrder;
		}
	}

	//六页共用的左侧导航，导航页索引从0到5
	void BakeXunDaoNavigation(UWidgetTree* WidgetTree, UCanvasPanel* Root, int32 ActiveIndex, TArray<FXunDaoWireBlock>& OutBlocks)
	{
		static const TCHAR* NavLabels[] = { TEXT("挂机"), TEXT("抽卡"), TEXT("装备"), TEXT("招式"), TEXT("秘术"), TEXT("灵宠") };
		static const TCHAR* NavNames[] = { TEXT("Btn_NavHud"), TEXT("Btn_NavGacha"), TEXT("Btn_NavEquip"),
			TEXT("Btn_NavSkill"), TEXT("Btn_NavArt"), TEXT("Btn_NavPet") };

		OutBlocks.Add(WireFlat(TEXT("Bg_Nav"), 0.0f, 0.0f, 300.0f, 1080.0f, Card));
		OutBlocks.Add(WireFlat(TEXT("Line_NavRight"), 299.0f, 0.0f, 1.0f, 1080.0f, LineStrong));
		OutBlocks.Add(WireText(TEXT("Txt_NavTitle"), TEXT("寻道挂机"), 22.0f, 28.0f, 256.0f, 44.0f, FontSizeTitle, Ink));
		OutBlocks.Add(WireFlat(TEXT("Line_NavTitle"), 22.0f, 86.0f, 256.0f, 3.0f, Ink));

		for (int32 Index = 0; Index < 6; ++Index)
		{
			const float ItemTop = 112.0f + Index * 92.0f;
			const bool bActive = Index == ActiveIndex;
			if (bActive)
			{
				OutBlocks.Add(WireFlat(FString::Printf(TEXT("Bg_NavActive_%d"), Index), 22.0f, ItemTop, 256.0f, 78.0f, GreenLight));
			}
			OutBlocks.Add(WireText(*FString::Printf(TEXT("Txt_NavNum_%d"), Index),
				*FString::Printf(TEXT("%02d"), Index + 1), 34.0f, ItemTop + 24.0f, 40.0f, 24.0f, FontSizeMicro, InkDim));
			OutBlocks.Add(WireText(*FString::Printf(TEXT("Txt_NavLabel_%d"), Index), NavLabels[Index],
				82.0f, ItemTop + 18.0f, 180.0f, 40.0f, FontSizeTitle, bActive ? Green : Ink));
			FXunDaoWireBlock Hit = WireBlock(EXunDaoWireKind::Hit, NavNames[Index], 22.0f, ItemTop, 256.0f, 78.0f);
			OutBlocks.Add(Hit);
		}

		OutBlocks.Add(WireFlat(TEXT("Line_NavFoot"), 22.0f, 1014.0f, 256.0f, 1.0f, Line));
		OutBlocks.Add(WireText(TEXT("Txt_NavIssue"), TEXT("ISSUE 01 / MVP"), 22.0f, 1024.0f, 256.0f, 22.0f, FontSizeMicro, InkDim));
	}

	//刊头、数据带与页脚，六个导航页共用
	void BakeXunDaoChrome(TArray<FXunDaoWireBlock>& OutBlocks, const TCHAR* ChapterText)
	{
		OutBlocks.Add(WireText(TEXT("Txt_HeadLeft"), TEXT("寻道挂机 · 第 01 层 · 寒潭"), 340.0f, 32.0f, 900.0f, 40.0f, FontSizeBody, Ink));
		OutBlocks.Add(WireText(TEXT("Txt_HeadRight"), ChapterText, 1780.0f, 36.0f, 100.0f, 32.0f, FontSizeMicro, InkDim, true));
		OutBlocks.Add(WireFlat(TEXT("Line_Head"), 340.0f, 78.0f, 1540.0f, 2.0f, Ink));

		static const TCHAR* BandKeys[] = { TEXT("当前层"), TEXT("最高层"), TEXT("灵光"), TEXT("产出") };
		static const TCHAR* BandValues[] = { TEXT("01"), TEXT("01"), TEXT("1,024"), TEXT("+12 / 秒") };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const float CellLeft = 340.0f + Index * 385.0f;
			if (Index > 0)
			{
				OutBlocks.Add(WireFlat(*FString::Printf(TEXT("Line_Band_%d"), Index), CellLeft, 92.0f, 1.0f, 80.0f, Line));
			}
			OutBlocks.Add(WireText(*FString::Printf(TEXT("Txt_BandKey_%d"), Index), BandKeys[Index],
				CellLeft + 18.0f, 96.0f, 340.0f, 22.0f, FontSizeMicro, InkDim));
			OutBlocks.Add(WireText(*FString::Printf(TEXT("Txt_BandValue_%d"), Index), BandValues[Index],
				CellLeft + 18.0f, 122.0f, 340.0f, 46.0f, FontSizeDisplay, Ink));
		}

		OutBlocks.Add(WireText(TEXT("Txt_FootLeft"), TEXT("寻道挂机 / MVP 白模"), 340.0f, 1034.0f, 600.0f, 22.0f, FontSizeMicro, InkDim));
		OutBlocks.Add(WireText(TEXT("Txt_FootRight"), TEXT("P.01"), 1820.0f, 1034.0f, 60.0f, 22.0f, FontSizeMicro, InkDim, true));
	}

	//挂机页：战场占位、本场侧栏、主角条与五个功能入口
	bool BuildXunDaoHud(UWidgetTree* WidgetTree)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		if (!Root)
		{
			return false;
		}
		WidgetTree->RootWidget = Root;

		TArray<FXunDaoWireBlock> Blocks;
		Blocks.Add(WireFlat(TEXT("Bg_Canvas"), 0.0f, 0.0f, 1920.0f, 1080.0f, Transparent));
		BakeXunDaoNavigation(WidgetTree, Root, 0, Blocks);
		BakeXunDaoChrome(Blocks, TEXT("CH.01 — 挂机"));

		Blocks.Add(WireText(TEXT("Txt_FigCaption"), TEXT("FIG.01 — 第 01 层 · 寒潭 · 普通层 · 敌方 3 单位"),
			340.0f, 196.0f, 1000.0f, 20.0f, FontSizeMicro, InkDim));
		Blocks.Add(WireBlock(EXunDaoWireKind::Frame, TEXT("Panel_Arena"), 340.0f, 220.0f, 1000.0f, 520.0f));
		Blocks.Add(WireText(TEXT("Txt_ArenaHint"), TEXT("战场 · Spine 舞台区域"), 340.0f, 470.0f, 1000.0f, 24.0f, FontSizeCaption, InkDim, true));

		Blocks.Add(WireBlock(EXunDaoWireKind::Card, TEXT("Panel_Side"), 1364.0f, 220.0f, 516.0f, 520.0f));
		Blocks.Add(WireText(TEXT("Txt_SideHead"), TEXT("本场"), 1384.0f, 240.0f, 200.0f, 20.0f, FontSizeMicro, InkDim));
		Blocks.Add(WireText(TEXT("Txt_SideFloor"), TEXT("01"), 1384.0f, 266.0f, 200.0f, 62.0f, FontSizeDisplay, Ink));
		Blocks.Add(WireText(TEXT("Txt_SideFloorHint"), TEXT("当前层 · 寒潭 · 普通层"), 1384.0f, 334.0f, 470.0f, 22.0f, FontSizeMicro, InkDim));
		Blocks.Add(WireFlat(TEXT("Line_Side_1"), 1384.0f, 368.0f, 476.0f, 1.0f, Line));

		static const TCHAR* SideKeys[] = { TEXT("最高层"), TEXT("灵光"), TEXT("每秒") };
		static const TCHAR* SideValues[] = { TEXT("01"), TEXT("1,024"), TEXT("+12") };
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float RowTop = 384.0f + Index * 34.0f;
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_SideKey_%d"), Index), SideKeys[Index],
				1384.0f, RowTop, 200.0f, 22.0f, FontSizeCaption, InkMid));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_SideValue_%d"), Index), SideValues[Index],
				1740.0f, RowTop, 120.0f, 22.0f, FontSizeCaption, Ink, true));
		}

		Blocks.Add(WireFlat(TEXT("Line_Side_2"), 1384.0f, 500.0f, 476.0f, 1.0f, Line));
		Blocks.Add(WireText(TEXT("Txt_SideStateHead"), TEXT("状态"), 1384.0f, 514.0f, 200.0f, 20.0f, FontSizeMicro, InkDim));
		static const TCHAR* StateTags[] = { TEXT("护盾 0"), TEXT("DoT 0"), TEXT("眩晕 0"), TEXT("秘法 3 / 3") };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_SideTag_%d"), Index), StateTags[Index],
				1384.0f + (Index % 2) * 232.0f, 542.0f + (Index / 2) * 30.0f, 220.0f, 22.0f, FontSizeMicro, InkMid));
		}
		Blocks.Add(WireText(TEXT("Txt_SidePending"), TEXT("待应用改动 2 项 · 下一场生效"),
			1384.0f, 694.0f, 476.0f, 22.0f, FontSizeMicro, InkDim));

		Blocks.Add(WireBlock(EXunDaoWireKind::Card, TEXT("Panel_Hero"), 340.0f, 756.0f, 1540.0f, 110.0f));
		Blocks.Add(WireText(TEXT("Txt_HeroName"), TEXT("主角 · 斩仙剑诀"), 364.0f, 774.0f, 400.0f, 30.0f, FontSizeBody, Ink));
		Blocks.Add(WireFlat(TEXT("Bar_HeroHpTrack"), 364.0f, 812.0f, 700.0f, 16.0f, Line));
		Blocks.Add(WireFlat(TEXT("Bar_HeroHpFill"), 364.0f, 812.0f, 700.0f, 16.0f, Green));
		Blocks.Add(WireFlat(TEXT("Bar_HeroEnergyTrack"), 364.0f, 838.0f, 700.0f, 10.0f, Line));
		Blocks.Add(WireFlat(TEXT("Bar_HeroEnergyFill"), 364.0f, 838.0f, 210.0f, 10.0f, Vermilion));
		Blocks.Add(WireText(TEXT("Txt_HeroHp"), TEXT("18,400 / 18,400"), 1084.0f, 804.0f, 200.0f, 24.0f, FontSizeMicro, InkMid));
		Blocks.Add(WireText(TEXT("Txt_HeroEnergy"), TEXT("能量 30%"), 1084.0f, 830.0f, 200.0f, 22.0f, FontSizeMicro, InkDim));
		Blocks.Add(WireText(TEXT("Txt_HeroSkill"), TEXT("招式 · 满能自动释放"), 1400.0f, 790.0f, 460.0f, 24.0f, FontSizeCaption, InkMid));
		Blocks.Add(WireText(TEXT("Txt_HeroPet"), TEXT("灵宠 · 玄龟 · 主角前"), 1400.0f, 822.0f, 460.0f, 24.0f, FontSizeCaption, InkMid));

		static const TCHAR* EntryNames[] = { TEXT("Btn_EntryGacha"), TEXT("Btn_EntryEquip"), TEXT("Btn_EntrySkill"),
			TEXT("Btn_EntryArt"), TEXT("Btn_EntryPet") };
		static const TCHAR* EntryLabels[] = { TEXT("抽卡"), TEXT("装备"), TEXT("招式"), TEXT("秘术"), TEXT("灵宠") };
		static const TCHAR* EntrySubs[] = { TEXT("四池 · 保底 · 逐件"), TEXT("12 部位 · 纯属性"),
			TEXT("1 槽 · 满能释放"), TEXT("3 槽 · 被动"), TEXT("0/1 · 前后站位") };
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const float CellLeft = 340.0f + Index * 308.0f;
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Line_Entry_%d"), Index), CellLeft, 882.0f, 1.0f, 140.0f, Line));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_EntryNum_%d"), Index), *FString::Printf(TEXT("%02d"), Index + 1),
				CellLeft + 16.0f, 890.0f, 60.0f, 20.0f, FontSizeMicro, InkDim));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_EntryLabel_%d"), Index), EntryLabels[Index],
				CellLeft + 16.0f, 914.0f, 260.0f, 30.0f, FontSizeTitle, Ink));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_EntrySub_%d"), Index), EntrySubs[Index],
				CellLeft + 16.0f, 950.0f, 280.0f, 22.0f, FontSizeMicro, InkDim));
			Blocks.Add(WireBlock(EXunDaoWireKind::Hit, EntryNames[Index], CellLeft + 2.0f, 882.0f, 300.0f, 140.0f));
		}

		BakeXunDaoBlocks(WidgetTree, Root, Blocks);
		return VerifyWidgetNames(WidgetTree, TEXT("WBP_XunDaoHud"),
			{ TEXT("Btn_NavGacha"), TEXT("Panel_Arena"), TEXT("Panel_Side"), TEXT("Panel_Hero"),
			  TEXT("Btn_EntryGacha"), TEXT("Btn_EntryPet") }) == 0;
	}

	//抽卡页：四池分页、海报、池内一览与概率保底
	bool BuildXunDaoGacha(UWidgetTree* WidgetTree)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		if (!Root)
		{
			return false;
		}
		WidgetTree->RootWidget = Root;

		TArray<FXunDaoWireBlock> Blocks;
		Blocks.Add(WireFlat(TEXT("Bg_Canvas"), 0.0f, 0.0f, 1920.0f, 1080.0f, Transparent));
		BakeXunDaoNavigation(WidgetTree, Root, 1, Blocks);
		BakeXunDaoChrome(Blocks, TEXT("CH.02 — 抽卡"));

		static const TCHAR* PoolNames[] = { TEXT("Btn_PoolEquip"), TEXT("Btn_PoolSkill"), TEXT("Btn_PoolArt"), TEXT("Btn_PoolPet") };
		static const TCHAR* PoolLabels[] = { TEXT("装备池"), TEXT("招式池"), TEXT("秘术池"), TEXT("灵宠池") };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const float TabLeft = 340.0f + Index * 172.0f;
			const bool bActive = Index == 0;
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Bg_PoolTab_%d"), Index), TabLeft, 220.0f, 168.0f, 44.0f,
				bActive ? Ink : Card));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_PoolTab_%d"), Index), PoolLabels[Index],
				TabLeft, 228.0f, 168.0f, 28.0f, FontSizeCaption, bActive ? Card : InkMid, true));
			Blocks.Add(WireBlock(EXunDaoWireKind::Hit, PoolNames[Index], TabLeft, 220.0f, 168.0f, 44.0f));
		}

		Blocks.Add(WireBlock(EXunDaoWireKind::Card, TEXT("Panel_Poster"), 340.0f, 278.0f, 616.0f, 560.0f));
		Blocks.Add(WireText(TEXT("Txt_PosterTitle"), TEXT("装备池"), 360.0f, 690.0f, 300.0f, 40.0f, FontSizeHero, Ink));
		Blocks.Add(WireText(TEXT("Txt_PosterSub"), TEXT("12 部位 · 纯属性 · 随机部位"), 360.0f, 736.0f, 500.0f, 24.0f, FontSizeCaption, InkMid));
		Blocks.Add(WireText(TEXT("Txt_PosterDesc"), TEXT("空位由抽卡直接穿上；同部位在自动装配关闭时弹二选一。"),
			360.0f, 768.0f, 560.0f, 44.0f, FontSizeMicro, InkDim));

		Blocks.Add(WireBlock(EXunDaoWireKind::Card, TEXT("Panel_Info"), 970.0f, 278.0f, 910.0f, 560.0f));
		Blocks.Add(WireText(TEXT("Txt_InfoHead"), TEXT("概率与保底"), 990.0f, 296.0f, 400.0f, 24.0f, FontSizeMicro, InkDim));
		static const TCHAR* RateKeys[] = { TEXT("稀有"), TEXT("精良"), TEXT("普通") };
		static const TCHAR* RateValues[] = { TEXT("3%"), TEXT("17%"), TEXT("80%") };
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float RowTop = 330.0f + Index * 38.0f;
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_RateKey_%d"), Index), RateKeys[Index],
				990.0f, RowTop, 300.0f, 24.0f, FontSizeCaption, InkMid));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_RateValue_%d"), Index), RateValues[Index],
				1790.0f, RowTop, 70.0f, 24.0f, FontSizeCaption, Ink, true));
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Line_Rate_%d"), Index), 990.0f, RowTop + 34.0f, 870.0f, 1.0f, Line));
		}
		Blocks.Add(WireText(TEXT("Txt_Pity"), TEXT("软保底 12 / 50"), 990.0f, 470.0f, 400.0f, 24.0f, FontSizeCaption, Ink));
		Blocks.Add(WireFlat(TEXT("Bar_PityTrack"), 990.0f, 504.0f, 870.0f, 12.0f, Line));
		Blocks.Add(WireFlat(TEXT("Bar_PityFill"), 990.0f, 504.0f, 208.0f, 12.0f, Gold));
		Blocks.Add(WireText(TEXT("Txt_InfoCost"), TEXT("单抽 / 十连 同价 100 灵光"), 990.0f, 530.0f, 500.0f, 24.0f, FontSizeCaption, InkMid));
		Blocks.Add(WireText(TEXT("Txt_InfoNotice"), TEXT("结果逐件翻开；单抽就是长度为 1 的队列。"),
			990.0f, 566.0f, 700.0f, 24.0f, FontSizeMicro, InkDim));

		static const TCHAR* GroupNames[] = { TEXT("稀有"), TEXT("精良"), TEXT("普通") };
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float GroupLeft = 340.0f + Index * 520.0f;
			Blocks.Add(WireBlock(EXunDaoWireKind::Sub, *FString::Printf(TEXT("Panel_Group_%d"), Index),
				GroupLeft, 856.0f, 500.0f, 222.0f));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_GroupHead_%d"), Index), GroupNames[Index],
				GroupLeft + 14.0f, 868.0f, 200.0f, 24.0f, FontSizeMicro, InkDim));
			for (int32 RowIndex = 0; RowIndex < 3; ++RowIndex)
			{
				const float RowTop = 900.0f + RowIndex * 52.0f;
				Blocks.Add(WireFlat(*FString::Printf(TEXT("Img_GroupIcon_%d_%d"), Index, RowIndex),
					GroupLeft + 14.0f, RowTop + 6.0f, 30.0f, 30.0f, Line));
				Blocks.Add(WireText(*FString::Printf(TEXT("Txt_GroupItem_%d_%d"), Index, RowIndex),
					TEXT("待配置条目"), GroupLeft + 54.0f, RowTop + 8.0f, 300.0f, 24.0f, FontSizeCaption, Ink));
			}
		}

		Blocks.Add(WireBlock(EXunDaoWireKind::Hit, TEXT("Btn_PullOne"), 1210.0f, 660.0f, 300.0f, 60.0f));
		Blocks.Add(WireFlat(TEXT("Bg_PullOne"), 1210.0f, 660.0f, 300.0f, 60.0f, Card));
		Blocks.Add(WireText(TEXT("Txt_PullOne"), TEXT("单抽"), 1210.0f, 674.0f, 300.0f, 32.0f, FontSizeBody, Ink, true));
		Blocks.Add(WireBlock(EXunDaoWireKind::Hit, TEXT("Btn_PullTen"), 1540.0f, 660.0f, 340.0f, 60.0f));
		Blocks.Add(WireFlat(TEXT("Bg_PullTen"), 1540.0f, 660.0f, 340.0f, 60.0f, Green));
		Blocks.Add(WireText(TEXT("Txt_PullTen"), TEXT("十连"), 1540.0f, 674.0f, 340.0f, 32.0f, FontSizeBody, Card, true));

		BakeXunDaoBlocks(WidgetTree, Root, Blocks);
		return VerifyWidgetNames(WidgetTree, TEXT("WBP_XunDaoGacha"),
			{ TEXT("Btn_PoolEquip"), TEXT("Btn_PoolPet"), TEXT("Panel_Poster"), TEXT("Panel_Info"),
			  TEXT("Btn_PullOne"), TEXT("Btn_PullTen") }) == 0;
	}

	//四个配装页共用的左侧当前装配卡
	void BakeXunDaoEquippedCard(TArray<FXunDaoWireBlock>& OutBlocks, const TCHAR* Title, const TCHAR* SubTitle,
		const TCHAR* MetaText, const TCHAR* UnequipButtonName)
	{
		OutBlocks.Add(WireBlock(EXunDaoWireKind::Card, TEXT("Panel_Equipped"), 340.0f, 220.0f, 560.0f, 832.0f));
		OutBlocks.Add(WireFlat(TEXT("Img_EquippedIcon"), 364.0f, 244.0f, 160.0f, 160.0f, Line));
		OutBlocks.Add(WireText(TEXT("Txt_EquippedIconHint"), TEXT("图标"), 364.0f, 304.0f, 160.0f, 24.0f, FontSizeMicro, InkDim, true));
		OutBlocks.Add(WireText(TEXT("Txt_EquippedTitle"), Title, 364.0f, 418.0f, 500.0f, 40.0f, FontSizeHero, Ink));
		OutBlocks.Add(WireText(TEXT("Txt_EquippedSub"), SubTitle, 364.0f, 462.0f, 500.0f, 24.0f, FontSizeCaption, Green));
		OutBlocks.Add(WireText(TEXT("Txt_EquippedMeta"), MetaText, 364.0f, 496.0f, 500.0f, 44.0f, FontSizeMicro, InkDim));
		OutBlocks.Add(WireFlat(TEXT("Line_Equipped"), 364.0f, 552.0f, 512.0f, 1.0f, Line));
		OutBlocks.Add(WireBlock(EXunDaoWireKind::Hit, UnequipButtonName, 364.0f, 968.0f, 512.0f, 60.0f));
		OutBlocks.Add(WireFlat(TEXT("Bg_Unequip"), 364.0f, 968.0f, 512.0f, 60.0f, CardSub));
		OutBlocks.Add(WireText(TEXT("Txt_Unequip"), TEXT("卸下"), 364.0f, 982.0f, 512.0f, 32.0f, FontSizeBody, InkMid, true));
	}

	//装备页：12 部位格与属性汇总
	bool BuildXunDaoEquip(UWidgetTree* WidgetTree)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		if (!Root)
		{
			return false;
		}
		WidgetTree->RootWidget = Root;

		TArray<FXunDaoWireBlock> Blocks;
		Blocks.Add(WireFlat(TEXT("Bg_Canvas"), 0.0f, 0.0f, 1920.0f, 1080.0f, Transparent));
		BakeXunDaoNavigation(WidgetTree, Root, 2, Blocks);
		BakeXunDaoChrome(Blocks, TEXT("CH.03 — 装备"));

		static const TCHAR* SlotNames[] = { TEXT("武器"), TEXT("头部"), TEXT("衣服"), TEXT("鞋履"), TEXT("项圈"), TEXT("腰带"),
			TEXT("护手"), TEXT("宝珠"), TEXT("信物"), TEXT("法器"), TEXT("秘宝"), TEXT("傀儡") };
		Blocks.Add(WireText(TEXT("Txt_SlotHead"), TEXT("12 部位装备"), 940.0f, 220.0f, 400.0f, 24.0f, FontSizeMicro, InkDim));
		for (int32 Index = 0; Index < 12; ++Index)
		{
			const int32 Column = Index % 6;
			const int32 Row = Index / 6;
			const float CellLeft = 940.0f + Column * 158.0f;
			const float CellTop = 252.0f + Row * 118.0f;
			Blocks.Add(WireBlock(EXunDaoWireKind::Sub, *FString::Printf(TEXT("Panel_Slot_%02d"), Index + 1),
				CellLeft, CellTop, 148.0f, 104.0f));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_SlotIdx_%02d"), Index + 1),
				*FString::Printf(TEXT("%02d"), Index + 1), CellLeft + 10.0f, CellTop + 8.0f, 40.0f, 20.0f, FontSizeMicro, InkDim));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_SlotName_%02d"), Index + 1), SlotNames[Index],
				CellLeft + 10.0f, CellTop + 32.0f, 130.0f, 26.0f, FontSizeCaption, Ink));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_SlotStat_%02d"), Index + 1), TEXT("空位"),
				CellLeft + 10.0f, CellTop + 62.0f, 130.0f, 22.0f, FontSizeMicro, InkDim));
		}

		Blocks.Add(WireText(TEXT("Txt_StatHead"), TEXT("属性汇总"), 940.0f, 500.0f, 400.0f, 24.0f, FontSizeMicro, InkDim));
		static const TCHAR* StatKeys[] = { TEXT("攻击"), TEXT("生命"), TEXT("防御"), TEXT("暴击"), TEXT("暴伤"), TEXT("速度"),
			TEXT("充能"), TEXT("减伤"), TEXT("吸血"), TEXT("回血") };
		for (int32 Index = 0; Index < 10; ++Index)
		{
			const int32 Column = Index % 5;
			const int32 Row = Index / 5;
			const float CellLeft = 940.0f + Column * 192.0f;
			const float CellTop = 532.0f + Row * 84.0f;
			Blocks.Add(WireBlock(EXunDaoWireKind::Sub, *FString::Printf(TEXT("Panel_Stat_%02d"), Index + 1),
				CellLeft, CellTop, 182.0f, 74.0f));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_StatKey_%02d"), Index + 1), StatKeys[Index],
				CellLeft + 12.0f, CellTop + 10.0f, 150.0f, 22.0f, FontSizeMicro, InkDim));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_StatValue_%02d"), Index + 1), TEXT("+0"),
				CellLeft + 12.0f, CellTop + 36.0f, 150.0f, 28.0f, FontSizeBody, Ink));
		}
		Blocks.Add(WireText(TEXT("Txt_EquipNotice"), TEXT("空位由抽卡直接穿上；同部位替换在抽卡页做二选一。"),
			940.0f, 712.0f, 900.0f, 24.0f, FontSizeMicro, InkDim));

		BakeXunDaoBlocks(WidgetTree, Root, Blocks);
		return VerifyWidgetNames(WidgetTree, TEXT("WBP_XunDaoEquip"),
			{ TEXT("Panel_Slot_01"), TEXT("Panel_Slot_12"), TEXT("Txt_StatValue_01") }) == 0;
	}

	//招式页：当前招式卡与已拥有列表
	bool BuildXunDaoSkill(UWidgetTree* WidgetTree)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		if (!Root)
		{
			return false;
		}
		WidgetTree->RootWidget = Root;

		TArray<FXunDaoWireBlock> Blocks;
		Blocks.Add(WireFlat(TEXT("Bg_Canvas"), 0.0f, 0.0f, 1920.0f, 1080.0f, Transparent));
		BakeXunDaoNavigation(WidgetTree, Root, 3, Blocks);
		BakeXunDaoChrome(Blocks, TEXT("CH.04 — 招式"));
		BakeXunDaoEquippedCard(Blocks, TEXT("斩仙剑诀"), TEXT("单体爆发"),
			TEXT("满能量自动释放，释放后能量清零；无冷却、无额外条件。"), TEXT("Btn_UnequipSkill"));

		static const TCHAR* SkillNames[] = { TEXT("斩仙剑诀"), TEXT("万剑归宗"), TEXT("焚心咒"), TEXT("回春诀"), TEXT("定身咒") };
		static const TCHAR* SkillKinds[] = { TEXT("单体爆发"), TEXT("群攻"), TEXT("持续伤害"), TEXT("治疗护盾"), TEXT("控制 · 眩晕") };
		static const TCHAR* SkillMults[] = { TEXT("×2.4"), TEXT("×1.8"), TEXT("×0.6/跳"), TEXT("盾 120"), TEXT("1 回合") };

		Blocks.Add(WireText(TEXT("Txt_OwnedHead"), TEXT("已拥有招式 · 5"), 940.0f, 220.0f, 400.0f, 24.0f, FontSizeMicro, InkDim));
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const float RowTop = 252.0f + Index * 112.0f;
			Blocks.Add(WireBlock(EXunDaoWireKind::Sub, *FString::Printf(TEXT("Panel_SkillRow_%d"), Index + 1),
				940.0f, RowTop, 940.0f, 100.0f));
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Img_SkillIcon_%d"), Index + 1), 954.0f, RowTop + 14.0f, 72.0f, 72.0f, Line));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_SkillName_%d"), Index + 1), SkillNames[Index],
				1042.0f, RowTop + 18.0f, 320.0f, 28.0f, FontSizeBody, Ink));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_SkillKind_%d"), Index + 1), SkillKinds[Index],
				1042.0f, RowTop + 50.0f, 320.0f, 24.0f, FontSizeMicro, InkDim));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_SkillMult_%d"), Index + 1), SkillMults[Index],
				1560.0f, RowTop + 36.0f, 180.0f, 28.0f, FontSizeBody, Ink, true));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_SkillState_%d"), Index + 1),
				Index == 0 ? TEXT("已装备") : TEXT("切换"), 1760.0f, RowTop + 36.0f, 108.0f, 26.0f, FontSizeMicro,
				Index == 0 ? Green : InkDim, true));
			Blocks.Add(WireBlock(EXunDaoWireKind::Hit, *FString::Printf(TEXT("Btn_SkillRow_%d"), Index + 1),
				940.0f, RowTop, 940.0f, 100.0f));
		}
		Blocks.Add(WireText(TEXT("Txt_SkillNotice"), TEXT("重复抽到升星只提倍率，满星后转灵光。"),
			940.0f, 828.0f, 940.0f, 24.0f, FontSizeMicro, InkDim));

		BakeXunDaoBlocks(WidgetTree, Root, Blocks);
		return VerifyWidgetNames(WidgetTree, TEXT("WBP_XunDaoSkill"),
			{ TEXT("Panel_Equipped"), TEXT("Btn_UnequipSkill"), TEXT("Btn_SkillRow_1"), TEXT("Btn_SkillRow_5") }) == 0;
	}

	//秘术页：三个秘法槽与已拥有列表
	bool BuildXunDaoArt(UWidgetTree* WidgetTree)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		if (!Root)
		{
			return false;
		}
		WidgetTree->RootWidget = Root;

		TArray<FXunDaoWireBlock> Blocks;
		Blocks.Add(WireFlat(TEXT("Bg_Canvas"), 0.0f, 0.0f, 1920.0f, 1080.0f, Transparent));
		BakeXunDaoNavigation(WidgetTree, Root, 4, Blocks);
		BakeXunDaoChrome(Blocks, TEXT("CH.05 — 秘术"));

		Blocks.Add(WireText(TEXT("Txt_SlotHead"), TEXT("3 个秘法槽"), 340.0f, 220.0f, 400.0f, 24.0f, FontSizeMicro, InkDim));
		static const TCHAR* ArtSlotTitles[] = { TEXT("玄光护体"), TEXT("残血狂意"), TEXT("荆棘反噬") };
		static const TCHAR* ArtSlotTriggers[] = { TEXT("开场触发 · 生存"), TEXT("血量阈值 · 增伤"), TEXT("受击触发 · 反制") };
		static const TCHAR* ArtSlotValues[] = { TEXT("盾 120"), TEXT("+18%"), TEXT("反伤 35%") };
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float CellLeft = 340.0f + Index * 522.0f;
			Blocks.Add(WireBlock(EXunDaoWireKind::Card, *FString::Printf(TEXT("Panel_ArtSlot_%d"), Index + 1),
				CellLeft, 252.0f, 502.0f, 260.0f));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ArtSlotIdx_%d"), Index + 1),
				*FString::Printf(TEXT("秘法 %d"), Index + 1), CellLeft + 16.0f, 268.0f, 240.0f, 22.0f, FontSizeMicro, InkDim));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ArtSlotTitle_%d"), Index + 1), ArtSlotTitles[Index],
				CellLeft + 16.0f, 298.0f, 460.0f, 34.0f, FontSizeTitle, Ink));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ArtSlotTrigger_%d"), Index + 1), ArtSlotTriggers[Index],
				CellLeft + 16.0f, 336.0f, 460.0f, 24.0f, FontSizeCaption, Green));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ArtSlotValue_%d"), Index + 1), ArtSlotValues[Index],
				CellLeft + 16.0f, 368.0f, 460.0f, 30.0f, FontSizeBody, Ink));
			Blocks.Add(WireBlock(EXunDaoWireKind::Hit, *FString::Printf(TEXT("Btn_ArtSlot_%d"), Index + 1),
				CellLeft + 16.0f, 420.0f, 470.0f, 56.0f));
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Bg_ArtSlotBtn_%d"), Index + 1),
				CellLeft + 16.0f, 420.0f, 470.0f, 56.0f, CardSub));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ArtSlotBtn_%d"), Index + 1), TEXT("卸下"),
				CellLeft + 16.0f, 432.0f, 470.0f, 30.0f, FontSizeCaption, InkMid, true));
		}

		static const TCHAR* ArtNames[] = { TEXT("玄光护体"), TEXT("残血狂意"), TEXT("荆棘反噬"), TEXT("连环击"), TEXT("嗜血") };
		static const TCHAR* ArtDesc[] = { TEXT("开场 · 生存"), TEXT("阈值 · 增伤"), TEXT("受击 · 反制"),
			TEXT("击杀 · 增伤"), TEXT("暴击 · 生存") };
		static const TCHAR* ArtValues[] = { TEXT("盾 120"), TEXT("+18%"), TEXT("反 35%"), TEXT("+12%"), TEXT("吸 6%") };

		Blocks.Add(WireText(TEXT("Txt_OwnedHead"), TEXT("已拥有秘术 · 5"), 340.0f, 536.0f, 400.0f, 24.0f, FontSizeMicro, InkDim));
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const float RowTop = 568.0f + Index * 88.0f;
			Blocks.Add(WireBlock(EXunDaoWireKind::Sub, *FString::Printf(TEXT("Panel_ArtRow_%d"), Index + 1),
				340.0f, RowTop, 1540.0f, 78.0f));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ArtName_%d"), Index + 1), ArtNames[Index],
				356.0f, RowTop + 12.0f, 300.0f, 26.0f, FontSizeBody, Ink));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ArtDesc_%d"), Index + 1), ArtDesc[Index],
				356.0f, RowTop + 40.0f, 300.0f, 22.0f, FontSizeMicro, InkDim));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ArtValue_%d"), Index + 1), ArtValues[Index],
				1500.0f, RowTop + 24.0f, 180.0f, 28.0f, FontSizeBody, Ink, true));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ArtState_%d"), Index + 1),
				Index < 3 ? TEXT("已装备") : TEXT("装备"), 1700.0f, RowTop + 24.0f, 160.0f, 26.0f, FontSizeMicro,
				Index < 3 ? Green : InkDim, true));
			Blocks.Add(WireBlock(EXunDaoWireKind::Hit, *FString::Printf(TEXT("Btn_ArtRow_%d"), Index + 1),
				340.0f, RowTop, 1540.0f, 78.0f));
		}
		Blocks.Add(WireText(TEXT("Txt_ArtNotice"),
			TEXT("触发器与效果各 3 类；反伤等间接伤害必须打上间接标记，避免互相反伤死循环。"),
			340.0f, 1024.0f, 1540.0f, 24.0f, FontSizeMicro, InkDim));

		BakeXunDaoBlocks(WidgetTree, Root, Blocks);
		return VerifyWidgetNames(WidgetTree, TEXT("WBP_XunDaoArt"),
			{ TEXT("Panel_ArtSlot_1"), TEXT("Panel_ArtSlot_3"), TEXT("Btn_ArtRow_1"), TEXT("Btn_ArtRow_5") }) == 0;
	}

	//灵宠页：出战卡与站位切换
	bool BuildXunDaoPet(UWidgetTree* WidgetTree)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		if (!Root)
		{
			return false;
		}
		WidgetTree->RootWidget = Root;

		TArray<FXunDaoWireBlock> Blocks;
		Blocks.Add(WireFlat(TEXT("Bg_Canvas"), 0.0f, 0.0f, 1920.0f, 1080.0f, Transparent));
		BakeXunDaoNavigation(WidgetTree, Root, 5, Blocks);
		BakeXunDaoChrome(Blocks, TEXT("CH.06 — 灵宠"));

		Blocks.Add(WireBlock(EXunDaoWireKind::Card, TEXT("Panel_Equipped"), 340.0f, 220.0f, 560.0f, 832.0f));
		Blocks.Add(WireFlat(TEXT("Img_PetSpine"), 364.0f, 244.0f, 190.0f, 190.0f, Line));
		Blocks.Add(WireText(TEXT("Txt_PetSpineHint"), TEXT("灵宠 Spine"), 364.0f, 322.0f, 190.0f, 24.0f, FontSizeMicro, InkDim, true));
		Blocks.Add(WireText(TEXT("Txt_PetTitle"), TEXT("玄龟 · 承伤型"), 364.0f, 452.0f, 500.0f, 40.0f, FontSizeHero, Ink));
		Blocks.Add(WireText(TEXT("Txt_PetStats"), TEXT("生 2,400 · 防 120 · 速 180"), 364.0f, 498.0f, 500.0f, 26.0f, FontSizeCaption, InkMid));
		Blocks.Add(WireText(TEXT("Txt_PetPosHead"), TEXT("站位"), 364.0f, 546.0f, 120.0f, 24.0f, FontSizeMicro, InkDim));

		Blocks.Add(WireBlock(EXunDaoWireKind::Hit, TEXT("Btn_PetInFront"), 452.0f, 540.0f, 130.0f, 36.0f));
		Blocks.Add(WireFlat(TEXT("Bg_PetInFront"), 452.0f, 540.0f, 130.0f, 36.0f, Green));
		Blocks.Add(WireText(TEXT("Txt_PetInFront"), TEXT("主角前"), 452.0f, 546.0f, 130.0f, 24.0f, FontSizeMicro, Card, true));
		Blocks.Add(WireBlock(EXunDaoWireKind::Hit, TEXT("Btn_PetBehind"), 594.0f, 540.0f, 130.0f, 36.0f));
		Blocks.Add(WireFlat(TEXT("Bg_PetBehind"), 594.0f, 540.0f, 130.0f, 36.0f, CardSub));
		Blocks.Add(WireText(TEXT("Txt_PetBehind"), TEXT("主角后"), 594.0f, 546.0f, 130.0f, 24.0f, FontSizeMicro, InkMid, true));

		Blocks.Add(WireText(TEXT("Txt_PetNotice"), TEXT("阵亡不判负，只释放队列位置。"),
			364.0f, 592.0f, 500.0f, 24.0f, FontSizeMicro, InkDim));
		Blocks.Add(WireBlock(EXunDaoWireKind::Hit, TEXT("Btn_PetUnequip"), 364.0f, 968.0f, 512.0f, 60.0f));
		Blocks.Add(WireFlat(TEXT("Bg_PetUnequip"), 364.0f, 968.0f, 512.0f, 60.0f, CardSub));
		Blocks.Add(WireText(TEXT("Txt_PetUnequip"), TEXT("下阵"), 364.0f, 982.0f, 512.0f, 32.0f, FontSizeBody, InkMid, true));

		static const TCHAR* PetNames[] = { TEXT("玄龟"), TEXT("青雀"), TEXT("灵狐") };
		static const TCHAR* PetRoles[] = { TEXT("承伤型"), TEXT("输出型"), TEXT("辅助型") };
		static const TCHAR* PetStats[] = { TEXT("生 2,400 · 防 120"), TEXT("攻 180 · 速 240"), TEXT("速 220 · 回血") };

		Blocks.Add(WireText(TEXT("Txt_OwnedHead"), TEXT("已拥有灵宠 · 3"), 940.0f, 220.0f, 400.0f, 24.0f, FontSizeMicro, InkDim));
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float RowTop = 252.0f + Index * 112.0f;
			Blocks.Add(WireBlock(EXunDaoWireKind::Sub, *FString::Printf(TEXT("Panel_PetRow_%d"), Index + 1),
				940.0f, RowTop, 940.0f, 100.0f));
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Img_PetIcon_%d"), Index + 1), 954.0f, RowTop + 14.0f, 72.0f, 72.0f, Line));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_PetName_%d"), Index + 1), PetNames[Index],
				1042.0f, RowTop + 18.0f, 320.0f, 28.0f, FontSizeBody, Ink));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_PetRole_%d"), Index + 1), PetRoles[Index],
				1042.0f, RowTop + 50.0f, 320.0f, 24.0f, FontSizeMicro, InkDim));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_PetStats_%d"), Index + 1), PetStats[Index],
				1480.0f, RowTop + 36.0f, 260.0f, 28.0f, FontSizeCaption, InkMid, true));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_PetState_%d"), Index + 1),
				Index == 0 ? TEXT("已上阵") : TEXT("上阵"), 1760.0f, RowTop + 36.0f, 108.0f, 26.0f, FontSizeMicro,
				Index == 0 ? Green : InkDim, true));
			Blocks.Add(WireBlock(EXunDaoWireKind::Hit, *FString::Printf(TEXT("Btn_PetRow_%d"), Index + 1),
				940.0f, RowTop, 940.0f, 100.0f));
		}
		Blocks.Add(WireText(TEXT("Txt_PetNotice2"), TEXT("同时只能出战 1 只；不带宠时最多 4 个召唤物，带宠时 3 个。"),
			940.0f, 604.0f, 940.0f, 24.0f, FontSizeMicro, InkDim));

		BakeXunDaoBlocks(WidgetTree, Root, Blocks);
		return VerifyWidgetNames(WidgetTree, TEXT("WBP_XunDaoPet"),
			{ TEXT("Btn_PetInFront"), TEXT("Btn_PetBehind"), TEXT("Btn_PetRow_1"), TEXT("Btn_PetRow_3") }) == 0;
	}

	//弹窗外框：遮罩、卡片、标题与关闭按钮
	void BakeXunDaoModalChrome(TArray<FXunDaoWireBlock>& OutBlocks, float X, float Y, float W, float H,
		const TCHAR* Title, const TCHAR* CloseButtonName)
	{
		OutBlocks.Add(WireBlock(EXunDaoWireKind::Hit, TEXT("Btn_ScrimClose"), 0.0f, 0.0f, 1920.0f, 1080.0f));
		OutBlocks.Add(WireBlock(EXunDaoWireKind::Card, TEXT("Panel_Modal"), X, Y, W, H));
		OutBlocks.Add(WireText(TEXT("Txt_ModalTitle"), Title, X + 28.0f, Y + 24.0f, W - 120.0f, 36.0f, FontSizeTitle, Ink));
		OutBlocks.Add(WireFlat(TEXT("Line_ModalHead"), X + 28.0f, Y + 68.0f, W - 56.0f, 1.0f, LineStrong));
		OutBlocks.Add(WireBlock(EXunDaoWireKind::Hit, CloseButtonName, X + W - 76.0f, Y + 24.0f, 48.0f, 36.0f));
		OutBlocks.Add(WireText(TEXT("Txt_ModalClose"), TEXT("×"), X + W - 76.0f, Y + 26.0f, 48.0f, 32.0f, FontSizeTitle, InkMid, true));
	}

	//查怪浮窗：名称、描述、技能与实时状态
	bool BuildXunDaoMonsterDetail(UWidgetTree* WidgetTree)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		if (!Root)
		{
			return false;
		}
		WidgetTree->RootWidget = Root;

		TArray<FXunDaoWireBlock> Blocks;
		BakeXunDaoModalChrome(Blocks, 650.0f, 210.0f, 620.0f, 660.0f, TEXT("怪物详情"), TEXT("Btn_CloseDetail"));
		Blocks.Add(WireFlat(TEXT("Img_MonsterIcon"), 678.0f, 302.0f, 140.0f, 140.0f, Line));
		Blocks.Add(WireText(TEXT("Txt_MonsterName"), TEXT("石甲妖"), 840.0f, 306.0f, 380.0f, 36.0f, FontSizeHero, Ink));
		Blocks.Add(WireText(TEXT("Txt_MonsterKind"), TEXT("普通怪 · 第 01 层 · 前排"), 840.0f, 348.0f, 380.0f, 24.0f, FontSizeMicro, InkDim));
		Blocks.Add(WireText(TEXT("Txt_MonsterHp"), TEXT("生命 4,200 / 6,000"), 840.0f, 384.0f, 380.0f, 26.0f, FontSizeCaption, InkMid));

		Blocks.Add(WireText(TEXT("Txt_DescHead"), TEXT("描述"), 678.0f, 462.0f, 200.0f, 24.0f, FontSizeMicro, InkDim));
		Blocks.Add(WireText(TEXT("Txt_MonsterDesc"), TEXT("石甲覆身，受击时反击，前排承伤型。"),
			678.0f, 490.0f, 560.0f, 44.0f, FontSizeCaption, Ink));

		Blocks.Add(WireText(TEXT("Txt_SkillHead"), TEXT("技能"), 678.0f, 552.0f, 200.0f, 24.0f, FontSizeMicro, InkDim));
		static const TCHAR* MonsterSkills[] = { TEXT("岩击 · 对最前排单体造成伤害"), TEXT("石甲 · 受击后反击") };
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const float RowTop = 580.0f + Index * 40.0f;
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Img_SkillDot_%d"), Index + 1), 678.0f, RowTop + 8.0f, 10.0f, 10.0f, Green));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_MonsterSkill_%d"), Index + 1), MonsterSkills[Index],
				700.0f, RowTop, 540.0f, 26.0f, FontSizeCaption, Ink));
		}

		Blocks.Add(WireText(TEXT("Txt_BuffHead"), TEXT("实时状态"), 678.0f, 676.0f, 200.0f, 24.0f, FontSizeMicro, InkDim));
		static const TCHAR* MonsterBuffs[] = { TEXT("眩晕 1 回合"), TEXT("灼烧 3 层"), TEXT("护盾 120") };
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float ChipLeft = 678.0f + Index * 186.0f;
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Bg_BuffChip_%d"), Index + 1), ChipLeft, 708.0f, 174.0f, 40.0f, CardSub));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_BuffChip_%d"), Index + 1), MonsterBuffs[Index],
				ChipLeft, 716.0f, 174.0f, 24.0f, FontSizeMicro, InkMid, true));
		}
		Blocks.Add(WireText(TEXT("Txt_BuffNotice"), TEXT("状态从目标 ASC 实时读取，不预先展开机制文字。"),
			678.0f, 772.0f, 560.0f, 24.0f, FontSizeMicro, InkDim));

		BakeXunDaoBlocks(WidgetTree, Root, Blocks);
		return VerifyWidgetNames(WidgetTree, TEXT("WBP_XunDaoMonsterDetail"),
			{ TEXT("Btn_CloseDetail"), TEXT("Txt_MonsterName"), TEXT("Txt_BuffHead") }) == 0;
	}

	//失败战报：伤害占比、主角承伤、死因与倒计时
	bool BuildXunDaoBattleReport(UWidgetTree* WidgetTree)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		if (!Root)
		{
			return false;
		}
		WidgetTree->RootWidget = Root;

		TArray<FXunDaoWireBlock> Blocks;
		BakeXunDaoModalChrome(Blocks, 580.0f, 240.0f, 760.0f, 600.0f, TEXT("本场战报"), TEXT("Btn_CloseReport"));

		Blocks.Add(WireText(TEXT("Txt_ShareHead"), TEXT("伤害占比"), 608.0f, 334.0f, 300.0f, 24.0f, FontSizeMicro, InkDim));
		static const TCHAR* ShareNames[] = { TEXT("主角"), TEXT("玄龟"), TEXT("召唤物") };
		static const TCHAR* ShareValues[] = { TEXT("68%"), TEXT("24%"), TEXT("8%") };
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float RowTop = 362.0f + Index * 44.0f;
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ShareName_%d"), Index + 1), ShareNames[Index],
				608.0f, RowTop, 160.0f, 24.0f, FontSizeCaption, Ink));
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Bar_ShareTrack_%d"), Index + 1), 780.0f, RowTop + 8.0f, 420.0f, 12.0f, Line));
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Bar_ShareFill_%d"), Index + 1), 780.0f, RowTop + 8.0f,
				420.0f * (Index == 0 ? 0.68f : (Index == 1 ? 0.24f : 0.08f)), 12.0f, Index == 0 ? Green : InkDim));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ShareValue_%d"), Index + 1), ShareValues[Index],
				1216.0f, RowTop, 96.0f, 24.0f, FontSizeCaption, Ink, true));
		}

		Blocks.Add(WireFlat(TEXT("Line_Report_1"), 608.0f, 506.0f, 704.0f, 1.0f, Line));
		Blocks.Add(WireText(TEXT("Txt_TakenHead"), TEXT("主角总承伤"), 608.0f, 520.0f, 300.0f, 24.0f, FontSizeMicro, InkDim));
		Blocks.Add(WireText(TEXT("Txt_TakenValue"), TEXT("18,400"), 608.0f, 546.0f, 300.0f, 40.0f, FontSizeHero, Ink));

		Blocks.Add(WireText(TEXT("Txt_KillerHead"), TEXT("死因"), 940.0f, 520.0f, 300.0f, 24.0f, FontSizeMicro, InkDim));
		Blocks.Add(WireText(TEXT("Txt_KillerValue"), TEXT("石甲妖 · 岩击"), 940.0f, 548.0f, 372.0f, 34.0f, FontSizeTitle, Vermilion));
		Blocks.Add(WireText(TEXT("Txt_ReportNotice"), TEXT("战报只展示客观数据，不给配装建议。"),
			608.0f, 610.0f, 704.0f, 24.0f, FontSizeMicro, InkDim));

		Blocks.Add(WireText(TEXT("Txt_Countdown"), TEXT("2.5 秒后自动重开本层"), 608.0f, 690.0f, 704.0f, 28.0f, FontSizeCaption, InkMid, true));
		Blocks.Add(WireFlat(TEXT("Bar_RetryTrack"), 608.0f, 730.0f, 704.0f, 10.0f, Line));
		Blocks.Add(WireFlat(TEXT("Bar_RetryFill"), 608.0f, 730.0f, 704.0f, 10.0f, Vermilion));
		Blocks.Add(WireBlock(EXunDaoWireKind::Hit, TEXT("Btn_RetryNow"), 820.0f, 766.0f, 280.0f, 56.0f));
		Blocks.Add(WireFlat(TEXT("Bg_RetryNow"), 820.0f, 766.0f, 280.0f, 56.0f, Ink));
		Blocks.Add(WireText(TEXT("Txt_RetryNow"), TEXT("立即重开"), 820.0f, 780.0f, 280.0f, 30.0f, FontSizeBody, Card, true));

		BakeXunDaoBlocks(WidgetTree, Root, Blocks);
		return VerifyWidgetNames(WidgetTree, TEXT("WBP_XunDaoBattleReport"),
			{ TEXT("Btn_CloseReport"), TEXT("Txt_TakenValue"), TEXT("Txt_KillerValue"), TEXT("Btn_RetryNow") }) == 0;
	}

	//装备二选一：新旧并排对比与替换放弃
	bool BuildXunDaoEquipDecision(UWidgetTree* WidgetTree)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		if (!Root)
		{
			return false;
		}
		WidgetTree->RootWidget = Root;

		TArray<FXunDaoWireBlock> Blocks;
		BakeXunDaoModalChrome(Blocks, 510.0f, 220.0f, 900.0f, 640.0f, TEXT("选择保留哪件装备"), TEXT("Btn_CloseDecision"));

		static const TCHAR* SideTitles[] = { TEXT("当前装备"), TEXT("新装备") };
		static const TCHAR* SideNames[] = { TEXT("青锋剑"), TEXT("玄铁剑") };
		static const TCHAR* SideRarities[] = { TEXT("灵品"), TEXT("玄品") };
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const float CardLeft = 546.0f + Index * 420.0f;
			Blocks.Add(WireBlock(EXunDaoWireKind::Sub, *FString::Printf(TEXT("Panel_Compare_%d"), Index + 1),
				CardLeft, 314.0f, 396.0f, 400.0f));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_CompareHead_%d"), Index + 1), SideTitles[Index],
				CardLeft + 16.0f, 328.0f, 360.0f, 24.0f, FontSizeMicro, InkDim));
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Img_CompareIcon_%d"), Index + 1),
				CardLeft + 16.0f, 358.0f, 96.0f, 96.0f, Line));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_CompareName_%d"), Index + 1), SideNames[Index],
				CardLeft + 128.0f, 366.0f, 250.0f, 34.0f, FontSizeTitle, Ink));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_CompareRarity_%d"), Index + 1), SideRarities[Index],
				CardLeft + 128.0f, 404.0f, 250.0f, 26.0f, FontSizeCaption, Index == 1 ? GoldText : InkDim));

			static const TCHAR* CompareStats[] = { TEXT("攻击"), TEXT("暴击率"), TEXT("速度") };
			for (int32 StatIndex = 0; StatIndex < 3; ++StatIndex)
			{
				const float StatTop = 476.0f + StatIndex * 36.0f;
				Blocks.Add(WireText(*FString::Printf(TEXT("Txt_CompareKey_%d_%d"), Index + 1, StatIndex + 1),
					CompareStats[StatIndex], CardLeft + 16.0f, StatTop, 200.0f, 24.0f, FontSizeCaption, InkMid));
				Blocks.Add(WireText(*FString::Printf(TEXT("Txt_CompareValue_%d_%d"), Index + 1, StatIndex + 1),
					Index == 1 ? TEXT("+120") : TEXT("+96"), CardLeft + 240.0f, StatTop, 140.0f, 24.0f, FontSizeCaption, Ink, true));
			}
		}

		Blocks.Add(WireText(TEXT("Txt_DecisionNotice"), TEXT("替换或放弃后，落选件碎成灵光返还。"),
			546.0f, 730.0f, 828.0f, 24.0f, FontSizeMicro, InkDim));
		Blocks.Add(WireBlock(EXunDaoWireKind::Hit, TEXT("Btn_KeepOld"), 546.0f, 770.0f, 396.0f, 60.0f));
		Blocks.Add(WireFlat(TEXT("Bg_KeepOld"), 546.0f, 770.0f, 396.0f, 60.0f, CardSub));
		Blocks.Add(WireText(TEXT("Txt_KeepOld"), TEXT("放弃新件"), 546.0f, 784.0f, 396.0f, 32.0f, FontSizeBody, InkMid, true));
		Blocks.Add(WireBlock(EXunDaoWireKind::Hit, TEXT("Btn_TakeNew"), 966.0f, 770.0f, 396.0f, 60.0f));
		Blocks.Add(WireFlat(TEXT("Bg_TakeNew"), 966.0f, 770.0f, 396.0f, 60.0f, Green));
		Blocks.Add(WireText(TEXT("Txt_TakeNew"), TEXT("替换"), 966.0f, 784.0f, 396.0f, 32.0f, FontSizeBody, Card, true));

		BakeXunDaoBlocks(WidgetTree, Root, Blocks);
		return VerifyWidgetNames(WidgetTree, TEXT("WBP_XunDaoEquipDecision"),
			{ TEXT("Panel_Compare_1"), TEXT("Panel_Compare_2"), TEXT("Btn_KeepOld"), TEXT("Btn_TakeNew") }) == 0;
	}

	//离线邮件：逐条领取
	bool BuildXunDaoMail(UWidgetTree* WidgetTree)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		if (!Root)
		{
			return false;
		}
		WidgetTree->RootWidget = Root;

		TArray<FXunDaoWireBlock> Blocks;
		BakeXunDaoModalChrome(Blocks, 580.0f, 240.0f, 760.0f, 600.0f, TEXT("离线汇总"), TEXT("Btn_CloseMail"));
		Blocks.Add(WireText(TEXT("Txt_MailNotice"), TEXT("逐条领取，不做一键领取。"), 608.0f, 318.0f, 704.0f, 24.0f, FontSizeMicro, InkDim));

		static const TCHAR* MailNames[] = { TEXT("模拟离线 · 100 抽"), TEXT("模拟离线 · 60 抽") };
		static const TCHAR* MailTime[] = { TEXT("离线 1 小时"), TEXT("离线 36 分钟") };
		static const TCHAR* MailReward[] = { TEXT("+10,000 灵光"), TEXT("+6,000 灵光") };
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const float RowTop = 348.0f + Index * 132.0f;
			Blocks.Add(WireBlock(EXunDaoWireKind::Sub, *FString::Printf(TEXT("Panel_MailRow_%d"), Index + 1),
				608.0f, RowTop, 704.0f, 118.0f));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_MailName_%d"), Index + 1), MailNames[Index],
				624.0f, RowTop + 14.0f, 360.0f, 28.0f, FontSizeBody, Ink));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_MailTime_%d"), Index + 1), MailTime[Index],
				624.0f, RowTop + 46.0f, 360.0f, 24.0f, FontSizeMicro, InkDim));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_MailReward_%d"), Index + 1), MailReward[Index],
				624.0f, RowTop + 74.0f, 360.0f, 26.0f, FontSizeCaption, GoldText));
			Blocks.Add(WireBlock(EXunDaoWireKind::Hit, *FString::Printf(TEXT("Btn_ClaimMail_%d"), Index + 1),
				1122.0f, RowTop + 30.0f, 170.0f, 56.0f));
			Blocks.Add(WireFlat(*FString::Printf(TEXT("Bg_ClaimMail_%d"), Index + 1),
				1122.0f, RowTop + 30.0f, 170.0f, 56.0f, Green));
			Blocks.Add(WireText(*FString::Printf(TEXT("Txt_ClaimMail_%d"), Index + 1), TEXT("领取"),
				1122.0f, RowTop + 42.0f, 170.0f, 30.0f, FontSizeCaption, Card, true));
		}
		Blocks.Add(WireText(TEXT("Txt_MailTip"), TEXT("GameplayTips 预留位：后续玩法扩展提示在此显示。"),
			608.0f, 620.0f, 704.0f, 24.0f, FontSizeMicro, InkDim));

		BakeXunDaoBlocks(WidgetTree, Root, Blocks);
		return VerifyWidgetNames(WidgetTree, TEXT("WBP_XunDaoMail"),
			{ TEXT("Btn_CloseMail"), TEXT("Panel_MailRow_1"), TEXT("Btn_ClaimMail_1") }) == 0;
	}
	//*******************************************************************寻道挂机白模*******************************************************************//


	void BuildMainChrome(UWidgetTree* Tree, UCanvasPanel* Root)
	{
		MakeFlatImage(Tree, Root, TEXT("Bg_MainPaper"), CanvasColor, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);

		const float HeaderWidth = CanvasWidth - SafeMargin * 2.0f;
		const float HeaderHeight = 96.0f;
		UCanvasPanel* PoemHeader = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("PoemHeader"));
		AddToCanvas(Root, PoemHeader, Vec2(SafeMargin, 40.0f), Vec2(HeaderWidth, HeaderHeight), 26);
		MakeCardSurface(Tree, PoemHeader, TEXT("Bg_PoemHeader"),
			Vec2(0.0f, 0.0f), Vec2(HeaderWidth, HeaderHeight), 0);

		MakePillLabel(Tree, PoemHeader, TEXT("HdrChop"), TEXT("论剑"), Vec2(24.0f, 29.0f), Vec2(84.0f, 38.0f), 2,
			Green, FLinearColor::White, FontSizeCaption);
		MakeText(Tree, PoemHeader, TEXT("Txt_HdrTitle"), TEXT("寒潭论剑 / 演武布阵台"), 32, Ink,
			Vec2(124.0f, 22.0f), Vec2(520.0f, 52.0f), 2);
		MakeText(Tree, PoemHeader, TEXT("Txt_HdrSub"), TEXT("携 1 只灵宠与 1 门主动招式, 任意搭配心法秘术, 择定强敌后即可开战"),
			FontSizeCaption, InkMid, Vec2(660.0f, 34.0f), Vec2(HeaderWidth - 684.0f, 32.0f), 2, ETextJustify::Right);
	}

	//***WBP_MainShell演武配装台***//
	void BuildMainBattlePrepPage(UWidgetTree* Tree, UCanvasPanel* Root)
	{
		UCanvasPanel* PagePrep = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Page_BattlePrep"));
		AddToCanvas(Root, PagePrep, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 12);

		const float WorkspaceTop = 152.0f;
		const float WorkspaceHeight = CanvasHeight - WorkspaceTop - SafeMargin;
		const float LeftWidth = 1040.0f;
		const float RightLeft = SafeMargin + LeftWidth + GridGap;
		const float RightWidth = CanvasWidth - SafeMargin - RightLeft;

		//-------------------- 左栏：对弈预览卡 + 三象出战槽 + 已携秘术卡 + 回合命令卡 --------------------
		UCanvasPanel* PrepLeft = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_PrepLeft"));
		AddToCanvas(PagePrep, PrepLeft, Vec2(SafeMargin, WorkspaceTop), Vec2(LeftWidth, WorkspaceHeight), 2);

		//1. 对弈预览卡
		const float DuelHeight = 300.0f;
		UCanvasPanel* DuelBanner = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_PrepDuel"));
		AddToCanvas(PrepLeft, DuelBanner, Vec2(0.0f, 0.0f), Vec2(LeftWidth, DuelHeight), 2);
		MakeCardSurface(Tree, DuelBanner, TEXT("Bg_PrepDuelBg"),
			Vec2(0.0f, 0.0f), Vec2(LeftWidth, DuelHeight), 0);

		//我方对弈簇
		MakeCircleSurface(Tree, DuelBanner, TEXT("Frame_PrepDuelHero"), 96.0f, CardSub, Vec2(28.0f, 32.0f), 2, Green, EmphasisWidth);
		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelHero"), TEXT("ui_ico_home"), Vec2(36.0f, 40.0f), Vec2(80.0f, 80.0f), 3);
		MakeCircleSurface(Tree, DuelBanner, TEXT("Frame_PrepDuelPet"), 50.0f, CardSub, Vec2(100.0f, 86.0f), 4, Green, HairlineWidth);
		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelPet"), TEXT("ui_ico_home"), Vec2(105.0f, 91.0f), Vec2(40.0f, 40.0f), 5);

		MakePillLabel(Tree, DuelBanner, TEXT("PrepAllyChop"), TEXT("我方"), Vec2(168.0f, 34.0f), Vec2(60.0f, 30.0f), 3,
			Green, FLinearColor::White, FontSizeMicro);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepAllyTitle"), TEXT("无名剑修 / 灵狐"), 19, Ink,
			Vec2(240.0f, 30.0f), Vec2(300.0f, 36.0f), 3);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepAllySub"), TEXT("招式: 斩仙剑诀 / 秘术 0 门"), 13, InkMid,
			Vec2(168.0f, 76.0f), Vec2(330.0f, 30.0f), 3);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepAllyPower"), TEXT("我方综合评估 12,480"), 15, Green,
			Vec2(168.0f, 110.0f), Vec2(330.0f, 32.0f), 3);

		//中央弈印与先手提示
		MakeCircleSurface(Tree, DuelBanner, TEXT("Img_PrepDuelCenterSeal"), 84.0f, GreenLight, Vec2(478.0f, 26.0f), 3, GreenLine, HairlineWidth);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepDuelCenterSeal"), TEXT("弈"), 26, Green,
			Vec2(478.0f, 42.0f), Vec2(84.0f, 52.0f), 4, ETextJustify::Center);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepSpeedHint"), TEXT("我方先手 (320:260)"), FontSizeMicro, InkDim,
			Vec2(428.0f, 122.0f), Vec2(184.0f, 28.0f), 3, ETextJustify::Center);

		//敌方对弈簇
		MakeCircleSurface(Tree, DuelBanner, TEXT("Frame_PrepDuelEnemy"), 96.0f, CardSub, Vec2(LeftWidth - 124.0f, 32.0f), 2, Vermilion, EmphasisWidth);
		MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelEnemy"), TEXT("ui_ico_battle"), Vec2(LeftWidth - 116.0f, 40.0f), Vec2(80.0f, 80.0f), 3);
		UImage* DuelFoePetFrame = MakeCircleSurface(Tree, DuelBanner, TEXT("Frame_PrepDuelFoePet"), 50.0f, CardSub,
			Vec2(LeftWidth - 152.0f, 86.0f), 4, Vermilion, HairlineWidth);
		UImage* DuelFoePetImg = MakeTexturedImage(Tree, DuelBanner, TEXT("Img_PrepDuelFoePet"), TEXT("ui_ico_battle"),
			Vec2(LeftWidth - 147.0f, 91.0f), Vec2(40.0f, 40.0f), 5);
		DuelFoePetFrame->SetVisibility(ESlateVisibility::Collapsed);
		DuelFoePetImg->SetVisibility(ESlateVisibility::Collapsed);

		MakePillLabel(Tree, DuelBanner, TEXT("PrepEnemyChop"), TEXT("强敌"), Vec2(LeftWidth - 212.0f, 34.0f), Vec2(60.0f, 30.0f), 3,
			Vermilion, FLinearColor::White, FontSizeMicro);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepEnemyTitle"), TEXT("镇双山 / 白泽"), 19, Ink,
			Vec2(LeftWidth - 470.0f, 30.0f), Vec2(240.0f, 36.0f), 3, ETextJustify::Right);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepEnemySub"), TEXT("敌方绝技: 青莲断岳剑诀 / 秘术 2 门"), 13, InkMid,
			Vec2(LeftWidth - 470.0f, 76.0f), Vec2(300.0f, 30.0f), 3, ETextJustify::Right);
		MakeText(Tree, DuelBanner, TEXT("Txt_PrepEnemyPower"), TEXT("敌方综合评估 18,420"), 15, Vermilion,
			Vec2(LeftWidth - 470.0f, 110.0f), Vec2(300.0f, 32.0f), 3, ETextJustify::Right);

		//4格数值对比子卡
		const float StripTop = 176.0f;
		const float StripHeight = 100.0f;
		const float StripWidth = LeftWidth - CardPadding * 2.0f;
		const float StatGap = 12.0f;
		const float ColWidth = (StripWidth - StatGap * 3.0f) / 4.0f;

		struct FStatPairDef { const TCHAR* Label; const TCHAR* AllyKey; const TCHAR* FoeKey; const TCHAR* InitAlly; const TCHAR* InitFoe; bool bFoeEnergy; };
		const FStatPairDef StatPairs[4] = {
			{ TEXT("攻击 (我方 / 敌方)"), TEXT("Txt_CmpAtkAlly"), TEXT("Txt_CmpAtkFoe"), TEXT("2,460"), TEXT("2,350"), false },
			{ TEXT("防御 (我方 / 敌方)"), TEXT("Txt_CmpDefAlly"), TEXT("Txt_CmpDefFoe"), TEXT("885"),   TEXT("1,180"), false },
			{ TEXT("气血 (我方 / 敌方)"), TEXT("Txt_CmpHpAlly"),  TEXT("Txt_CmpHpFoe"),  TEXT("12,450"),TEXT("21,500"),false },
			{ TEXT("速度与满怒阈值"),     TEXT("Txt_CmpSpdPair"), TEXT("Txt_CmpRageCap"),TEXT("320 vs 275"), TEXT("怒 10,000"), true },
		};
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const float ColX = CardPadding + Index * (ColWidth + StatGap);
			MakeOutlinedSurface(Tree, DuelBanner, FString::Printf(TEXT("Card_PrepStat_%d"), Index),
				CardSub, Line, HairlineWidth, SubRadius, Vec2(ColX, StripTop), Vec2(ColWidth, StripHeight), 1);
			MakeText(Tree, DuelBanner, FString::Printf(TEXT("Lbl_CmpStat_%d"), Index), StatPairs[Index].Label, FontSizeMicro, InkDim,
				Vec2(ColX + 16.0f, StripTop + 12.0f), Vec2(ColWidth - 32.0f, 26.0f), 3);
			MakeText(Tree, DuelBanner, StatPairs[Index].AllyKey, StatPairs[Index].InitAlly, FontSizeBody, Green,
				Vec2(ColX + 16.0f, StripTop + 44.0f), Vec2((ColWidth - 32.0f) * 0.56f, 32.0f), 3);
			MakeText(Tree, DuelBanner, StatPairs[Index].FoeKey, StatPairs[Index].InitFoe,
				StatPairs[Index].bFoeEnergy ? 13 : FontSizeBody,
				StatPairs[Index].bFoeEnergy ? GoldText : Vermilion,
				Vec2(ColX + 16.0f + (ColWidth - 32.0f) * 0.44f, StripTop + (StatPairs[Index].bFoeEnergy ? 47.0f : 44.0f)),
				Vec2((ColWidth - 32.0f) * 0.56f, 32.0f), 3, ETextJustify::Right);
		}

		//2. 三象核心出战槽
		const float TrioTop = DuelHeight + GridGap;
		const float TrioHeight = 176.0f;
		const float CellWidth = (LeftWidth - GridGap * 2.0f) / 3.0f;
		UCanvasPanel* TrioPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_LoadoutTrio"));
		AddToCanvas(PrepLeft, TrioPanel, Vec2(0.0f, TrioTop), Vec2(LeftWidth, TrioHeight), 2);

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
			const float CellX = Index * (CellWidth + GridGap);
			UCanvasPanel* Cell = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("Panel_PrepSlot%s"), Def.Key));
			AddToCanvas(TrioPanel, Cell, Vec2(CellX, 0.0f), Vec2(CellWidth, TrioHeight), 2);

			MakeOutlinedSurface(Tree, Cell, FString::Printf(TEXT("Card_PrepSlot%s"), Def.Key),
				Card, Line, HairlineWidth, SubRadius, Vec2(0.0f, 0.0f), Vec2(CellWidth, TrioHeight), 0);
			MakeOutlinedSurface(Tree, Cell, FString::Printf(TEXT("Bg_PrepSlot%s"), Def.Key),
				FLinearColor::White, Transparent, 0.0f, SubRadius - TintInset, Vec2(TintInset, TintInset),
				Vec2(CellWidth - TintInset * 2.0f, TrioHeight - TintInset * 2.0f), 1);
			UImage* FocusBar = MakePillSurface(Tree, Cell, FString::Printf(TEXT("Bar_PrepSlot%s"), Def.Key),
				Def.bIsEnemy ? Vermilion : Green, Vec2((CellWidth - 64.0f) * 0.5f, TrioHeight - 18.0f), Vec2(64.0f, 6.0f), 4);
			FocusBar->SetVisibility(Index == 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

			MakeText(Tree, Cell, FString::Printf(TEXT("Txt_PrepRole_%s"), Def.Key), Def.TopLabel, FontSizeMicro, InkDim,
				Vec2(20.0f, 18.0f), Vec2(180.0f, 24.0f), 2);
			if (Def.bIsEnemy)
			{
				MakePillLabel(Tree, Cell, TEXT("PrepSlotEnemyBadge"), Def.TopRightInit,
					Vec2(CellWidth - 92.0f, 16.0f), Vec2(72.0f, 28.0f), 3, Vermilion, FLinearColor::White, 11);
			}
			else
			{
				MakeText(Tree, Cell, Def.TopRightName, Def.TopRightInit, FontSizeMicro, InkDim,
					Vec2(CellWidth - 140.0f, 18.0f), Vec2(120.0f, 24.0f), 2, ETextJustify::Right);
			}

			MakeCircleSurface(Tree, Cell, FString::Printf(TEXT("Frame_PrepSlot%s"), Def.Key), 76.0f, CardSub,
				Vec2(20.0f, 58.0f), 2, Def.bIsEnemy ? Vermilion : Green, EmphasisWidth);
			MakeTexturedImage(Tree, Cell, FString::Printf(TEXT("Img_PrepSlot%s"), Def.Key),
				Def.bIsEnemy ? TEXT("ui_ico_battle") : TEXT("ui_ico_home"),
				Vec2(28.0f, 66.0f), Vec2(60.0f, 60.0f), 3);
			MakeText(Tree, Cell, FString::Printf(TEXT("Txt_PrepSlot%sName"), Def.Key), Def.FallbackName, 18, Ink,
				Vec2(110.0f, 60.0f), Vec2(CellWidth - 130.0f, 34.0f), 2);
			MakeText(Tree, Cell, FString::Printf(TEXT("Txt_PrepSlot%sSub"), Def.Key), Def.FallbackSub, FontSizeMicro, InkMid,
				Vec2(110.0f, 98.0f), Vec2(CellWidth - 130.0f, 44.0f), 2, ETextJustify::Left, true);

			MakeOverlayButton(Tree, Cell, FString::Printf(TEXT("Btn_PrepSlot%s"), Def.Key),
				Vec2(0.0f, 0.0f), Vec2(CellWidth, TrioHeight), 6, SubRadius);
		}

		//3. 已携被动秘术卡
		const float CommandHeight = 96.0f;
		const float CommandTop = WorkspaceHeight - CommandHeight;
		const float RibbonTop = TrioTop + TrioHeight + GridGap;
		const float RibbonHeight = CommandTop - GridGap - RibbonTop;
		UCanvasPanel* DetailPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_PrepSelectedDetail"));
		AddToCanvas(PrepLeft, DetailPanel, Vec2(0.0f, RibbonTop), Vec2(LeftWidth, RibbonHeight), 2);
		MakeCardSurface(Tree, DetailPanel, TEXT("Bg_OccRibbon"),
			Vec2(0.0f, 0.0f), Vec2(LeftWidth, RibbonHeight), 0);

		MakePillLabel(Tree, DetailPanel, TEXT("OccRibbonChop"), TEXT("秘术卷"), Vec2(CardPadding, 24.0f), Vec2(84.0f, 32.0f), 3,
			Green, FLinearColor::White, FontSizeMicro);
		MakeText(Tree, DetailPanel, TEXT("Txt_PrepDetailTitle"), TEXT("已携秘术 (点击下方可卸下)"), FontSizeBody, Ink,
			Vec2(120.0f, 22.0f), Vec2(400.0f, 34.0f), 3);
		MakeText(Tree, DetailPanel, TEXT("Txt_OccCountBadge"), TEXT("已携 0 / 51"), 13, Green,
			Vec2(530.0f, 24.0f), Vec2(120.0f, 30.0f), 3, ETextJustify::Right);

		MakeButton(Tree, DetailPanel, TEXT("Btn_OccPreset4"), TEXT("推荐四秘术"), Vec2(664.0f, 18.0f), Vec2(124.0f, 44.0f), 4, SkinCardGhost, FontSizeMicro);
		MakeButton(Tree, DetailPanel, TEXT("Btn_OccSelectAll"), TEXT("全选秘术"), Vec2(798.0f, 18.0f), Vec2(104.0f, 44.0f), 4, SkinCardGhost, FontSizeMicro);
		MakeButton(Tree, DetailPanel, TEXT("Btn_OccClear"), TEXT("全部卸下"), Vec2(912.0f, 18.0f), Vec2(104.0f, 44.0f), 4, SkinCardGhost, FontSizeMicro);

		const float OccScrollTop = 76.0f;
		const float OccScrollHeight = RibbonHeight - OccScrollTop - 64.0f;
		const float OccInnerWidth = LeftWidth - CardPadding * 2.0f;
		const float ChipWidth = (OccInnerWidth - 24.0f) / 3.0f;
		const float ChipHeight = 56.0f;

		MakeText(Tree, DetailPanel, TEXT("Txt_OccEmptyHint"),
			TEXT("当前未携带秘术 - 点击右侧「选秘术(多选)」自由搭配任意数量"),
			FontSizeCaption, InkDim, Vec2(CardPadding, 96.0f), Vec2(OccInnerWidth, 40.0f), 3);

		UScrollBox* OccScroll = CreateTreeWidget<UScrollBox>(Tree, TEXT("Scroll_EquippedOcc"));
		AddToCanvas(DetailPanel, OccScroll, Vec2(CardPadding, OccScrollTop), Vec2(OccInnerWidth, OccScrollHeight), 3);
		UUniformGridPanel* OccGrid = CreateTreeWidget<UUniformGridPanel>(Tree, TEXT("Grid_EquippedOcc"));
		OccGrid->SetSlotPadding(FMargin(0.0f, 0.0f, 12.0f, 12.0f));
		OccScroll->AddChild(OccGrid);

		for (int32 Index = 0; Index < OccChipCapacity; ++Index)
		{
			USizeBox* ChipBox = CreateTreeWidget<USizeBox>(Tree, FString::Printf(TEXT("OccChip_%d"), Index));
			ChipBox->SetWidthOverride(ChipWidth);
			ChipBox->SetHeightOverride(ChipHeight);
			UUniformGridSlot* GridSlot = OccGrid->AddChildToUniformGrid(ChipBox, Index / 3, Index % 3);
			GridSlot->SetHorizontalAlignment(HAlign_Fill);
			GridSlot->SetVerticalAlignment(VAlign_Fill);

			UCanvasPanel* ChipCanvas = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("OccChipCanvas_%d"), Index));
			ChipBox->AddChild(ChipCanvas);

			MakePillSurface(Tree, ChipCanvas, FString::Printf(TEXT("Bg_OccChip_%d"), Index),
				CardSub, Vec2(0.0f, 0.0f), Vec2(ChipWidth, ChipHeight), 0, Line, HairlineWidth);
			MakeTexturedImage(Tree, ChipCanvas, FString::Printf(TEXT("Img_OccChipIcon_%d"), Index), TEXT("ui_ico_codex"),
				Vec2(10.0f, 10.0f), Vec2(36.0f, 36.0f), 2);
			MakeText(Tree, ChipCanvas, FString::Printf(TEXT("Txt_OccChipName_%d"), Index), TEXT("秘术"), FontSizeCaption, Ink,
				Vec2(54.0f, 16.0f), Vec2(ChipWidth - 190.0f, 26.0f), 2);
			MakeText(Tree, ChipCanvas, FString::Printf(TEXT("Txt_OccChipTiming_%d"), Index), TEXT("[开战常驻] x"), FontSizeMicro, Green,
				Vec2(ChipWidth - 132.0f, 18.0f), Vec2(122.0f, 24.0f), 2, ETextJustify::Right);
			MakeOverlayButton(Tree, ChipCanvas, FString::Printf(TEXT("Btn_OccChip_%d"), Index),
				Vec2(0.0f, 0.0f), Vec2(ChipWidth, ChipHeight), 5, PillRadius(ChipHeight));
			ChipBox->SetVisibility(ESlateVisibility::Collapsed);
		}

		MakeText(Tree, DetailPanel, TEXT("Txt_PrepDetailStats"),
			TEXT("招式: 斩仙剑诀 | 敌宠: 无 (敌方秘术 0 门)"),
			13, InkMid, Vec2(CardPadding, RibbonHeight - 48.0f), Vec2(OccInnerWidth, 32.0f), 3);

		//4. 回合命令卡
		MakeCardSurface(Tree, PrepLeft, TEXT("Bg_PrepCommand"),
			Vec2(0.0f, CommandTop), Vec2(LeftWidth, CommandHeight), 1);
		MakeText(Tree, PrepLeft, TEXT("Txt_PrepRoundLbl"), TEXT("回合上限:"), FontSizeCaption, InkMid,
			Vec2(CardPadding, CommandTop + 31.0f), Vec2(110.0f, 34.0f), 2);
		MakeButton(Tree, PrepLeft, TEXT("Btn_PrepRound_10"), TEXT("10 回合"), Vec2(140.0f, CommandTop + 22.0f), Vec2(116.0f, 52.0f), 3, SkinPillWhite, FontSizeCaption);
		MakeButton(Tree, PrepLeft, TEXT("Btn_PrepRound_20"), TEXT("20 回合"), Vec2(268.0f, CommandTop + 22.0f), Vec2(116.0f, 52.0f), 3, SkinPillWhite, FontSizeCaption);
		MakeButton(Tree, PrepLeft, TEXT("Btn_PrepRound_30"), TEXT("30 回合"), Vec2(396.0f, CommandTop + 22.0f), Vec2(116.0f, 52.0f), 3, SkinPillWhite, FontSizeCaption);

		MakeButton(Tree, PrepLeft, TEXT("Btn_EnterCombat"), TEXT("挥墨拔剑 / 进入实战演武"),
			Vec2(LeftWidth - CardPadding - 420.0f, CommandTop + 14.0f), Vec2(420.0f, 68.0f), 4, SkinVermilionSolid, 21);

		//-------------------- 右栏：名录卡（四卷胶囊页签 + 检索条 + 双列圆角条目卡） --------------------
		UCanvasPanel* PrepRight = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_PrepRight"));
		AddToCanvas(PagePrep, PrepRight, Vec2(RightLeft, WorkspaceTop), Vec2(RightWidth, WorkspaceHeight), 2);
		MakeCardSurface(Tree, PrepRight, TEXT("Bg_PrepRightSheet"),
			Vec2(0.0f, 0.0f), Vec2(RightWidth, WorkspaceHeight), 0);

		//四卷切换栏
		const float TabsTop = CardPadding;
		const float TabsHeight = 64.0f;
		struct FTabDef { const TCHAR* Key; const TCHAR* Label; float Width; };
		const FTabDef TabDefs[4] = {
			{ TEXT("pets"),       TEXT("选灵宠"),       180.0f },
			{ TEXT("techniques"), TEXT("选招式"),       180.0f },
			{ TEXT("occultisms"), TEXT("选秘术(多选)"), 220.0f },
			{ TEXT("enemies"),    TEXT("择强敌"),       180.0f },
		};
		float TabCursorX = CardPadding;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FTabDef& Tab = TabDefs[Index];
			MakePillSurface(Tree, PrepRight, FString::Printf(TEXT("Card_PrepTab_%s"), Tab.Key),
				CardSub, Vec2(TabCursorX, TabsTop), Vec2(Tab.Width, TabsHeight), 1, Line, HairlineWidth);
			MakePillSurface(Tree, PrepRight, FString::Printf(TEXT("Bg_PrepTab_%s"), Tab.Key),
				FLinearColor::White, Vec2(TabCursorX + TintInset, TabsTop + TintInset),
				Vec2(Tab.Width - TintInset * 2.0f, TabsHeight - TintInset * 2.0f), 2);
			UImage* TabBar = MakePillSurface(Tree, PrepRight, FString::Printf(TEXT("Bar_PrepTab_%s"), Tab.Key),
				Green, Vec2(TabCursorX + (Tab.Width - 40.0f) * 0.5f, TabsTop + TabsHeight - 14.0f), Vec2(40.0f, 6.0f), 4);
			TabBar->SetVisibility(Index == 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
			MakeButton(Tree, PrepRight, FString::Printf(TEXT("Btn_PrepTab_%s"), Tab.Key),
				Tab.Label, Vec2(TabCursorX, TabsTop), Vec2(Tab.Width, TabsHeight), 3, SkinTransparentCard, 18);
			TabCursorX += Tab.Width + 12.0f;
		}
		MakeText(Tree, PrepRight, TEXT("Txt_PrepPoolHint"), TEXT("单选 1 只随行灵宠"), 13, Green,
			Vec2(TabCursorX + 12.0f, TabsTop + 18.0f), Vec2(RightWidth - CardPadding - TabCursorX - 12.0f, 30.0f), 3, ETextJustify::Right);

		//检索工具条
		const float ToolbarTop = TabsTop + TabsHeight + GridGap;
		const float ToolbarHeight = 52.0f;
		MakeEditableBox(Tree, PrepRight, TEXT("Input_PrepSearch"), FString(), TEXT("搜索名称或效果..."),
			Vec2(CardPadding, ToolbarTop), Vec2(700.0f, ToolbarHeight), 3, 13);
		MakeText(Tree, PrepRight, TEXT("Txt_PrepCatalogCount"), TEXT("共 12 项"), FontSizeMicro, InkDim,
			Vec2(CardPadding + 716.0f, ToolbarTop + 12.0f), Vec2(RightWidth - CardPadding * 2.0f - 716.0f, 28.0f), 3, ETextJustify::Right);

		//双列圆角条目卡
		const float GridTop = ToolbarTop + ToolbarHeight + GridGap;
		const float GridHeight = WorkspaceHeight - GridTop - CardPadding;
		const float PoolInnerWidth = RightWidth - CardPadding * 2.0f;
		const float RowCardW = (PoolInnerWidth - GridGap) * 0.5f;
		const float RowCardH = 132.0f;
		UScrollBox* PrepScroll = CreateTreeWidget<UScrollBox>(Tree, TEXT("Scroll_PrepPool"));
		AddToCanvas(PrepRight, PrepScroll, Vec2(CardPadding, GridTop), Vec2(PoolInnerWidth, GridHeight), 3);
		UUniformGridPanel* PrepGrid = CreateTreeWidget<UUniformGridPanel>(Tree, TEXT("Grid_PrepPool"));
		PrepGrid->SetSlotPadding(FMargin(0.0f, 0.0f, GridGap, GridGap));
		PrepScroll->AddChild(PrepGrid);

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

			MakeOutlinedSurface(Tree, CardCanvas, FString::Printf(TEXT("Card_PrepBg_%d"), Index),
				Card, Line, HairlineWidth, SubRadius, Vec2(0.0f, 0.0f), Vec2(RowCardW, RowCardH), 0);
			MakeOutlinedSurface(Tree, CardCanvas, FString::Printf(TEXT("Img_PrepBg_%d"), Index),
				FLinearColor::White, Transparent, 0.0f, SubRadius - TintInset, Vec2(TintInset, TintInset),
				Vec2(RowCardW - TintInset * 2.0f, RowCardH - TintInset * 2.0f), 1);
			MakeCircleSurface(Tree, CardCanvas, FString::Printf(TEXT("Frame_PrepArt_%d"), Index), 64.0f, CardSub,
				Vec2(20.0f, 34.0f), 2, Line, HairlineWidth);
			MakeTexturedImage(Tree, CardCanvas, FString::Printf(TEXT("Img_PrepArt_%d"), Index), TEXT("ui_ico_home"),
				Vec2(26.0f, 40.0f), Vec2(52.0f, 52.0f), 3);
			MakeText(Tree, CardCanvas, FString::Printf(TEXT("Txt_PrepName_%d"), Index), TEXT("条目"), 17, Ink,
				Vec2(100.0f, 24.0f), Vec2(RowCardW - 240.0f, 30.0f), 2);
			MakeText(Tree, CardCanvas, FString::Printf(TEXT("Txt_PrepSub_%d"), Index), TEXT("属性"), FontSizeMicro, InkMid,
				Vec2(100.0f, 58.0f), Vec2(RowCardW - 240.0f, 56.0f), 2, ETextJustify::Left, true);

			UCanvasPanel* EqBadge = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("Seal_PrepEq_%d"), Index));
			AddToCanvas(CardCanvas, EqBadge, Vec2(RowCardW - 132.0f, 50.0f), Vec2(112.0f, 32.0f), 3);
			MakePillSurface(Tree, EqBadge, FString::Printf(TEXT("Card_PrepEq_%d"), Index),
				CardSub, Vec2(0.0f, 0.0f), Vec2(112.0f, 32.0f), 0, Line, HairlineWidth);
			MakePillSurface(Tree, EqBadge, FString::Printf(TEXT("Bg_PrepEq_%d"), Index),
				FLinearColor::White, Vec2(TintInset, TintInset), Vec2(112.0f - TintInset * 2.0f, 32.0f - TintInset * 2.0f), 1);
			MakeText(Tree, EqBadge, FString::Printf(TEXT("Txt_PrepEq_%d"), Index), TEXT("点选出战"), 11, InkDim,
				Vec2(0.0f, 6.0f), Vec2(112.0f, 22.0f), 1, ETextJustify::Center);

			MakeOverlayButton(Tree, CardCanvas, FString::Printf(TEXT("Btn_PrepCard_%d"), Index),
				Vec2(0.0f, 0.0f), Vec2(RowCardW, RowCardH), 6, SubRadius);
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

	//***WBP_MainShell***//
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

	//***WBP_BattleHUD***//
	bool BuildBattleHUD(UWidgetTree* Tree)
	{
		UCanvasPanel* Root = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("RootCanvas"));
		Tree->RootWidget = Root;

		//兼容旧PNG舞台占位控件名（运行期由WBP_BattleHUD.lua隐藏，交由Spine2D舞台演绎）
		MakeTexturedImage(Tree, Root, TEXT("Img_BattleBg"), TEXT("ui_bg_qianli"), Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);
		MakeTexturedImage(Tree, Root, TEXT("Img_ArenaGround"), TEXT("ui_arena_ground"), Vec2(270.0f, 960.0f), Vec2(1980.0f, 290.0f), 1);

		//顶栏三联卡 (Left 779 + Gap 16 + Center 864 + Gap 16 + Right 779 = 2454)
		const float HudMargin = SafeMargin;
		const float HeaderTop = 40.0f;
		const float SideCardWidth = 779.0f;
		const float SideCardHeight = 184.0f;
		const float CenterWidth = 864.0f;
		const float CenterLeft = HudMargin + SideCardWidth + GridGap;
		const float FoeLeft = CenterLeft + CenterWidth + GridGap;

		//1. 顶左：我方气血卡（枯金缓降残影 + 松绿主血条）
		UCanvasPanel* AllyPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Ally"));
		AddToCanvas(Root, AllyPanel, Vec2(HudMargin, HeaderTop), Vec2(SideCardWidth, SideCardHeight), 22);
		MakeCardSurface(Tree, AllyPanel, TEXT("Bg_AllyScroll"),
			Vec2(0.0f, 0.0f), Vec2(SideCardWidth, SideCardHeight), 0);

		MakeCircleSurface(Tree, AllyPanel, TEXT("Img_HeroFrame"), 96.0f, CardSub, Vec2(24.0f, 44.0f), 2, Green, EmphasisWidth);
		MakeTexturedImage(Tree, AllyPanel, TEXT("Img_HeroAvatar"), TEXT("ui_ico_home"), Vec2(30.0f, 50.0f), Vec2(84.0f, 84.0f), 3);

		MakePillLabel(Tree, AllyPanel, TEXT("AllyChop"), TEXT("我方"), Vec2(136.0f, 26.0f), Vec2(60.0f, 30.0f), 3,
			Green, FLinearColor::White, FontSizeMicro);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroName"), TEXT("无名剑修"), FontSizeTitle, Ink,
			Vec2(206.0f, 22.0f), Vec2(190.0f, 36.0f), 2);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroPetTag"), TEXT("伴: 灵狐"), FontSizeMicro, InkDim,
			Vec2(398.0f, 28.0f), Vec2(96.0f, 26.0f), 2);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroHp"), TEXT("12,000 / 12,000"), 15, Green,
			Vec2(430.0f, 24.0f), Vec2(140.0f, 30.0f), 2, ETextJustify::Right);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroPct"), TEXT("100%"), 15, Green,
			Vec2(578.0f, 24.0f), Vec2(52.0f, 30.0f), 2, ETextJustify::Right);

		MakeFlatProgressBar(Tree, AllyPanel, TEXT("PB_HeroTrail"), Gold, Line,
			Vec2(136.0f, 78.0f), Vec2(511.0f, 20.0f), 2, 1.0f, EProgressBarFillType::LeftToRight);
		MakeFlatProgressBar(Tree, AllyPanel, TEXT("PB_Hero"), Green, Transparent,
			Vec2(136.0f, 78.0f), Vec2(511.0f, 20.0f), 3, 1.0f, EProgressBarFillType::LeftToRight);

		MakeText(Tree, AllyPanel, TEXT("Txt_HeroTag"), TEXT("攻 2,400 / 速 320 / 怒 0%"), FontSizeMicro, InkMid,
			Vec2(136.0f, 114.0f), Vec2(330.0f, 28.0f), 2);
		MakeText(Tree, AllyPanel, TEXT("Txt_HeroStateBadges"), TEXT("秘术 0 门生效中"), FontSizeMicro, InkDim,
			Vec2(470.0f, 114.0f), Vec2(177.0f, 28.0f), 2, ETextJustify::Right);

		UCanvasPanel* AllyPetBadge = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_AllyPetBadge"));
		AddToCanvas(AllyPanel, AllyPetBadge, Vec2(663.0f, 26.0f), Vec2(96.0f, 132.0f), 3);
		MakeCircleSurface(Tree, AllyPetBadge, TEXT("Img_HeroPetFrame"), 68.0f, CardSub, Vec2(14.0f, 14.0f), 1, Green, HairlineWidth);
		MakeTexturedImage(Tree, AllyPetBadge, TEXT("Img_HeroPetAvatar"), TEXT("ui_ico_home"), Vec2(20.0f, 20.0f), Vec2(56.0f, 56.0f), 2);
		MakeText(Tree, AllyPetBadge, TEXT("Txt_HeroPetName"), TEXT("灵狐"), 11, InkMid,
			Vec2(4.0f, 90.0f), Vec2(88.0f, 24.0f), 2, ETextJustify::Center);

		//2. 顶中：行动进度卡
		UCanvasPanel* QueuePanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("RoundPill"));
		AddToCanvas(Root, QueuePanel, Vec2(CenterLeft, HeaderTop), Vec2(CenterWidth, SideCardHeight), 22);
		MakeCardSurface(Tree, QueuePanel, TEXT("Bg_ActionRiver"),
			Vec2(0.0f, 0.0f), Vec2(CenterWidth, SideCardHeight), 0);

		MakeText(Tree, QueuePanel, TEXT("Txt_RoundLabel"), TEXT("行动进度"), 13, InkDim,
			Vec2(32.0f, 24.0f), Vec2(200.0f, 28.0f), 2);
		MakeText(Tree, QueuePanel, TEXT("Txt_RoundPrefix"), TEXT("回合"), 13, InkMid,
			Vec2(376.0f, 26.0f), Vec2(48.0f, 26.0f), 2, ETextJustify::Right);
		MakeText(Tree, QueuePanel, TEXT("Txt_Round"), TEXT("01"), 24, Vermilion,
			Vec2(428.0f, 18.0f), Vec2(54.0f, 38.0f), 2, ETextJustify::Right);
		MakeText(Tree, QueuePanel, TEXT("Txt_RoundCap"), TEXT("/ 30"), 15, InkMid,
			Vec2(486.0f, 25.0f), Vec2(64.0f, 28.0f), 2);
		MakeText(Tree, QueuePanel, TEXT("Txt_StatusNow"), TEXT("蓄势待发"), FontSizeCaption, Green,
			Vec2(560.0f, 24.0f), Vec2(272.0f, 30.0f), 2, ETextJustify::Right);

		MakePillSurface(Tree, QueuePanel, TEXT("Track_ActionRiver"), CardSub,
			Vec2(40.0f, 97.0f), Vec2(682.0f, 12.0f), 1, Line, HairlineWidth);
		MakeText(Tree, QueuePanel, TEXT("Txt_TriggerMark"), TEXT("出手▲"), 11, Vermilion,
			Vec2(772.0f, 128.0f), Vec2(74.0f, 24.0f), 2, ETextJustify::Right);

		UCanvasPanel* QAlly = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_Ally"));
		AddToCanvas(QueuePanel, QAlly, Vec2(720.0f, 70.0f), Vec2(66.0f, 66.0f), 6);
		MakeCircleSurface(Tree, QAlly, TEXT("Img_QAllyFrame"), 66.0f, CardSub, Vec2(0.0f, 0.0f), 0, Green, EmphasisWidth);
		MakeTexturedImage(Tree, QAlly, TEXT("Img_QAllyAvatar"), TEXT("ui_ico_home"), Vec2(6.0f, 6.0f), Vec2(54.0f, 54.0f), 1);

		UCanvasPanel* QFoe = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_Foe"));
		AddToCanvas(QueuePanel, QFoe, Vec2(260.0f, 70.0f), Vec2(66.0f, 66.0f), 5);
		MakeCircleSurface(Tree, QFoe, TEXT("Img_QFoeFrame"), 66.0f, CardSub, Vec2(0.0f, 0.0f), 0, Vermilion, EmphasisWidth);
		MakeTexturedImage(Tree, QFoe, TEXT("Img_QFoeAvatar"), TEXT("ui_ico_battle"), Vec2(6.0f, 6.0f), Vec2(54.0f, 54.0f), 1);

		UCanvasPanel* QAllyPet = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_AllyPet"));
		AddToCanvas(QueuePanel, QAllyPet, Vec2(0.0f, 70.0f), Vec2(54.0f, 54.0f), 4);
		QAllyPet->SetVisibility(ESlateVisibility::Collapsed);
		UCanvasPanel* QFoePet = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Q_FoePet"));
		AddToCanvas(QueuePanel, QFoePet, Vec2(0.0f, 70.0f), Vec2(54.0f, 54.0f), 4);
		QFoePet->SetVisibility(ESlateVisibility::Collapsed);

		//3. 顶右：敌方气血卡（镜像布局）
		UCanvasPanel* FoePanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_Foe"));
		AddToCanvas(Root, FoePanel, Vec2(FoeLeft, HeaderTop), Vec2(SideCardWidth, SideCardHeight), 22);
		MakeCardSurface(Tree, FoePanel, TEXT("Bg_FoeScroll"),
			Vec2(0.0f, 0.0f), Vec2(SideCardWidth, SideCardHeight), 0);

		MakeCircleSurface(Tree, FoePanel, TEXT("Img_FoeFrame"), 96.0f, CardSub, Vec2(SideCardWidth - 120.0f, 44.0f), 2, Vermilion, EmphasisWidth);
		MakeTexturedImage(Tree, FoePanel, TEXT("Img_FoeAvatar"), TEXT("ui_ico_battle"), Vec2(SideCardWidth - 114.0f, 50.0f), Vec2(84.0f, 84.0f), 3);

		MakeText(Tree, FoePanel, TEXT("Txt_FoePct"), TEXT("100%"), 15, Vermilion,
			Vec2(112.0f, 24.0f), Vec2(52.0f, 30.0f), 2);
		MakeText(Tree, FoePanel, TEXT("Txt_FoeHp"), TEXT("21,500 / 21,500"), 15, Vermilion,
			Vec2(170.0f, 24.0f), Vec2(130.0f, 30.0f), 2);
		MakeText(Tree, FoePanel, TEXT("Txt_FoePetTag"), TEXT("伴: 白泽"), FontSizeMicro, InkDim,
			Vec2(300.0f, 28.0f), Vec2(100.0f, 26.0f), 2, ETextJustify::Right);
		MakeText(Tree, FoePanel, TEXT("Txt_FoeName"), TEXT("镇双山"), FontSizeTitle, Ink,
			Vec2(410.0f, 22.0f), Vec2(180.0f, 36.0f), 2, ETextJustify::Right);
		MakePillLabel(Tree, FoePanel, TEXT("FoeChop"), TEXT("强敌"), Vec2(599.0f, 26.0f), Vec2(60.0f, 30.0f), 3,
			Vermilion, FLinearColor::White, FontSizeMicro);

		MakeFlatProgressBar(Tree, FoePanel, TEXT("PB_FoeTrail"), Gold, Line,
			Vec2(128.0f, 78.0f), Vec2(515.0f, 20.0f), 2, 1.0f, EProgressBarFillType::RightToLeft);
		MakeFlatProgressBar(Tree, FoePanel, TEXT("PB_Foe"), Vermilion, Transparent,
			Vec2(128.0f, 78.0f), Vec2(515.0f, 20.0f), 3, 1.0f, EProgressBarFillType::RightToLeft);

		MakeText(Tree, FoePanel, TEXT("Txt_FoeStateBadges"), TEXT("[五品妖王]"), FontSizeMicro, InkDim,
			Vec2(128.0f, 114.0f), Vec2(177.0f, 28.0f), 2);
		MakeText(Tree, FoePanel, TEXT("Txt_FoeTag"), TEXT("攻 2,350 / 速 275 / 怒 0%"), FontSizeMicro, InkMid,
			Vec2(308.0f, 114.0f), Vec2(335.0f, 28.0f), 2, ETextJustify::Right);

		UCanvasPanel* FoePetBadge = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_FoePetBadge"));
		AddToCanvas(FoePanel, FoePetBadge, Vec2(16.0f, 26.0f), Vec2(96.0f, 132.0f), 3);
		MakeCircleSurface(Tree, FoePetBadge, TEXT("Img_FoePetFrame"), 68.0f, CardSub, Vec2(14.0f, 14.0f), 1, Vermilion, HairlineWidth);
		MakeTexturedImage(Tree, FoePetBadge, TEXT("Img_FoePetAvatar"), TEXT("ui_ico_battle"), Vec2(20.0f, 20.0f), Vec2(56.0f, 56.0f), 2);
		MakeText(Tree, FoePetBadge, TEXT("Txt_FoePetName"), TEXT("白泽"), 11, InkMid,
			Vec2(4.0f, 90.0f), Vec2(88.0f, 24.0f), 2, ETextJustify::Center);
		FoePetBadge->SetVisibility(ESlateVisibility::Collapsed);

		//中央舞台区：招式横幅 + 兼容隐藏占位 + 伤害飘字
		UCanvasPanel* StagePanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_CombatStage"));
		AddToCanvas(Root, StagePanel, Vec2(180.0f, 240.0f), Vec2(2200.0f, 1000.0f), 12);

		const float BannerW = 864.0f;
		const float BannerH = 74.0f;
		UCanvasPanel* BannerPanel = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("Panel_SkillBanner"));
		AddToCanvas(StagePanel, BannerPanel, Vec2((2200.0f - BannerW) * 0.5f, 10.0f), Vec2(BannerW, BannerH), 20);
		MakePillSurface(Tree, BannerPanel, TEXT("Img_SkillBannerBg"), Green, Vec2(0.0f, 0.0f), Vec2(BannerW, BannerH), 0);
		MakePillLabel(Tree, BannerPanel, TEXT("BannerSeal"), TEXT("待战"), Vec2(28.0f, 19.0f), Vec2(84.0f, 36.0f), 2,
			Card, Green, FontSizeCaption);
		MakeText(Tree, BannerPanel, TEXT("Txt_SkillBanner"), TEXT("无名剑修 / 蓄势待发"), 26, FLinearColor::White,
			Vec2(126.0f, 15.0f), Vec2(BannerW - 154.0f, 44.0f), 2, ETextJustify::Center);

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

		UTextBlock* DmgText = MakeText(Tree, StagePanel, TEXT("Txt_Damage"), FString(), 44, Vermilion,
			Vec2(1260.0f, 240.0f), Vec2(620.0f, 80.0f), 28, ETextJustify::Center);
		DmgText->SetVisibility(ESlateVisibility::Collapsed);

		//底部控制栏
		const float DockHeight = 66.0f;
		const float DockTop = CanvasHeight - SafeMargin - DockHeight;

		MakeButton(Tree, Root, TEXT("Btn_Start"), TEXT("开始战斗"), Vec2(HudMargin, DockTop), Vec2(196.0f, DockHeight), 24, SkinVermilionSolid, 18);
		MakeButton(Tree, Root, TEXT("Btn_Pause"), TEXT("暂停"), Vec2(HudMargin + 214.0f, DockTop), Vec2(140.0f, DockHeight), 24, SkinCardGhost, FontSizeBody);
		MakeButton(Tree, Root, TEXT("Btn_Sp2"), TEXT("倍速 x1"), Vec2(HudMargin + 372.0f, DockTop), Vec2(160.0f, DockHeight), 24, SkinCardGhost, FontSizeBody);
		MakeButton(Tree, Root, TEXT("Btn_End"), TEXT("中止战斗"), Vec2(HudMargin + 550.0f, DockTop), Vec2(180.0f, DockHeight), 24, SkinDangerLight, FontSizeBody);
		MakeButton(Tree, Root, TEXT("Btn_BackToPrep"), TEXT("返回配装"), Vec2(HudMargin + 412.0f, DockTop), Vec2(180.0f, DockHeight), 24, SkinGoldLight, FontSizeBody);

		//右下角战报开关与可折叠战报卡
		MakeButton(Tree, Root, TEXT("Btn_LogToggle"), TEXT("战斗日志 (0)"),
			Vec2(CanvasWidth - HudMargin - 210.0f, DockTop), Vec2(210.0f, DockHeight), 24, SkinCardGhost, FontSizeBody);

		const float LogW = 684.0f;
		const float LogH = 446.0f;
		UCanvasPanel* LogContainer = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("LogPanel"));
		AddToCanvas(Root, LogContainer, Vec2(CanvasWidth - HudMargin - LogW, DockTop - GridGap - LogH), Vec2(LogW, LogH), 28);
		LogContainer->SetVisibility(ESlateVisibility::Collapsed);

		MakeCardSurface(Tree, LogContainer, TEXT("Bg_LogSheet"),
			Vec2(0.0f, 0.0f), Vec2(LogW, LogH), 0);
		MakePillLabel(Tree, LogContainer, TEXT("LogHdr"), TEXT("战报"), Vec2(CardPadding, 24.0f), Vec2(76.0f, 32.0f), 2,
			Green, FLinearColor::White, FontSizeMicro);
		MakeText(Tree, LogContainer, TEXT("Txt_LogTitle"), TEXT("战斗记录"), 18, Ink,
			Vec2(112.0f, 22.0f), Vec2(400.0f, 36.0f), 2);
		MakeButton(Tree, LogContainer, TEXT("Btn_LogClose"), TEXT("收起"),
			Vec2(LogW - CardPadding - 96.0f, 20.0f), Vec2(96.0f, 40.0f), 4, SkinCardGhost, 13);
		MakeText(Tree, LogContainer, TEXT("Txt_LogEmpty"), TEXT("开战后将在此记录每回合交锋详情"), FontSizeCaption, InkDim,
			Vec2(CardPadding, 84.0f), Vec2(LogW - CardPadding * 2.0f, 34.0f), 2);
		for (int32 LineIndex = 0; LineIndex < BattleLogLineCount; ++LineIndex)
		{
			const float LineY = 76.0f + LineIndex * 42.0f;
			MakeText(Tree, LogContainer, FString::Printf(TEXT("Txt_Log_%d"), LineIndex), FString(), FontSizeCaption, InkMid,
				Vec2(CardPadding, LineY), Vec2(LogW - CardPadding * 2.0f, 34.0f), 3);
		}

		//居中圆角结算弹窗
		UCanvasPanel* ResultOverlay = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("ResultOverlay"));
		AddToCanvas(Root, ResultOverlay, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 48);
		ResultOverlay->SetVisibility(ESlateVisibility::Collapsed);

		MakeFlatImage(Tree, ResultOverlay, TEXT("ResultMask"), Scrim, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);
		const float CardW = 720.0f;
		const float CardH = 440.0f;
		const float CardX = (CanvasWidth - CardW) * 0.5f;
		const float CardY = (CanvasHeight - CardH) * 0.5f;
		UCanvasPanel* ResultCard = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("ResultCard"));
		AddToCanvas(ResultOverlay, ResultCard, Vec2(CardX, CardY), Vec2(CardW, CardH), 2);
		MakeCardSurface(Tree, ResultCard, TEXT("Bg_ResultCard"),
			Vec2(0.0f, 0.0f), Vec2(CardW, CardH), 0);

		MakePillSurface(Tree, ResultCard, TEXT("ResultBadgeBg"), Green, Vec2((CardW - 140.0f) * 0.5f, 48.0f), Vec2(140.0f, 58.0f), 2);
		MakeText(Tree, ResultCard, TEXT("Txt_ResultBadge"), TEXT("大捷"), 26, FLinearColor::White,
			Vec2((CardW - 140.0f) * 0.5f, 56.0f), Vec2(140.0f, 42.0f), 3, ETextJustify::Center);
		MakeText(Tree, ResultCard, TEXT("Txt_ResultTitle"), TEXT("战斗胜利"), 32, Ink,
			Vec2(40.0f, 140.0f), Vec2(CardW - 80.0f, 60.0f), 3, ETextJustify::Center);
		MakeText(Tree, ResultCard, TEXT("Txt_ResultDetail"), TEXT("第 01 / 30 回合结算"), 17, InkMid,
			Vec2(40.0f, 214.0f), Vec2(CardW - 80.0f, 38.0f), 3, ETextJustify::Center);
		MakeButton(Tree, ResultCard, TEXT("Btn_Rematch"), TEXT("再战一场"),
			Vec2(142.0f, 306.0f), Vec2(226.0f, 68.0f), 4, SkinVermilionSolid, 18);
		MakeButton(Tree, ResultCard, TEXT("Btn_ResultClose"), TEXT("关闭弹窗"),
			Vec2(396.0f, 306.0f), Vec2(182.0f, 68.0f), 4, SkinCardGhost, 18);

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

	//***WBP_GM***//
	UCanvasPanel* MakeGMPage(UWidgetTree* Tree, UCanvasPanel* ParentPanel, int32 PageIndex, float PanelWidth)
	{
		UCanvasPanel* PageCanvas = CreateTreeWidget<UCanvasPanel>(Tree, FString::Printf(TEXT("Panel_Page_%d"), PageIndex));
		AddToCanvas(ParentPanel, PageCanvas, Vec2(32.0f, 196.0f), Vec2(PanelWidth - 64.0f, 1140.0f), 10);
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
				Vec2(NameWidth + KeyWidth + ValWidth + 30.0f, Y), Vec2(48.0f, RowHeight), 12, SkinCardGhost, FontSizeCaption);
		}

		const float NewRowY = TopOffset + 6 * (RowHeight + 10.0f) + 8.0f;
		MakeEditableBox(Tree, Page, TEXT("Ed_ANewName_T") + TeamTag, FString(), TEXT("新属性名"), Vec2(0.0f, NewRowY), Vec2(NameWidth, RowHeight), 12);
		MakeEditableBox(Tree, Page, TEXT("Ed_ANewKey_T") + TeamTag, FString(), TEXT("标识"), Vec2(NameWidth + 10.0f, NewRowY), Vec2(KeyWidth, RowHeight), 12);
		MakeEditableBox(Tree, Page, TEXT("Ed_ANewVal_T") + TeamTag, TEXT("0"), TEXT("数值"), Vec2(NameWidth + KeyWidth + 20.0f, NewRowY), Vec2(ValWidth, RowHeight), 12);
		MakeButton(Tree, Page, TEXT("Btn_AAdd_T") + TeamTag, TEXT("+添加"),
			Vec2(NameWidth + KeyWidth + ValWidth + 30.0f, NewRowY), Vec2(100.0f, RowHeight), 12, SkinGreenLight, FontSizeMicro);
	}

	void BuildGMTeamLoadout(UWidgetTree* Tree, UCanvasPanel* Page, int32 TeamIndex, float TopOffset)
	{
		const FString TeamTag = FString::FromInt(TeamIndex);
		MakeText(Tree, Page, TEXT("Txt_PetTitle_T") + TeamTag, TEXT("灵宠"), FontSizeCaption, Ink, Vec2(0.0f, TopOffset), Vec2(120.0f, 30.0f), 12);
		MakeEditableBox(Tree, Page, TEXT("Ed_PetName_T") + TeamTag, FString(), TEXT("灵宠 ID"), Vec2(0.0f, TopOffset + 34.0f), Vec2(240.0f, 44.0f), 12);
		MakeButton(Tree, Page, TEXT("Btn_PickPet_T") + TeamTag, TEXT("设置"), Vec2(256.0f, TopOffset + 34.0f), Vec2(100.0f, 44.0f), 12, SkinGreenLight, FontSizeMicro);

		const float OccTop = TopOffset + 104.0f;
		MakeText(Tree, Page, TEXT("Txt_KfTitle_T") + TeamTag, TEXT("功法"), FontSizeCaption, Ink, Vec2(0.0f, OccTop), Vec2(120.0f, 30.0f), 12);
		for (int32 SlotIndex = 0; SlotIndex < 3; ++SlotIndex)
		{
			const FString SlotTag = FString::FromInt(SlotIndex);
			MakeText(Tree, Page, TEXT("Txt_KfChip_T") + TeamTag + TEXT("_C") + SlotTag, FString(), FontSizeMicro, InkMid,
				Vec2(SlotIndex * 190.0f, OccTop + 34.0f), Vec2(140.0f, 28.0f), 12);
			MakeButton(Tree, Page, TEXT("Btn_KfDel_T") + TeamTag + TEXT("_C") + SlotTag, TEXT("×"),
				Vec2(SlotIndex * 190.0f + 144.0f, OccTop + 30.0f), Vec2(36.0f, 34.0f), 12, SkinCardGhost, FontSizeMicro);
		}
		MakeEditableBox(Tree, Page, TEXT("Ed_KfIn_T") + TeamTag, FString(), TEXT("功法 ID"), Vec2(0.0f, OccTop + 74.0f), Vec2(240.0f, 44.0f), 12);
		MakeButton(Tree, Page, TEXT("Btn_KfAdd_T") + TeamTag, TEXT("添加"), Vec2(256.0f, OccTop + 74.0f), Vec2(100.0f, 44.0f), 12, SkinGreenLight, FontSizeMicro);

		const float SkillTop = OccTop + 144.0f;
		MakeText(Tree, Page, TEXT("Txt_PwTitle_T") + TeamTag, TEXT("招式"), FontSizeCaption, Ink, Vec2(0.0f, SkillTop), Vec2(120.0f, 30.0f), 12);
		for (int32 SlotIndex = 0; SlotIndex < 3; ++SlotIndex)
		{
			const FString SlotTag = FString::FromInt(SlotIndex);
			MakeText(Tree, Page, TEXT("Txt_PwChip_T") + TeamTag + TEXT("_C") + SlotTag, FString(), FontSizeMicro, InkMid,
				Vec2(SlotIndex * 190.0f, SkillTop + 34.0f), Vec2(140.0f, 28.0f), 12);
			MakeButton(Tree, Page, TEXT("Btn_PwDel_T") + TeamTag + TEXT("_C") + SlotTag, TEXT("×"),
				Vec2(SlotIndex * 190.0f + 144.0f, SkillTop + 30.0f), Vec2(36.0f, 34.0f), 12, SkinCardGhost, FontSizeMicro);
		}
		MakeEditableBox(Tree, Page, TEXT("Ed_PwIn_T") + TeamTag, FString(), TEXT("招式 ID"), Vec2(0.0f, SkillTop + 74.0f), Vec2(240.0f, 44.0f), 12);
		MakeButton(Tree, Page, TEXT("Btn_PwAdd_T") + TeamTag, TEXT("添加"), Vec2(256.0f, SkillTop + 74.0f), Vec2(100.0f, 44.0f), 12, SkinGreenLight, FontSizeMicro);

		MakeButton(Tree, Page, TEXT("Btn_Apply_T") + TeamTag, TEXT("应用本页"), Vec2(0.0f, SkillTop + 140.0f), Vec2(180.0f, 52.0f), 14, SkinGreenSolid, FontSizeCaption);
	}

	bool BuildGM(UWidgetTree* Tree)
	{
		UCanvasPanel* RootCanvas = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("RootCanvas"));
		Tree->RootWidget = RootCanvas;

		//右上角避让Header与战斗EnemyCard的常驻小胶囊入口
		MakeButton(Tree, RootCanvas, TEXT("Btn_GMToggle"), TEXT("GM"),
			Vec2(CanvasWidth - SafeMargin - 96.0f, 12.0f), Vec2(96.0f, 40.0f), 30, SkinCardGhost, FontSizeMicro);

		UCanvasPanel* GMWindow = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("GMWindow"));
		AddToCanvas(RootCanvas, GMWindow, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 20);
		GMWindow->SetVisibility(ESlateVisibility::Collapsed);

		const float DrawerWidth = 720.0f;
		const float DrawerHeight = CanvasHeight - 68.0f;
		const float DrawerLeft = CanvasWidth - DrawerWidth - SafeMargin;
		MakeFlatImage(Tree, GMWindow, TEXT("GMMask"), Scrim, Vec2(0.0f, 0.0f), Vec2(CanvasWidth, CanvasHeight), 0);

		UCanvasPanel* Drawer = CreateTreeWidget<UCanvasPanel>(Tree, TEXT("GMDrawer"));
		AddToCanvas(GMWindow, Drawer, Vec2(DrawerLeft, 34.0f), Vec2(DrawerWidth, DrawerHeight), 2);
		MakeCardSurface(Tree, Drawer, TEXT("Bg_GMDrawer"),
			Vec2(0.0f, 0.0f), Vec2(DrawerWidth, DrawerHeight), 0);
		MakeFlatImage(Tree, Drawer, TEXT("GMPanel"), Transparent,
			Vec2(0.0f, 0.0f), Vec2(DrawerWidth, DrawerHeight), 0);

		MakeText(Tree, Drawer, TEXT("Txt_GMTitle"), TEXT("GM 调试卷"), FontSizeTitle, Ink, Vec2(32.0f, 30.0f), Vec2(400.0f, 42.0f), 3);
		MakeText(Tree, Drawer, TEXT("Txt_GMSub"), TEXT("编辑器调试专用 . 支持命令行与玩法指令"), FontSizeMicro, InkDim, Vec2(32.0f, 76.0f), Vec2(520.0f, 28.0f), 3);
		MakeButton(Tree, Drawer, TEXT("Btn_GMClose"), TEXT("×"), Vec2(DrawerWidth - 32.0f - 52.0f, 26.0f), Vec2(52.0f, 52.0f), 3, SkinCardGhost, FontSizeTitle);

		static const TCHAR* PageNames[4] = { TEXT("指令台"), TEXT("我方"), TEXT("敌方"), TEXT("进度") };
		const float TabWidth = (DrawerWidth - 64.0f - 36.0f) / 4.0f;
		for (int32 PageIndex = 0; PageIndex < 4; ++PageIndex)
		{
			UButton* TabBtn = MakeButton(Tree, Drawer, FString::Printf(TEXT("Btn_Page_%d"), PageIndex), PageNames[PageIndex],
				Vec2(32.0f + PageIndex * (TabWidth + 12.0f), 120.0f), Vec2(TabWidth, 52.0f), 3,
				PageIndex == 0 ? SkinGreenLight : SkinCardGhost, FontSizeCaption);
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
				Vec2(196.0f, 56.0f), 12, SkinGreenLight, FontSizeCaption);
			if (CommandButtons[Index].bHide)
			{
				CmdBtn->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		UTextBlock* CapLbl = MakeText(Tree, Page0, TEXT("Txt_CapLbl"), TEXT("回合上限"), FontSizeMicro, InkDim, Vec2(0.0f, 224.0f), Vec2(160.0f, 28.0f), 12);
		CapLbl->SetVisibility(ESlateVisibility::Collapsed);
		UComboBoxString* CmbRound = MakeComboBox(Tree, Page0, TEXT("Cmb_Round"), { TEXT("10"), TEXT("20"), TEXT("30") }, TEXT("30"), Vec2(0.0f, 256.0f), Vec2(180.0f, 48.0f), 12);
		CmbRound->SetVisibility(ESlateVisibility::Collapsed);

		MakeEditableBox(Tree, Page0, TEXT("Input_Command"), FString(), TEXT("输入已注册GM命令, 如 Default.PlayAnim idle1"),
			Vec2(0.0f, 84.0f), Vec2(500.0f, 54.0f), 12, FontSizeCaption);
		MakeButton(Tree, Page0, TEXT("Btn_Exec"), TEXT("执行"), Vec2(512.0f, 84.0f), Vec2(144.0f, 54.0f), 12, SkinGreenSolid, FontSizeCaption);
		for (int32 LineIndex = 0; LineIndex < 3; ++LineIndex)
		{
			MakeText(Tree, Page0, FString::Printf(TEXT("Txt_Gm_%d"), LineIndex), FString(), FontSizeCaption, InkMid,
				Vec2(0.0f, 166.0f + LineIndex * 42.0f), Vec2(DrawerWidth - 64.0f, 36.0f), 12);
		}

		UCanvasPanel* Page1 = MakeGMPage(Tree, Drawer, 1, DrawerWidth);
		MakeText(Tree, Page1, TEXT("Txt_AttrTitle_T0"), TEXT("我方属性编辑"), FontSizeBody, Ink, Vec2(0.0f, 0.0f), Vec2(320.0f, 36.0f), 12);
		BuildGMTeamAttributes(Tree, Page1, 0, 44.0f);
		BuildGMTeamLoadout(Tree, Page1, 0, 440.0f);

		UCanvasPanel* Page2 = MakeGMPage(Tree, Drawer, 2, DrawerWidth);
		MakeText(Tree, Page2, TEXT("Txt_AttrTitle_T1"), TEXT("敌方属性编辑"), FontSizeBody, Ink, Vec2(0.0f, 0.0f), Vec2(320.0f, 36.0f), 12);
		BuildGMTeamAttributes(Tree, Page2, 1, 44.0f);
		BuildGMTeamLoadout(Tree, Page2, 1, 440.0f);

		UCanvasPanel* Page3 = MakeGMPage(Tree, Drawer, 3, DrawerWidth);
		MakeButton(Tree, Page3, TEXT("Btn_Give_Stone"), TEXT("灵石 +10000"), Vec2(0.0f, 0.0f), Vec2(240.0f, 56.0f), 12, SkinCardGhost, FontSizeCaption);
		MakeButton(Tree, Page3, TEXT("Btn_Give_Core"), TEXT("妖丹 +50"), Vec2(0.0f, 72.0f), Vec2(240.0f, 56.0f), 12, SkinCardGhost, FontSizeCaption);
		MakeButton(Tree, Page3, TEXT("Btn_Give_Cultivation"), TEXT("修为 +50%"), Vec2(0.0f, 144.0f), Vec2(240.0f, 56.0f), 12, SkinCardGhost, FontSizeCaption);
		MakeButton(Tree, Page3, TEXT("Btn_GM_Secret"), TEXT("秘境 +1 层"), Vec2(0.0f, 216.0f), Vec2(240.0f, 56.0f), 12, SkinCardGhost, FontSizeCaption);
		MakeButton(Tree, Page3, TEXT("Btn_ResetProgress"), TEXT("重置进度"), Vec2(0.0f, 288.0f), Vec2(240.0f, 56.0f), 12, SkinDangerLight, FontSizeCaption);
		MakeText(Tree, Page3, TEXT("Txt_Progress"), TEXT("养成数据层未实装"), FontSizeCaption, InkDim, Vec2(0.0f, 368.0f), Vec2(DrawerWidth - 64.0f, 32.0f), 12);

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
	ImportAllSfx();

	static const TCHAR* Targets[] = {
		TEXT("/Game/UserWidget/Main/WBP_MainShell.WBP_MainShell"),
		TEXT("/Game/UserWidget/Battle/WBP_BattleHUD.WBP_BattleHUD"),
		TEXT("/Game/UserWidget/Dev/WBP_GM.WBP_GM"),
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
		else if (AssetName == TEXT("WBP_XunDaoHud"))
		{
			bBuilt = BuildXunDaoHud(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_XunDaoGacha"))
		{
			bBuilt = BuildXunDaoGacha(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_XunDaoEquip"))
		{
			bBuilt = BuildXunDaoEquip(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_XunDaoSkill"))
		{
			bBuilt = BuildXunDaoSkill(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_XunDaoArt"))
		{
			bBuilt = BuildXunDaoArt(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_XunDaoPet"))
		{
			bBuilt = BuildXunDaoPet(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_XunDaoMonsterDetail"))
		{
			bBuilt = BuildXunDaoMonsterDetail(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_XunDaoBattleReport"))
		{
			bBuilt = BuildXunDaoBattleReport(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_XunDaoEquipDecision"))
		{
			bBuilt = BuildXunDaoEquipDecision(WidgetTree);
		}
		else if (AssetName == TEXT("WBP_XunDaoMail"))
		{
			bBuilt = BuildXunDaoMail(WidgetTree);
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
		if (!bHasUnLuaInterface && UnLuaInterfaceClass && !AssetName.StartsWith(TEXT("WBP_XunDao")))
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
