#include "Gameplay/Lobby/CleanSoftTissueLobbyWidget.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/UI/CleanSoftTissueUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Gameplay/Lobby/CleanSoftTissueScenarioLobby.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/SlateTypes.h"

namespace CleanSoftTissueLobbyWidgetPrivate
{
	namespace UiStyle = CleanSoftTissueUIStyle;

	constexpr float DesignWidth = UiStyle::CanvasWidth;
	constexpr float DesignHeight = UiStyle::CanvasHeight;

	//6张T-019正式大厅PNG路径常量（相对Game/Content）
	const TCHAR* PngLogoTitle = TEXT("Art/ui/ui_logo_title.png");
	const TCHAR* PngGameIcon = TEXT("Art/ui/ui_game_icon.png");
	const TCHAR* PngIcoSettings = TEXT("Art/ui/ui_ico_settings.png");
	const TCHAR* PngIcoAnnouncement = TEXT("Art/ui/ui_ico_announcement.png");
	const TCHAR* PngIcoAbout = TEXT("Art/ui/ui_ico_about.png");
	const TCHAR* PngIcoQuit = TEXT("Art/ui/ui_ico_quit.png");

	UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Child, FVector2D Pos, FVector2D Size, int32 ZOrder = 1)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Child);
		if (Slot)
		{
			Slot->SetPosition(Pos);
			Slot->SetSize(Size);
			Slot->SetZOrder(ZOrder);
		}
		return Slot;
	}

	UImage* AddSurface(UWidgetTree* Tree, UCanvasPanel* Canvas, const FSlateBrush& Brush, FVector2D Pos, FVector2D Size, int32 ZOrder)
	{
		UImage* Img = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		Img->SetBrush(Brush);
		Img->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Place(Canvas, Img, Pos, Size, ZOrder);
		return Img;
	}

	UImage* AddHairline(UWidgetTree* Tree, UCanvasPanel* Canvas, FVector2D Pos, FVector2D Size, int32 ZOrder)
	{
		return AddSurface(Tree, Canvas, UiStyle::MakeRoundedBrush(UiStyle::Line, 0.0f), Pos, Size, ZOrder);
	}

	UTextBlock* AddLabel(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Text, int32 FontSize, const FLinearColor& Color,
		FVector2D Pos, FVector2D Size, int32 ZOrder = 2, ETextJustify::Type Justify = ETextJustify::Left, bool bWrap = false)
	{
		UTextBlock* Txt = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Txt->SetText(FText::FromString(Text));
		FSlateFontInfo FontInfo = Txt->GetFont();
		FontInfo.Size = FontSize;
		Txt->SetFont(FontInfo);
		Txt->SetColorAndOpacity(FSlateColor(Color));
		Txt->SetJustification(Justify);
		Txt->SetAutoWrapText(bWrap);
		Txt->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Place(Canvas, Txt, Pos, Size, ZOrder);
		return Txt;
	}

	UTextBlock* AddCenteredLabel(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Text, int32 FontSize, const FLinearColor& Color,
		FVector2D Pos, FVector2D Size, int32 ZOrder = 2, ETextJustify::Type Justify = ETextJustify::Center, bool bWrap = false)
	{
		const float TextHeight = bWrap ? Size.Y : FontSize * 1.4f;
		const float TextY = Pos.Y + FMath::Max(0.0f, (Size.Y - TextHeight) * 0.5f);
		return AddLabel(Tree, Canvas, Text, FontSize, Color, FVector2D(Pos.X, TextY), FVector2D(Size.X, TextHeight), ZOrder, Justify, bWrap);
	}

	UTextBlock* MakeText(UWidgetTree* Tree, const FString& Text, int32 FontSize, const FLinearColor& Color,
		ETextJustify::Type Justify = ETextJustify::Left, bool bWrap = false)
	{
		UTextBlock* Txt = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Txt->SetText(FText::FromString(Text));
		FSlateFontInfo FontInfo = Txt->GetFont();
		FontInfo.Size = FontSize;
		Txt->SetFont(FontInfo);
		Txt->SetColorAndOpacity(FSlateColor(Color));
		Txt->SetJustification(Justify);
		Txt->SetAutoWrapText(bWrap);
		Txt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Txt;
	}

	void ApplyPillButtonStyle(UButton* Btn, float Height, const FLinearColor& NormalFill, const FLinearColor& HoverFill,
		const FLinearColor& PressFill, const FLinearColor& NormalOutline = UiStyle::Transparent, float OutlineWidth = 0.0f,
		const FLinearColor& HoverOutline = UiStyle::Transparent, const FLinearColor& PressOutline = UiStyle::Transparent)
	{
		if (!Btn)
		{
			return;
		}
		const FLinearColor EffectiveHoverOutline = (HoverOutline.A > 0.0f) ? HoverOutline : NormalOutline;
		const FLinearColor EffectivePressOutline = (PressOutline.A > 0.0f) ? PressOutline : EffectiveHoverOutline;
		const float PressOutlineWidth = (OutlineWidth > 0.0f) ? FMath::Max(OutlineWidth, UiStyle::EmphasisWidth) : 0.0f;

		FButtonStyle ButtonStyle = Btn->GetStyle();
		ButtonStyle.Normal = UiStyle::MakePillBrush(NormalFill, Height, NormalOutline, OutlineWidth);
		ButtonStyle.Hovered = UiStyle::MakePillBrush(HoverFill, Height, EffectiveHoverOutline, OutlineWidth);
		ButtonStyle.Pressed = UiStyle::MakePillBrush(PressFill, Height, EffectivePressOutline, PressOutlineWidth);
		ButtonStyle.Disabled = UiStyle::MakePillBrush(UiStyle::CardSub, Height, UiStyle::Line, UiStyle::HairlineWidth);
		ButtonStyle.NormalPadding = FMargin(0.0f);
		ButtonStyle.PressedPadding = FMargin(0.0f);
		Btn->SetStyle(ButtonStyle);
	}

	UButton* AddPillButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, int32 FontSize,
		const FLinearColor& NormalFill, const FLinearColor& HoverFill, const FLinearColor& PressFill, const FLinearColor& TextColor,
		FVector2D Pos, FVector2D Size, int32 ZOrder = 4,
		const FLinearColor& NormalOutline = UiStyle::Transparent, float OutlineWidth = 0.0f,
		const FLinearColor& HoverOutline = UiStyle::Transparent, const FLinearColor& PressOutline = UiStyle::Transparent,
		UTextBlock** OutLabel = nullptr)
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		ApplyPillButtonStyle(Btn, Size.Y, NormalFill, HoverFill, PressFill, NormalOutline, OutlineWidth, HoverOutline, PressOutline);

		UTextBlock* Txt = MakeText(Tree, Label, FontSize, TextColor, ETextJustify::Center, false);
		Btn->AddChild(Txt);
		if (UButtonSlot* BtnSlot = Cast<UButtonSlot>(Txt->Slot))
		{
			BtnSlot->SetHorizontalAlignment(HAlign_Center);
			BtnSlot->SetVerticalAlignment(VAlign_Center);
		}
		if (OutLabel)
		{
			*OutLabel = Txt;
		}
		Place(Canvas, Btn, Pos, Size, ZOrder);
		return Btn;
	}

	//带左侧PNG小图标的胶囊按钮（加载失败时自动折叠图标保持居中纯文本）
	UButton* AddIconPillButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, const TCHAR* IconPngPath,
		int32 FontSize, const FLinearColor& NormalFill, const FLinearColor& HoverFill, const FLinearColor& PressFill,
		const FLinearColor& TextColor, FVector2D Pos, FVector2D Size, int32 ZOrder,
		const FLinearColor& NormalOutline, float OutlineWidth, const FLinearColor& HoverOutline, const FLinearColor& PressOutline)
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		ApplyPillButtonStyle(Btn, Size.Y, NormalFill, HoverFill, PressFill, NormalOutline, OutlineWidth, HoverOutline, PressOutline);

		UHorizontalBox* HBox = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		HBox->SetVisibility(ESlateVisibility::HitTestInvisible);
		Btn->AddChild(HBox);
		if (UButtonSlot* BtnSlot = Cast<UButtonSlot>(HBox->Slot))
		{
			BtnSlot->SetHorizontalAlignment(HAlign_Center);
			BtnSlot->SetVerticalAlignment(VAlign_Center);
		}

		USizeBox* IconBox = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		IconBox->SetWidthOverride(32.0f);
		IconBox->SetHeightOverride(32.0f);
		IconBox->SetVisibility(ESlateVisibility::HitTestInvisible);

		UImage* IconImg = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		IconImg->SetVisibility(ESlateVisibility::HitTestInvisible);
		const bool bIconLoaded = FCleanSoftTissueLobbySettingsHelper::LoadPngFirstToImage(IconImg, IconPngPath);
		if (bIconLoaded)
		{
			IconBox->AddChild(IconImg);
			if (UHorizontalBoxSlot* IconSlot = HBox->AddChildToHorizontalBox(IconBox))
			{
				IconSlot->SetVerticalAlignment(VAlign_Center);
				IconSlot->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));
			}
		}

		UTextBlock* Txt = MakeText(Tree, Label, FontSize, TextColor, ETextJustify::Center, false);
		if (UHorizontalBoxSlot* TextSlot = HBox->AddChildToHorizontalBox(Txt))
		{
			TextSlot->SetVerticalAlignment(VAlign_Center);
		}

		Place(Canvas, Btn, Pos, Size, ZOrder);
		return Btn;
	}

	UButton* MakeFlowPillButton(UWidgetTree* Tree, const FString& Label, int32 FontSize, float Width, float Height,
		const FLinearColor& NormalFill, const FLinearColor& HoverFill, const FLinearColor& PressFill, const FLinearColor& TextColor,
		const FLinearColor& NormalOutline, float OutlineWidth, const FLinearColor& HoverOutline, TObjectPtr<UTextBlock>* OutLabel = nullptr)
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		ApplyPillButtonStyle(Btn, Height, NormalFill, HoverFill, PressFill, NormalOutline, OutlineWidth, HoverOutline, HoverOutline);

		UTextBlock* Txt = MakeText(Tree, Label, FontSize, TextColor, ETextJustify::Center, false);
		Btn->AddChild(Txt);
		if (UButtonSlot* BtnSlot = Cast<UButtonSlot>(Txt->Slot))
		{
			BtnSlot->SetHorizontalAlignment(HAlign_Center);
			BtnSlot->SetVerticalAlignment(VAlign_Center);
		}
		if (OutLabel)
		{
			*OutLabel = Txt;
		}
		return Btn;
	}

	void ApplySegmentedButtonSelection(UButton* Btn, UTextBlock* Label, float Height, bool bSelected, bool bEnabled = true)
	{
		if (!Btn)
		{
			return;
		}
		Btn->SetIsEnabled(bEnabled);
		if (!bEnabled)
		{
			ApplyPillButtonStyle(Btn, Height, UiStyle::CardSub, UiStyle::CardSub, UiStyle::CardSub, UiStyle::Line, UiStyle::HairlineWidth);
			if (Label)
			{
				Label->SetColorAndOpacity(FSlateColor(UiStyle::InkDim));
			}
			return;
		}

		if (bSelected)
		{
			ApplyPillButtonStyle(Btn, Height, UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress, UiStyle::Green, UiStyle::HairlineWidth);
			if (Label)
			{
				Label->SetColorAndOpacity(FSlateColor(UiStyle::Card));
			}
		}
		else
		{
			ApplyPillButtonStyle(Btn, Height, UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine,
				UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, UiStyle::Green);
			if (Label)
			{
				Label->SetColorAndOpacity(FSlateColor(UiStyle::InkMid));
			}
		}
	}

	//构建统一弹窗外壳（全屏防穿透遮罩 + 居中卡片 + 标题栏 + 关闭按钮 + 分隔线）
	struct FModalShellResult
	{
		UCanvasPanel* OverlayRoot = nullptr;
		UCanvasPanel* CardCanvas = nullptr;
		UButton* ScrimButton = nullptr;
		UButton* CloseButton = nullptr;
	};

	FModalShellResult BuildModalShell(UWidgetTree* Tree, UCanvasPanel* ParentCanvas, const FString& Title,
		FVector2D CardSize, int32 ZOrder, bool bIncludeCloseButton = true)
	{
		FModalShellResult Result;

		UCanvasPanel* Overlay = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(ParentCanvas, Overlay, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), ZOrder);
		Overlay->SetVisibility(ESlateVisibility::Collapsed);
		Result.OverlayRoot = Overlay;

		UButton* ScrimBtn = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle ScrimStyle = ScrimBtn->GetStyle();
		const FSlateBrush ScrimBrush = UiStyle::MakeRoundedBrush(UiStyle::Scrim, 0.0f);
		ScrimStyle.Normal = ScrimBrush;
		ScrimStyle.Hovered = ScrimBrush;
		ScrimStyle.Pressed = ScrimBrush;
		ScrimBtn->SetStyle(ScrimStyle);
		Place(Overlay, ScrimBtn, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);
		Result.ScrimButton = ScrimBtn;

		const FVector2D CardPos((DesignWidth - CardSize.X) * 0.5f, (DesignHeight - CardSize.Y) * 0.5f);
		UCanvasPanel* CardCanvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(Overlay, CardCanvas, CardPos, CardSize, 2);
		Result.CardCanvas = CardCanvas;

		//Visible阻挡点击穿透至ScrimButton
		UImage* CardBg = AddSurface(Tree, CardCanvas, UiStyle::MakeCardBrush(), FVector2D(0.0f, 0.0f), CardSize, 0);
		CardBg->SetVisibility(ESlateVisibility::Visible);

		AddLabel(Tree, CardCanvas, Title, UiStyle::FontSizeHero, UiStyle::Ink,
			FVector2D(48.0f, 34.0f), FVector2D(CardSize.X - 240.0f, 48.0f), 2);

		if (bIncludeCloseButton)
		{
			Result.CloseButton = AddPillButton(Tree, CardCanvas, TEXT("关闭"), UiStyle::FontSizeBody,
				UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
				FVector2D(CardSize.X - 48.0f - 140.0f, 28.0f), FVector2D(140.0f, 56.0f), 4,
				UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, UiStyle::Green);
		}

		AddHairline(Tree, CardCanvas, FVector2D(48.0f, 108.0f), FVector2D(CardSize.X - 96.0f, UiStyle::HairlineWidth), 2);
		return Result;
	}

	//创建设置面板单行SubCard容器并返回右侧控件承载HorizontalBox
	UHorizontalBox* AddSettingsRowCard(UWidgetTree* Tree, UScrollBox* ScrollBox, const FString& Title, const FString& Desc, TObjectPtr<UTextBlock>* OutDescText = nullptr)
	{
		USizeBox* RowSizeBox = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		RowSizeBox->SetHeightOverride(104.0f);

		UBorder* RowBorder = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		RowBorder->SetBrush(UiStyle::MakeSubCardBrush());
		RowBorder->SetPadding(FMargin(28.0f, 16.0f, 28.0f, 16.0f));
		RowSizeBox->AddChild(RowBorder);

		UHorizontalBox* RowHBox = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		RowBorder->AddChild(RowHBox);

		UVerticalBox* LeftVBox = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UHorizontalBoxSlot* LeftSlot = RowHBox->AddChildToHorizontalBox(LeftVBox))
		{
			LeftSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			LeftSlot->SetVerticalAlignment(VAlign_Center);
		}

		UTextBlock* TitleTxt = MakeText(Tree, Title, UiStyle::FontSizeTitle, UiStyle::Ink);
		LeftVBox->AddChildToVerticalBox(TitleTxt);

		UTextBlock* DescTxt = MakeText(Tree, Desc, UiStyle::FontSizeCaption, UiStyle::InkDim);
		if (UVerticalBoxSlot* DescSlot = LeftVBox->AddChildToVerticalBox(DescTxt))
		{
			DescSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
		}
		if (OutDescText)
		{
			*OutDescText = DescTxt;
		}

		UHorizontalBox* RightHBox = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UHorizontalBoxSlot* RightSlot = RowHBox->AddChildToHorizontalBox(RightHBox))
		{
			RightSlot->SetVerticalAlignment(VAlign_Center);
		}

		if (UScrollBoxSlot* ScrollSlot = Cast<UScrollBoxSlot>(ScrollBox->AddChild(RowSizeBox)))
		{
			ScrollSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, UiStyle::GridGap));
		}
		return RightHBox;
	}

	void AddSizedButtonToHBox(UWidgetTree* Tree, UHorizontalBox* HBox, UButton* Btn, float Width, float Height, float LeftPadding = 0.0f)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height);
		Box->AddChild(Btn);
		if (UHorizontalBoxSlot* Slot = HBox->AddChildToHorizontalBox(Box))
		{
			Slot->SetVerticalAlignment(VAlign_Center);
			Slot->SetPadding(FMargin(LeftPadding, 0.0f, 0.0f, 0.0f));
		}
	}
}

//*******************************************************************代理转发*******************************************************************//
//绑定宿主与条目下标
void UCleanSoftTissueLobbyIndexButtonProxy::Initialize(UCleanSoftTissueLobbyWidget* InOwner, int32 InIndex)
{
	OwnerWidget = InOwner;
	ItemIndex = InIndex;
}

//转发按钮点击至宿主指定下标
void UCleanSoftTissueLobbyIndexButtonProxy::HandleClicked()
{
	if (UCleanSoftTissueLobbyWidget* Host = OwnerWidget.Get())
	{
		Host->SelectAnnouncementByIndex(ItemIndex);
	}
}
//*******************************************************************代理转发*******************************************************************//


//*******************************************************************生命周期*******************************************************************//
//按青岚Bento规范构建纯标题大厅控件树
TSharedRef<SWidget> UCleanSoftTissueLobbyWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildWidgetTree();
	}
	return Super::RebuildWidget();
}

//绑定按钮回调并初始化版本与公告角标
void UCleanSoftTissueLobbyWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	bQuitRequested = false;
	ActiveModal = EActiveModal::None;

	if (BtnStartGame) { BtnStartGame->OnClicked.RemoveAll(this); BtnStartGame->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickStartGame); }
	if (BtnSettings) { BtnSettings->OnClicked.RemoveAll(this); BtnSettings->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickOpenSettings); }
	if (BtnAnnouncements) { BtnAnnouncements->OnClicked.RemoveAll(this); BtnAnnouncements->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickOpenAnnouncements); }
	if (BtnAbout) { BtnAbout->OnClicked.RemoveAll(this); BtnAbout->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickOpenAbout); }
	if (BtnQuitGame) { BtnQuitGame->OnClicked.RemoveAll(this); BtnQuitGame->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickOpenQuitConfirm); }

	if (BtnSettingsScrim) { BtnSettingsScrim->OnClicked.RemoveAll(this); BtnSettingsScrim->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSettingsCancel); }
	if (BtnSettingsClose) { BtnSettingsClose->OnClicked.RemoveAll(this); BtnSettingsClose->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSettingsCancel); }
	if (BtnSettingsCancel) { BtnSettingsCancel->OnClicked.RemoveAll(this); BtnSettingsCancel->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSettingsCancel); }
	if (BtnSettingsResetDefaults) { BtnSettingsResetDefaults->OnClicked.RemoveAll(this); BtnSettingsResetDefaults->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSettingsResetDefaults); }
	if (BtnSettingsApplySave) { BtnSettingsApplySave->OnClicked.RemoveAll(this); BtnSettingsApplySave->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSettingsApplySave); }

	if (BtnMasterVolDec) { BtnMasterVolDec->OnClicked.RemoveAll(this); BtnMasterVolDec->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickMasterVolDec); }
	if (BtnMasterVolInc) { BtnMasterVolInc->OnClicked.RemoveAll(this); BtnMasterVolInc->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickMasterVolInc); }
	if (BtnMuteToggle) { BtnMuteToggle->OnClicked.RemoveAll(this); BtnMuteToggle->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickMuteToggle); }
	if (BtnBgmVolDec) { BtnBgmVolDec->OnClicked.RemoveAll(this); BtnBgmVolDec->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickBgmVolDec); }
	if (BtnBgmVolInc) { BtnBgmVolInc->OnClicked.RemoveAll(this); BtnBgmVolInc->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickBgmVolInc); }
	if (BtnSfxVolDec) { BtnSfxVolDec->OnClicked.RemoveAll(this); BtnSfxVolDec->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSfxVolDec); }
	if (BtnSfxVolInc) { BtnSfxVolInc->OnClicked.RemoveAll(this); BtnSfxVolInc->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSfxVolInc); }

	if (BtnWindowModeFullscreen) { BtnWindowModeFullscreen->OnClicked.RemoveAll(this); BtnWindowModeFullscreen->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickWindowModeFullscreen); }
	if (BtnWindowModeBorderless) { BtnWindowModeBorderless->OnClicked.RemoveAll(this); BtnWindowModeBorderless->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickWindowModeBorderless); }
	if (BtnWindowModeWindowed) { BtnWindowModeWindowed->OnClicked.RemoveAll(this); BtnWindowModeWindowed->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickWindowModeWindowed); }

	if (BtnResolution0) { BtnResolution0->OnClicked.RemoveAll(this); BtnResolution0->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickResolution0); }
	if (BtnResolution1) { BtnResolution1->OnClicked.RemoveAll(this); BtnResolution1->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickResolution1); }
	if (BtnResolution2) { BtnResolution2->OnClicked.RemoveAll(this); BtnResolution2->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickResolution2); }
	if (BtnResolution3) { BtnResolution3->OnClicked.RemoveAll(this); BtnResolution3->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickResolution3); }

	if (BtnVSyncToggle) { BtnVSyncToggle->OnClicked.RemoveAll(this); BtnVSyncToggle->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickVSyncToggle); }
	if (BtnFps30) { BtnFps30->OnClicked.RemoveAll(this); BtnFps30->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickFps30); }
	if (BtnFps60) { BtnFps60->OnClicked.RemoveAll(this); BtnFps60->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickFps60); }
	if (BtnFps120) { BtnFps120->OnClicked.RemoveAll(this); BtnFps120->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickFps120); }
	if (BtnFpsUnlimited) { BtnFpsUnlimited->OnClicked.RemoveAll(this); BtnFpsUnlimited->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickFpsUnlimited); }

	if (BtnAnnouncementScrim) { BtnAnnouncementScrim->OnClicked.RemoveAll(this); BtnAnnouncementScrim->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCloseActiveModal); }
	if (BtnAnnouncementClose) { BtnAnnouncementClose->OnClicked.RemoveAll(this); BtnAnnouncementClose->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCloseActiveModal); }
	if (BtnAnnouncementFooterClose) { BtnAnnouncementFooterClose->OnClicked.RemoveAll(this); BtnAnnouncementFooterClose->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCloseActiveModal); }

	if (BtnAboutScrim) { BtnAboutScrim->OnClicked.RemoveAll(this); BtnAboutScrim->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCloseActiveModal); }
	if (BtnAboutClose) { BtnAboutClose->OnClicked.RemoveAll(this); BtnAboutClose->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCloseActiveModal); }
	if (BtnAboutFooterClose) { BtnAboutFooterClose->OnClicked.RemoveAll(this); BtnAboutFooterClose->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCloseActiveModal); }

	if (BtnQuitScrim) { BtnQuitScrim->OnClicked.RemoveAll(this); BtnQuitScrim->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCloseActiveModal); }
	if (BtnQuitCancel) { BtnQuitCancel->OnClicked.RemoveAll(this); BtnQuitCancel->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCloseActiveModal); }
	if (BtnQuitConfirm) { BtnQuitConfirm->OnClicked.RemoveAll(this); BtnQuitConfirm->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickConfirmQuitGame); }

	//刷新版本号与关于面板构建信息
	const FString VersionBadge = FCleanSoftTissueLobbySettingsHelper::GetFormattedVersionBadge();
	if (TxtVersionTag)
	{
		TxtVersionTag->SetText(FText::FromString(VersionBadge));
	}
	if (TxtAboutVersionLine)
	{
		const FString ConfigTag = FCleanSoftTissueLobbySettingsHelper::GetBuildConfigurationTag();
		const FString EngineSummary = ConfigTag.IsEmpty()
			? TEXT("Unreal Engine 5.8")
			: FString::Printf(TEXT("Unreal Engine 5.8 (%s)"), *ConfigTag);
		TxtAboutVersionLine->SetText(FText::FromString(FString::Printf(
			TEXT("版本：%s  |  %s"), *FCleanSoftTissueLobbySettingsHelper::GetProjectVersionText(), *EngineSummary)));
	}

	//检测是否有置顶公告以决定公告按钮右上角朱砂提醒点
	LoadedAnnouncements = FCleanSoftTissueLobbySettingsHelper::LoadAnnouncements();
	bool bHasPinnedAnnouncement = false;
	for (const FCleanSoftTissueAnnouncementItem& Item : LoadedAnnouncements)
	{
		if (Item.bPinned)
		{
			bHasPinnedAnnouncement = true;
			break;
		}
	}
	if (ImgAnnouncementDot)
	{
		ImgAnnouncementDot->SetVisibility((bHasPinnedAnnouncement && !bAnnouncementVisited)
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}

	CloseActiveModal(false);
}

//解绑全部按钮回调并清理代理引用
void UCleanSoftTissueLobbyWidget::NativeDestruct()
{
	ClearAnnouncementListBindings();

	UButton* AllButtons[] = {
		BtnStartGame, BtnSettings, BtnAnnouncements, BtnAbout, BtnQuitGame,
		BtnSettingsScrim, BtnSettingsClose, BtnSettingsCancel, BtnSettingsResetDefaults, BtnSettingsApplySave,
		BtnMasterVolDec, BtnMasterVolInc, BtnMuteToggle, BtnBgmVolDec, BtnBgmVolInc, BtnSfxVolDec, BtnSfxVolInc,
		BtnWindowModeFullscreen, BtnWindowModeBorderless, BtnWindowModeWindowed,
		BtnResolution0, BtnResolution1, BtnResolution2, BtnResolution3,
		BtnVSyncToggle, BtnFps30, BtnFps60, BtnFps120, BtnFpsUnlimited,
		BtnAnnouncementScrim, BtnAnnouncementClose, BtnAnnouncementFooterClose,
		BtnAboutScrim, BtnAboutClose, BtnAboutFooterClose,
		BtnQuitScrim, BtnQuitCancel, BtnQuitConfirm
	};
	for (UButton* Button : AllButtons)
	{
		if (Button)
		{
			Button->OnClicked.RemoveAll(this);
		}
	}

	Super::NativeDestruct();
}

//支持Esc键关闭当前打开的弹窗
FReply UCleanSoftTissueLobbyWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape && ActiveModal != EActiveModal::None)
	{
		CloseActiveModal(true);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************界面构建*******************************************************************//
//构建2560x1440标题大厅及4个互斥轻量弹窗
void UCleanSoftTissueLobbyWidget::BuildWidgetTree()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = RootCanvas;

	//全屏宣纸暖白底色
	UImage* FullBg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FullBg->SetBrush(UiStyle::MakeRoundedBrush(UiStyle::CanvasColor, 0.0f));
	FullBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(FullBg))
	{
		BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		BgSlot->SetOffsets(FMargin(0.0f));
		BgSlot->SetZOrder(0);
	}

	//等比缩放容器，统一适配1920x1080/1280x720等任意窗口尺寸
	UScaleBox* ScaleBox = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
	ScaleBox->SetStretch(EStretch::ScaleToFit);
	if (UCanvasPanelSlot* ScaleSlot = RootCanvas->AddChildToCanvas(ScaleBox))
	{
		ScaleSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		ScaleSlot->SetOffsets(FMargin(0.0f));
		ScaleSlot->SetZOrder(1);
	}

	USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	SizeBox->SetWidthOverride(DesignWidth);
	SizeBox->SetHeightOverride(DesignHeight);
	ScaleBox->AddChild(SizeBox);

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	SizeBox->AddChild(Canvas);

	BuildTitleLayer(Canvas);
	BuildSettingsModal(Canvas);
	BuildAnnouncementModal(Canvas);
	BuildAboutModal(Canvas);
	BuildQuitConfirmModal(Canvas);
}

//构建非对称左文右画纯标题大厅层
void UCleanSoftTissueLobbyWidget::BuildTitleLayer(UCanvasPanel* Canvas)
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;

	//1. 全屏青绿山水背景图
	UImage* ImgTitleBg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgTitleBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (FCleanSoftTissueLobbySettingsHelper::LoadAssetFirstToImage(ImgTitleBg,
		TEXT("/Game/Art/ui/ui_bg_qianli.ui_bg_qianli"), TEXT("Art/ui/ui_bg_qianli.png")))
	{
		ImgTitleBg->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, 0.85f));
	}
	else
	{
		ImgTitleBg->SetBrush(UiStyle::MakeRoundedBrush(UiStyle::CanvasColor, 0.0f));
	}
	Place(Canvas, ImgTitleBg, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);

	//2. 左侧柔光托底卡片
	AddSurface(WidgetTree, Canvas,
		UiStyle::MakeRoundedBrush(FLinearColor(0.96f, 0.95f, 0.92f, 0.78f), UiStyle::CardRadius, UiStyle::Line, UiStyle::HairlineWidth),
		FVector2D(53.0f, 107.0f), FVector2D(827.0f, 1226.0f), 1);

	//3. 品牌游戏图标（ui_game_icon.png，缺失时兜底ui_seal_frame + 论剑文字）
	ImgGameIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgGameIcon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	const bool bLoadedGameIcon = FCleanSoftTissueLobbySettingsHelper::LoadPngFirstToImage(ImgGameIcon, PngGameIcon);
	if (!bLoadedGameIcon)
	{
		if (!FCleanSoftTissueLobbySettingsHelper::LoadAssetFirstToImage(ImgGameIcon,
			TEXT("/Game/Art/ui/ui_seal_frame.ui_seal_frame"), TEXT("Art/ui/ui_seal_frame.png")))
		{
			ImgGameIcon->SetBrush(UiStyle::MakeCircleBrush(96.0f, UiStyle::Vermilion));
		}
	}
	Place(Canvas, ImgGameIcon, FVector2D(128.0f, 168.0f), FVector2D(96.0f, 96.0f), 2);

	TxtBrandSealFallback = AddCenteredLabel(WidgetTree, Canvas, TEXT("论剑"), UiStyle::FontSizeTitle, UiStyle::Vermilion,
		FVector2D(128.0f, 168.0f), FVector2D(96.0f, 96.0f), 3);
	TxtBrandSealFallback->SetVisibility(bLoadedGameIcon ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);

	TxtGameSubtitle = AddLabel(WidgetTree, Canvas, TEXT("青岚水墨 · 轻联网策略对弈"), UiStyle::FontSizeBody, UiStyle::InkMid,
		FVector2D(244.0f, 202.0f), FVector2D(564.0f, 36.0f), 3);

	//4. 游戏主标题Logo图（ui_logo_title.png 1024x320 -> 680x212 保持3.2:1比例；缺失回退纯文本标题）
	ImgGameLogo = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgGameLogo->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	const bool bLoadedLogoTitle = FCleanSoftTissueLobbySettingsHelper::LoadPngFirstToImage(ImgGameLogo, PngLogoTitle);
	Place(Canvas, ImgGameLogo, FVector2D(128.0f, 282.0f), FVector2D(680.0f, 212.0f), 3);
	ImgGameLogo->SetVisibility(bLoadedLogoTitle ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	TxtGameTitleFallback = AddLabel(WidgetTree, Canvas, TEXT("清风剑域 · 灵宠论剑"), 48, UiStyle::Ink,
		FVector2D(128.0f, 328.0f), FVector2D(680.0f, 86.0f), 3);
	TxtGameTitleFallback->SetVisibility(bLoadedLogoTitle ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);

	AddHairline(WidgetTree, Canvas, FVector2D(128.0f, 514.0f), FVector2D(680.0f, UiStyle::HairlineWidth), 3);

	//5. 主CTA「开始游戏」与2x2次级功能组（接入4枚96x96图标）
	BtnStartGame = AddPillButton(WidgetTree, Canvas, TEXT("开始游戏"), UiStyle::FontSizeHero,
		UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress, UiStyle::Card,
		FVector2D(128.0f, 560.0f), FVector2D(680.0f, 90.0f), 4);

	BtnSettings = AddIconPillButton(WidgetTree, Canvas, TEXT("设置"), PngIcoSettings, UiStyle::FontSizeTitle,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(128.0f, 688.0f), FVector2D(327.0f, 70.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, UiStyle::Green);

	BtnAnnouncements = AddIconPillButton(WidgetTree, Canvas, TEXT("公告"), PngIcoAnnouncement, UiStyle::FontSizeTitle,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(481.0f, 688.0f), FVector2D(327.0f, 70.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, UiStyle::Green);

	ImgAnnouncementDot = AddSurface(WidgetTree, Canvas, UiStyle::MakeCircleBrush(16.0f, UiStyle::Vermilion),
		FVector2D(481.0f + 327.0f - 22.0f, 688.0f + 6.0f), FVector2D(16.0f, 16.0f), 5);
	ImgAnnouncementDot->SetVisibility(ESlateVisibility::Collapsed);

	BtnAbout = AddIconPillButton(WidgetTree, Canvas, TEXT("关于"), PngIcoAbout, UiStyle::FontSizeTitle,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(128.0f, 784.0f), FVector2D(327.0f, 70.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, UiStyle::Green);

	BtnQuitGame = AddIconPillButton(WidgetTree, Canvas, TEXT("退出游戏"), PngIcoQuit, UiStyle::FontSizeTitle,
		UiStyle::Card, UiStyle::VermilionLight, UiStyle::VermilionLight, UiStyle::Vermilion,
		FVector2D(481.0f, 784.0f), FVector2D(327.0f, 70.0f), 4,
		UiStyle::Vermilion, UiStyle::HairlineWidth, UiStyle::VermilionHover, UiStyle::Vermilion);

	//6. 版本号角标
	TxtVersionTag = AddLabel(WidgetTree, Canvas, TEXT("v0.1.0-alpha"), UiStyle::FontSizeCaption, UiStyle::InkDim,
		FVector2D(128.0f, 1243.0f), FVector2D(680.0f, 32.0f), 3);

	//7. 右区主视觉禅意圆相与人宠静帧（均不超原生512x512）
	UImage* ImgEnsoStage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgEnsoStage->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (FCleanSoftTissueLobbySettingsHelper::LoadAssetFirstToImage(ImgEnsoStage,
		TEXT("/Game/Art/ui/ui_enso_stage.ui_enso_stage"), TEXT("Art/ui/ui_enso_stage.png")))
	{
		Place(Canvas, ImgEnsoStage, FVector2D(1240.0f, 280.0f), FVector2D(880.0f, 880.0f), 2);
	}

	UImage* ImgHeroKeyArt = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgHeroKeyArt->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (FCleanSoftTissueLobbySettingsHelper::LoadPngFirstToImage(ImgHeroKeyArt, TEXT("Art/frames/players/140501/idle/0000.png")))
	{
		Place(Canvas, ImgHeroKeyArt, FVector2D(1387.0f, 440.0f), FVector2D(480.0f, 480.0f), 3);
	}

	UImage* ImgPetKeyArt = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgPetKeyArt->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (FCleanSoftTissueLobbySettingsHelper::LoadPngFirstToImage(ImgPetKeyArt, TEXT("Art/frames/pets/111001/stand/0000.png")))
	{
		Place(Canvas, ImgPetKeyArt, FVector2D(1760.0f, 667.0f), FVector2D(280.0f, 280.0f), 4);
	}

	AddLabel(WidgetTree, Canvas, TEXT("© 2026 CleanSoftTissue. All Rights Reserved."), UiStyle::FontSizeMicro, UiStyle::InkDim,
		FVector2D(1840.0f, 1360.0f), FVector2D(667.0f, 32.0f), 3, ETextJustify::Right);
}

//构建设置轻量弹窗
void UCleanSoftTissueLobbyWidget::BuildSettingsModal(UCanvasPanel* Canvas)
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;

	const FVector2D CardSize(1280.0f, 880.0f);
	const FModalShellResult Shell = BuildModalShell(WidgetTree, Canvas, TEXT("游戏设置"), CardSize, 70, true);
	PanelSettingsModal = Shell.OverlayRoot;
	BtnSettingsScrim = Shell.ScrimButton;
	BtnSettingsClose = Shell.CloseButton;

	UScrollBox* BodyScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Place(Shell.CardCanvas, BodyScroll, FVector2D(48.0f, 128.0f), FVector2D(1184.0f, 612.0f), 3);

	//1. 主音量
	{
		UHorizontalBox* Right = AddSettingsRowCard(WidgetTree, BodyScroll, TEXT("主音量"), TEXT("调节全局输出音量，即时生效"));
		BtnMasterVolDec = MakeFlowPillButton(WidgetTree, TEXT("-"), UiStyle::FontSizeTitle, 56.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
		AddSizedButtonToHBox(WidgetTree, Right, BtnMasterVolDec, 56.0f, 52.0f);

		USizeBox* ValBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ValBox->SetWidthOverride(92.0f);
		TxtMasterVolValue = MakeText(WidgetTree, TEXT("80%"), UiStyle::FontSizeTitle, UiStyle::Ink, ETextJustify::Center);
		ValBox->AddChild(TxtMasterVolValue);
		if (UHorizontalBoxSlot* ValSlot = Right->AddChildToHorizontalBox(ValBox))
		{
			ValSlot->SetVerticalAlignment(VAlign_Center);
			ValSlot->SetPadding(FMargin(8.0f, 0.0f, 8.0f, 0.0f));
		}

		BtnMasterVolInc = MakeFlowPillButton(WidgetTree, TEXT("+"), UiStyle::FontSizeTitle, 56.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
		AddSizedButtonToHBox(WidgetTree, Right, BtnMasterVolInc, 56.0f, 52.0f);

		BtnMuteToggle = MakeFlowPillButton(WidgetTree, TEXT("已开启"), UiStyle::FontSizeBody, 116.0f, 52.0f,
			UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::GreenLine, UiStyle::Green,
			UiStyle::Green, UiStyle::HairlineWidth, UiStyle::Green, &TxtMuteToggleLabel);
		AddSizedButtonToHBox(WidgetTree, Right, BtnMuteToggle, 116.0f, 52.0f, 16.0f);
	}

	//2. 背景音乐
	{
		UHorizontalBox* Right = AddSettingsRowCard(WidgetTree, BodyScroll, TEXT("背景音乐"), TEXT("持久化保存背景音乐音量偏好"));
		BtnBgmVolDec = MakeFlowPillButton(WidgetTree, TEXT("-"), UiStyle::FontSizeTitle, 56.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
		AddSizedButtonToHBox(WidgetTree, Right, BtnBgmVolDec, 56.0f, 52.0f);

		USizeBox* ValBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ValBox->SetWidthOverride(92.0f);
		TxtBgmVolValue = MakeText(WidgetTree, TEXT("80%"), UiStyle::FontSizeTitle, UiStyle::Ink, ETextJustify::Center);
		ValBox->AddChild(TxtBgmVolValue);
		if (UHorizontalBoxSlot* ValSlot = Right->AddChildToHorizontalBox(ValBox))
		{
			ValSlot->SetVerticalAlignment(VAlign_Center);
			ValSlot->SetPadding(FMargin(8.0f, 0.0f, 8.0f, 0.0f));
		}

		BtnBgmVolInc = MakeFlowPillButton(WidgetTree, TEXT("+"), UiStyle::FontSizeTitle, 56.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
		AddSizedButtonToHBox(WidgetTree, Right, BtnBgmVolInc, 56.0f, 52.0f);
	}

	//3. 战斗音效
	{
		UHorizontalBox* Right = AddSettingsRowCard(WidgetTree, BodyScroll, TEXT("战斗音效"), TEXT("持久化保存技能与界面音效音量偏好"));
		BtnSfxVolDec = MakeFlowPillButton(WidgetTree, TEXT("-"), UiStyle::FontSizeTitle, 56.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
		AddSizedButtonToHBox(WidgetTree, Right, BtnSfxVolDec, 56.0f, 52.0f);

		USizeBox* ValBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ValBox->SetWidthOverride(92.0f);
		TxtSfxVolValue = MakeText(WidgetTree, TEXT("80%"), UiStyle::FontSizeTitle, UiStyle::Ink, ETextJustify::Center);
		ValBox->AddChild(TxtSfxVolValue);
		if (UHorizontalBoxSlot* ValSlot = Right->AddChildToHorizontalBox(ValBox))
		{
			ValSlot->SetVerticalAlignment(VAlign_Center);
			ValSlot->SetPadding(FMargin(8.0f, 0.0f, 8.0f, 0.0f));
		}

		BtnSfxVolInc = MakeFlowPillButton(WidgetTree, TEXT("+"), UiStyle::FontSizeTitle, 56.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
		AddSizedButtonToHBox(WidgetTree, Right, BtnSfxVolInc, 56.0f, 52.0f);
	}

	//4. 显示模式
	{
		UHorizontalBox* Right = AddSettingsRowCard(WidgetTree, BodyScroll, TEXT("窗口模式"), TEXT("切换全屏、无边框窗口或窗口化显示"));
		BtnWindowModeFullscreen = MakeFlowPillButton(WidgetTree, TEXT("全屏"), UiStyle::FontSizeBody, 128.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtWindowModeFullscreen);
		AddSizedButtonToHBox(WidgetTree, Right, BtnWindowModeFullscreen, 128.0f, 52.0f);

		BtnWindowModeBorderless = MakeFlowPillButton(WidgetTree, TEXT("无边框窗口"), UiStyle::FontSizeBody, 168.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtWindowModeBorderless);
		AddSizedButtonToHBox(WidgetTree, Right, BtnWindowModeBorderless, 168.0f, 52.0f, 12.0f);

		BtnWindowModeWindowed = MakeFlowPillButton(WidgetTree, TEXT("窗口化"), UiStyle::FontSizeBody, 128.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtWindowModeWindowed);
		AddSizedButtonToHBox(WidgetTree, Right, BtnWindowModeWindowed, 128.0f, 52.0f, 12.0f);
	}

	//5. 分辨率（窗口化时可编辑，其余模式显示跟随桌面）
	{
		UHorizontalBox* Right = AddSettingsRowCard(WidgetTree, BodyScroll, TEXT("分辨率"), TEXT("仅窗口化模式可调，其余模式跟随桌面"), &TxtResolutionHint);
		BtnResolution0 = MakeFlowPillButton(WidgetTree, TEXT("1280×720"), UiStyle::FontSizeCaption, 138.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtResolution0);
		AddSizedButtonToHBox(WidgetTree, Right, BtnResolution0, 138.0f, 52.0f);

		BtnResolution1 = MakeFlowPillButton(WidgetTree, TEXT("1600×900"), UiStyle::FontSizeCaption, 138.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtResolution1);
		AddSizedButtonToHBox(WidgetTree, Right, BtnResolution1, 138.0f, 52.0f, 10.0f);

		BtnResolution2 = MakeFlowPillButton(WidgetTree, TEXT("1920×1080"), UiStyle::FontSizeCaption, 146.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtResolution2);
		AddSizedButtonToHBox(WidgetTree, Right, BtnResolution2, 146.0f, 52.0f, 10.0f);

		BtnResolution3 = MakeFlowPillButton(WidgetTree, TEXT("2560×1440"), UiStyle::FontSizeCaption, 146.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtResolution3);
		AddSizedButtonToHBox(WidgetTree, Right, BtnResolution3, 146.0f, 52.0f, 10.0f);
	}

	//6. 垂直同步
	{
		UHorizontalBox* Right = AddSettingsRowCard(WidgetTree, BodyScroll, TEXT("垂直同步"), TEXT("防止画面撕裂，建议保持开启"));
		BtnVSyncToggle = MakeFlowPillButton(WidgetTree, TEXT("已开启"), UiStyle::FontSizeBody, 148.0f, 52.0f,
			UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress, UiStyle::Card,
			UiStyle::Green, UiStyle::HairlineWidth, UiStyle::Green, &TxtVSyncLabel);
		AddSizedButtonToHBox(WidgetTree, Right, BtnVSyncToggle, 148.0f, 52.0f);
	}

	//7. 帧率上限
	{
		UHorizontalBox* Right = AddSettingsRowCard(WidgetTree, BodyScroll, TEXT("帧率上限"), TEXT("控制渲染帧率以平衡流畅度与功耗"));
		BtnFps30 = MakeFlowPillButton(WidgetTree, TEXT("30 FPS"), UiStyle::FontSizeBody, 120.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtFps30);
		AddSizedButtonToHBox(WidgetTree, Right, BtnFps30, 120.0f, 52.0f);

		BtnFps60 = MakeFlowPillButton(WidgetTree, TEXT("60 FPS"), UiStyle::FontSizeBody, 120.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtFps60);
		AddSizedButtonToHBox(WidgetTree, Right, BtnFps60, 120.0f, 52.0f, 10.0f);

		BtnFps120 = MakeFlowPillButton(WidgetTree, TEXT("120 FPS"), UiStyle::FontSizeBody, 126.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtFps120);
		AddSizedButtonToHBox(WidgetTree, Right, BtnFps120, 126.0f, 52.0f, 10.0f);

		BtnFpsUnlimited = MakeFlowPillButton(WidgetTree, TEXT("不限"), UiStyle::FontSizeBody, 110.0f, 52.0f,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::InkMid, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, &TxtFpsUnlimited);
		AddSizedButtonToHBox(WidgetTree, Right, BtnFpsUnlimited, 110.0f, 52.0f, 10.0f);
	}

	//PIE降级提示
	TxtPieDisplayHint = MakeText(WidgetTree, TEXT("提示：窗口模式与分辨率在独立客户端中完整生效（当前编辑器PIE内仅落盘不强切视口）。"),
		UiStyle::FontSizeCaption, UiStyle::GoldText, ETextJustify::Left, true);
	if (UScrollBoxSlot* HintSlot = Cast<UScrollBoxSlot>(BodyScroll->AddChild(TxtPieDisplayHint)))
	{
		HintSlot->SetPadding(FMargin(8.0f, 4.0f, 8.0f, 12.0f));
	}
	TxtPieDisplayHint->SetVisibility(ESlateVisibility::Collapsed);

	//底栏
	AddHairline(WidgetTree, Shell.CardCanvas, FVector2D(48.0f, 756.0f), FVector2D(CardSize.X - 96.0f, UiStyle::HairlineWidth), 2);

	BtnSettingsResetDefaults = AddPillButton(WidgetTree, Shell.CardCanvas, TEXT("恢复默认"), UiStyle::FontSizeBody,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(48.0f, 786.0f), FVector2D(180.0f, 64.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, UiStyle::Green);

	TxtSettingsToast = AddCenteredLabel(WidgetTree, Shell.CardCanvas, TEXT(""), UiStyle::FontSizeBody, UiStyle::Green,
		FVector2D(248.0f, 786.0f), FVector2D(520.0f, 64.0f), 3, ETextJustify::Left);

	BtnSettingsCancel = AddPillButton(WidgetTree, Shell.CardCanvas, TEXT("取消"), UiStyle::FontSizeBody,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(CardSize.X - 48.0f - 220.0f - 16.0f - 160.0f, 786.0f), FVector2D(160.0f, 64.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, UiStyle::Green);

	BtnSettingsApplySave = AddPillButton(WidgetTree, Shell.CardCanvas, TEXT("应用并保存"), UiStyle::FontSizeBody,
		UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress, UiStyle::Card,
		FVector2D(CardSize.X - 48.0f - 220.0f, 786.0f), FVector2D(220.0f, 64.0f), 4);
}

//构建公告轻量弹窗
void UCleanSoftTissueLobbyWidget::BuildAnnouncementModal(UCanvasPanel* Canvas)
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;

	const FVector2D CardSize(1280.0f, 880.0f);
	const FModalShellResult Shell = BuildModalShell(WidgetTree, Canvas, TEXT("游戏公告"), CardSize, 70, true);
	PanelAnnouncementModal = Shell.OverlayRoot;
	BtnAnnouncementScrim = Shell.ScrimButton;
	BtnAnnouncementClose = Shell.CloseButton;

	//左侧条目列表（宽412，高612）
	AddSurface(WidgetTree, Shell.CardCanvas, UiStyle::MakeSubCardBrush(), FVector2D(48.0f, 128.0f), FVector2D(412.0f, 612.0f), 2);
	ScrollAnnouncementList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Place(Shell.CardCanvas, ScrollAnnouncementList, FVector2D(64.0f, 144.0f), FVector2D(380.0f, 580.0f), 3);

	TxtAnnouncementListEmpty = AddCenteredLabel(WidgetTree, Shell.CardCanvas, TEXT("暂无公告条目"), UiStyle::FontSizeBody, UiStyle::InkDim,
		FVector2D(64.0f, 360.0f), FVector2D(380.0f, 64.0f), 4, ETextJustify::Center, true);
	TxtAnnouncementListEmpty->SetVisibility(ESlateVisibility::Collapsed);

	//右侧正文阅读区（宽756，高612）
	AddSurface(WidgetTree, Shell.CardCanvas, UiStyle::MakeSubCardBrush(), FVector2D(476.0f, 128.0f), FVector2D(756.0f, 612.0f), 2);
	TxtAnnouncementBadge = AddLabel(WidgetTree, Shell.CardCanvas, TEXT(""), UiStyle::FontSizeCaption, UiStyle::Green,
		FVector2D(508.0f, 154.0f), FVector2D(692.0f, 30.0f), 3);
	TxtAnnouncementTitle = AddLabel(WidgetTree, Shell.CardCanvas, TEXT(""), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(508.0f, 190.0f), FVector2D(692.0f, 72.0f), 3, ETextJustify::Left, true);
	AddHairline(WidgetTree, Shell.CardCanvas, FVector2D(508.0f, 272.0f), FVector2D(692.0f, UiStyle::HairlineWidth), 3);

	ScrollAnnouncementBody = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Place(Shell.CardCanvas, ScrollAnnouncementBody, FVector2D(508.0f, 290.0f), FVector2D(692.0f, 430.0f), 3);
	TxtAnnouncementBody = MakeText(WidgetTree, TEXT(""), UiStyle::FontSizeBody, UiStyle::InkMid, ETextJustify::Left, true);
	ScrollAnnouncementBody->AddChild(TxtAnnouncementBody);

	TxtAnnouncementEmptyBody = AddCenteredLabel(WidgetTree, Shell.CardCanvas, TEXT("暂无公告，敬请期待后续更新。"),
		UiStyle::FontSizeTitle, UiStyle::InkMid, FVector2D(508.0f, 340.0f), FVector2D(692.0f, 120.0f), 4, ETextJustify::Center, true);
	TxtAnnouncementEmptyBody->SetVisibility(ESlateVisibility::Collapsed);

	//底栏
	AddHairline(WidgetTree, Shell.CardCanvas, FVector2D(48.0f, 756.0f), FVector2D(CardSize.X - 96.0f, UiStyle::HairlineWidth), 2);
	BtnAnnouncementFooterClose = AddPillButton(WidgetTree, Shell.CardCanvas, TEXT("我知道了"), UiStyle::FontSizeBody,
		UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress, UiStyle::Card,
		FVector2D(CardSize.X - 48.0f - 200.0f, 786.0f), FVector2D(200.0f, 64.0f), 4);
}

//构建关于轻量弹窗
void UCleanSoftTissueLobbyWidget::BuildAboutModal(UCanvasPanel* Canvas)
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;

	const FVector2D CardSize(1280.0f, 880.0f);
	const FModalShellResult Shell = BuildModalShell(WidgetTree, Canvas, TEXT("关于游戏"), CardSize, 70, true);
	PanelAboutModal = Shell.OverlayRoot;
	BtnAboutScrim = Shell.ScrimButton;
	BtnAboutClose = Shell.CloseButton;

	UScrollBox* AboutScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Place(Shell.CardCanvas, AboutScroll, FVector2D(48.0f, 128.0f), FVector2D(1184.0f, 612.0f), 3);

	//顶部名片卡（MakeGreenCardBrush + ui_game_icon.png 128x128）
	{
		UBorder* HeroCard = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		HeroCard->SetBrush(UiStyle::MakeGreenCardBrush());
		HeroCard->SetPadding(FMargin(32.0f, 28.0f, 32.0f, 28.0f));

		UHorizontalBox* HeroHBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		HeroCard->AddChild(HeroHBox);

		USizeBox* IconSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		IconSizeBox->SetWidthOverride(128.0f);
		IconSizeBox->SetHeightOverride(128.0f);
		UImage* AboutIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		AboutIcon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (!FCleanSoftTissueLobbySettingsHelper::LoadPngFirstToImage(AboutIcon, PngGameIcon))
		{
			if (!FCleanSoftTissueLobbySettingsHelper::LoadAssetFirstToImage(AboutIcon,
				TEXT("/Game/Art/ui/ui_circle_frame_qinglu.ui_circle_frame_qinglu"), TEXT("Art/ui/ui_circle_frame_qinglu.png")))
			{
				AboutIcon->SetBrush(UiStyle::MakeCircleBrush(128.0f, UiStyle::Green));
			}
		}
		IconSizeBox->AddChild(AboutIcon);
		if (UHorizontalBoxSlot* IconSlot = HeroHBox->AddChildToHorizontalBox(IconSizeBox))
		{
			IconSlot->SetVerticalAlignment(VAlign_Center);
			IconSlot->SetPadding(FMargin(0.0f, 0.0f, 28.0f, 0.0f));
		}

		UVerticalBox* InfoVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UHorizontalBoxSlot* InfoSlot = HeroHBox->AddChildToHorizontalBox(InfoVBox))
		{
			InfoSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			InfoSlot->SetVerticalAlignment(VAlign_Center);
		}

		InfoVBox->AddChildToVerticalBox(MakeText(WidgetTree, TEXT("清风剑域 · 灵宠论剑（CleanSoftTissue）"), UiStyle::FontSizeHero, UiStyle::Ink));

		TxtAboutVersionLine = MakeText(WidgetTree, TEXT("版本：v0.1.0-alpha  |  Unreal Engine 5.8"), UiStyle::FontSizeBody, UiStyle::Green);
		if (UVerticalBoxSlot* VerSlot = InfoVBox->AddChildToVerticalBox(TxtAboutVersionLine))
		{
			VerSlot->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 10.0f));
		}

		InfoVBox->AddChildToVerticalBox(MakeText(WidgetTree, TEXT("单人独立开发 · 轻联网 2D 修仙策略构筑对战游戏。"), UiStyle::FontSizeBody, UiStyle::InkMid, ETextJustify::Left, true));

		if (UScrollBoxSlot* CardSlot = Cast<UScrollBoxSlot>(AboutScroll->AddChild(HeroCard)))
		{
			CardSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, UiStyle::GridGap));
		}
	}

	//中部信息卡1：制作与技术鸣谢
	{
		UBorder* TechCard = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		TechCard->SetBrush(UiStyle::MakeSubCardBrush());
		TechCard->SetPadding(FMargin(28.0f, 24.0f, 28.0f, 24.0f));

		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		TechCard->AddChild(VBox);
		VBox->AddChildToVerticalBox(MakeText(WidgetTree, TEXT("制作与技术鸣谢"), UiStyle::FontSizeTitle, UiStyle::Ink));

		UTextBlock* Body = MakeText(WidgetTree,
			TEXT("开发制作：CleanSoftTissue Studio（独立开发）\n引擎与框架：Unreal Engine 5.8 / UnLua / Spine2D Runtime\n联机服务端：Go + SQLite 权威轻服务端架构"),
			UiStyle::FontSizeBody, UiStyle::InkMid, ETextJustify::Left, true);
		if (UVerticalBoxSlot* BodySlot = VBox->AddChildToVerticalBox(Body))
		{
			BodySlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
		}

		if (UScrollBoxSlot* CardSlot = Cast<UScrollBoxSlot>(AboutScroll->AddChild(TechCard)))
		{
			CardSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, UiStyle::GridGap));
		}
	}

	//中部信息卡2：版权与版本声明
	{
		UBorder* LegalCard = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		LegalCard->SetBrush(UiStyle::MakeSubCardBrush());
		LegalCard->SetPadding(FMargin(28.0f, 24.0f, 28.0f, 24.0f));

		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		LegalCard->AddChild(VBox);
		VBox->AddChildToVerticalBox(MakeText(WidgetTree, TEXT("版权与测试说明"), UiStyle::FontSizeTitle, UiStyle::Ink));

		UTextBlock* Body = MakeText(WidgetTree,
			TEXT("本版本为纯本地只读关于信息页，离线亦可正常查看。\n© 2026 CleanSoftTissue. All Rights Reserved."),
			UiStyle::FontSizeBody, UiStyle::InkMid, ETextJustify::Left, true);
		if (UVerticalBoxSlot* BodySlot = VBox->AddChildToVerticalBox(Body))
		{
			BodySlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
		}

		if (UScrollBoxSlot* CardSlot = Cast<UScrollBoxSlot>(AboutScroll->AddChild(LegalCard)))
		{
			CardSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, UiStyle::GridGap));
		}
	}

	//底栏
	AddHairline(WidgetTree, Shell.CardCanvas, FVector2D(48.0f, 756.0f), FVector2D(CardSize.X - 96.0f, UiStyle::HairlineWidth), 2);
	BtnAboutFooterClose = AddPillButton(WidgetTree, Shell.CardCanvas, TEXT("关闭"), UiStyle::FontSizeBody,
		UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress, UiStyle::Card,
		FVector2D(CardSize.X - 48.0f - 180.0f, 786.0f), FVector2D(180.0f, 64.0f), 4);
}

//构建退出游戏二次确认弹窗
void UCleanSoftTissueLobbyWidget::BuildQuitConfirmModal(UCanvasPanel* Canvas)
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;

	const FVector2D CardSize(800.0f, 440.0f);
	const FModalShellResult Shell = BuildModalShell(WidgetTree, Canvas, TEXT("退出游戏"), CardSize, 80, false);
	PanelQuitConfirmModal = Shell.OverlayRoot;
	BtnQuitScrim = Shell.ScrimButton;

	AddLabel(WidgetTree, Shell.CardCanvas,
		TEXT("确认退出《清风剑域 · 灵宠论剑》吗？未完成的联机对局进度将保留在服务端，下次登录可继续。"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(48.0f, 148.0f), FVector2D(704.0f, 120.0f), 2, ETextJustify::Left, true);

	AddHairline(WidgetTree, Shell.CardCanvas, FVector2D(48.0f, 304.0f), FVector2D(704.0f, UiStyle::HairlineWidth), 2);

	BtnQuitCancel = AddPillButton(WidgetTree, Shell.CardCanvas, TEXT("取消"), UiStyle::FontSizeTitle,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(148.0f, 336.0f), FVector2D(240.0f, 68.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, UiStyle::Green);

	BtnQuitConfirm = AddPillButton(WidgetTree, Shell.CardCanvas, TEXT("确认退出"), UiStyle::FontSizeTitle,
		UiStyle::Vermilion, UiStyle::VermilionHover, UiStyle::Vermilion, UiStyle::Card,
		FVector2D(412.0f, 336.0f), FVector2D(240.0f, 68.0f), 4);
}
//*******************************************************************界面构建*******************************************************************//


//*******************************************************************弹窗管理*******************************************************************//
//互斥打开指定弹窗
void UCleanSoftTissueLobbyWidget::OpenModal(EActiveModal TargetModal)
{
	CloseActiveModal(true);

	ActiveModal = TargetModal;
	if (PanelSettingsModal)
	{
		PanelSettingsModal->SetVisibility(TargetModal == EActiveModal::Settings ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (PanelAnnouncementModal)
	{
		PanelAnnouncementModal->SetVisibility(TargetModal == EActiveModal::Announcements ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (PanelAboutModal)
	{
		PanelAboutModal->SetVisibility(TargetModal == EActiveModal::About ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (PanelQuitConfirmModal)
	{
		PanelQuitConfirmModal->SetVisibility(TargetModal == EActiveModal::QuitConfirm ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (TargetModal == EActiveModal::Settings)
	{
		AvailableResolutions = FCleanSoftTissueLobbySettingsHelper::GetAvailableResolutions();
		SavedSettingsSnapshot = FCleanSoftTissueLobbySettingsHelper::LoadCurrentSettings(AvailableResolutions);
		DraftSettings = SavedSettingsSnapshot;
		SetSettingsToast(TEXT(""));
		RefreshSettingsModalUI();
	}
	else if (TargetModal == EActiveModal::Announcements)
	{
		bAnnouncementVisited = true;
		if (ImgAnnouncementDot)
		{
			ImgAnnouncementDot->SetVisibility(ESlateVisibility::Collapsed);
		}
		ReloadAndPopulateAnnouncements();
	}

	SetKeyboardFocus();
}

//关闭当前弹窗并按需回滚未保存设置
void UCleanSoftTissueLobbyWidget::CloseActiveModal(bool bRollbackUnsavedSettings)
{
	if (ActiveModal == EActiveModal::Settings && bRollbackUnsavedSettings && DraftSettings != SavedSettingsSnapshot)
	{
		DraftSettings = SavedSettingsSnapshot;
		FCleanSoftTissueLobbySettingsHelper::ApplyAudioTransientVolume(GetWorld(), SavedSettingsSnapshot.MasterVolume, SavedSettingsSnapshot.bMuted);
	}

	ActiveModal = EActiveModal::None;
	if (PanelSettingsModal) PanelSettingsModal->SetVisibility(ESlateVisibility::Collapsed);
	if (PanelAnnouncementModal) PanelAnnouncementModal->SetVisibility(ESlateVisibility::Collapsed);
	if (PanelAboutModal) PanelAboutModal->SetVisibility(ESlateVisibility::Collapsed);
	if (PanelQuitConfirmModal) PanelQuitConfirmModal->SetVisibility(ESlateVisibility::Collapsed);
}

//按当前编辑态刷新设置面板全部数值与高亮态
void UCleanSoftTissueLobbyWidget::RefreshSettingsModalUI()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;

	if (TxtMasterVolValue)
	{
		TxtMasterVolValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), DraftSettings.MasterVolume)));
	}
	if (TxtBgmVolValue)
	{
		TxtBgmVolValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), DraftSettings.BgmVolume)));
	}
	if (TxtSfxVolValue)
	{
		TxtSfxVolValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), DraftSettings.SfxVolume)));
	}
	if (BtnMuteToggle && TxtMuteToggleLabel)
	{
		TxtMuteToggleLabel->SetText(FText::FromString(DraftSettings.bMuted ? TEXT("已静音") : TEXT("已开启")));
		if (DraftSettings.bMuted)
		{
			ApplyPillButtonStyle(BtnMuteToggle, 52.0f, UiStyle::VermilionLight, UiStyle::VermilionLight, UiStyle::VermilionLight,
				UiStyle::Vermilion, UiStyle::HairlineWidth, UiStyle::VermilionHover);
			TxtMuteToggleLabel->SetColorAndOpacity(FSlateColor(UiStyle::Vermilion));
		}
		else
		{
			ApplyPillButtonStyle(BtnMuteToggle, 52.0f, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::GreenLine,
				UiStyle::Green, UiStyle::HairlineWidth, UiStyle::Green);
			TxtMuteToggleLabel->SetColorAndOpacity(FSlateColor(UiStyle::Green));
		}
	}

	ApplySegmentedButtonSelection(BtnWindowModeFullscreen, TxtWindowModeFullscreen, 52.0f, DraftSettings.WindowMode == EWindowMode::Fullscreen);
	ApplySegmentedButtonSelection(BtnWindowModeBorderless, TxtWindowModeBorderless, 52.0f, DraftSettings.WindowMode == EWindowMode::WindowedFullscreen);
	ApplySegmentedButtonSelection(BtnWindowModeWindowed, TxtWindowModeWindowed, 52.0f, DraftSettings.WindowMode == EWindowMode::Windowed);

	const bool bWindowedMode = (DraftSettings.WindowMode == EWindowMode::Windowed);
	if (TxtResolutionHint)
	{
		TxtResolutionHint->SetText(FText::FromString(bWindowedMode
			? TEXT("选择窗口化分辨率预设档位（已按当前桌面自动过滤）")
			: TEXT("跟随桌面分辨率（切换至「窗口化」模式后可手动调节）")));
	}

	UButton* ResButtons[4] = { BtnResolution0, BtnResolution1, BtnResolution2, BtnResolution3 };
	UTextBlock* ResLabels[4] = { TxtResolution0, TxtResolution1, TxtResolution2, TxtResolution3 };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		if (!ResButtons[Index])
		{
			continue;
		}
		if (AvailableResolutions.IsValidIndex(Index))
		{
			const FIntPoint Res = AvailableResolutions[Index];
			if (UWidget* ParentBox = ResButtons[Index]->GetParent())
			{
				ParentBox->SetVisibility(ESlateVisibility::Visible);
			}
			if (ResLabels[Index])
			{
				ResLabels[Index]->SetText(FText::FromString(FString::Printf(TEXT("%d×%d"), Res.X, Res.Y)));
			}
			ApplySegmentedButtonSelection(ResButtons[Index], ResLabels[Index], 52.0f,
				bWindowedMode && (DraftSettings.Resolution == Res), bWindowedMode);
		}
		else if (UWidget* ParentBox = ResButtons[Index]->GetParent())
		{
			ParentBox->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (TxtVSyncLabel)
	{
		TxtVSyncLabel->SetText(FText::FromString(DraftSettings.bVSyncEnabled ? TEXT("已开启") : TEXT("已关闭")));
	}
	ApplySegmentedButtonSelection(BtnVSyncToggle, TxtVSyncLabel, 52.0f, DraftSettings.bVSyncEnabled);

	ApplySegmentedButtonSelection(BtnFps30, TxtFps30, 52.0f, FMath::IsNearlyEqual(DraftSettings.FrameRateLimit, 30.0f, 0.5f));
	ApplySegmentedButtonSelection(BtnFps60, TxtFps60, 52.0f, FMath::IsNearlyEqual(DraftSettings.FrameRateLimit, 60.0f, 0.5f));
	ApplySegmentedButtonSelection(BtnFps120, TxtFps120, 52.0f, FMath::IsNearlyEqual(DraftSettings.FrameRateLimit, 120.0f, 0.5f));
	ApplySegmentedButtonSelection(BtnFpsUnlimited, TxtFpsUnlimited, 52.0f, DraftSettings.FrameRateLimit <= 0.5f);

	if (TxtPieDisplayHint)
	{
		const bool bIsPie = GetWorld() && GetWorld()->IsPlayInEditor();
		TxtPieDisplayHint->SetVisibility(bIsPie ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

//加载Announcements.json并重建左侧条目列表
void UCleanSoftTissueLobbyWidget::ReloadAndPopulateAnnouncements()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;

	ClearAnnouncementListBindings();
	if (ScrollAnnouncementList)
	{
		ScrollAnnouncementList->ClearChildren();
	}

	LoadedAnnouncements = FCleanSoftTissueLobbySettingsHelper::LoadAnnouncements();
	SelectedAnnouncementIndex = 0;

	const bool bHasItems = LoadedAnnouncements.Num() > 0;
	if (TxtAnnouncementListEmpty)
	{
		TxtAnnouncementListEmpty->SetVisibility(bHasItems ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (TxtAnnouncementEmptyBody)
	{
		TxtAnnouncementEmptyBody->SetVisibility(bHasItems ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (ScrollAnnouncementBody)
	{
		ScrollAnnouncementBody->SetVisibility(bHasItems ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	if (!bHasItems || !ScrollAnnouncementList || !WidgetTree)
	{
		if (TxtAnnouncementBadge) TxtAnnouncementBadge->SetText(FText::GetEmpty());
		if (TxtAnnouncementTitle) TxtAnnouncementTitle->SetText(FText::GetEmpty());
		if (TxtAnnouncementBody) TxtAnnouncementBody->SetText(FText::GetEmpty());
		return;
	}

	for (int32 Index = 0; Index < LoadedAnnouncements.Num(); ++Index)
	{
		const FCleanSoftTissueAnnouncementItem& Item = LoadedAnnouncements[Index];

		UButton* RowBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle BtnStyle = RowBtn->GetStyle();
		const FSlateBrush ClearBrush = UiStyle::MakeRoundedBrush(UiStyle::Transparent, 0.0f);
		BtnStyle.Normal = ClearBrush;
		BtnStyle.Hovered = ClearBrush;
		BtnStyle.Pressed = ClearBrush;
		BtnStyle.NormalPadding = FMargin(0.0f);
		BtnStyle.PressedPadding = FMargin(0.0f);
		RowBtn->SetStyle(BtnStyle);

		USizeBox* RowSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		RowSize->SetMinDesiredHeight(112.0f);
		RowBtn->AddChild(RowSize);

		UCanvasPanel* RowCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		RowSize->AddChild(RowCanvas);

		UImage* RowBg = AddSurface(WidgetTree, RowCanvas, UiStyle::MakeCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(364.0f, 112.0f), 0);

		const FString MetaText = Item.bPinned
			? FString::Printf(TEXT("[置顶] [%s]  %s"), *Item.Tag, *Item.Date)
			: FString::Printf(TEXT("[%s]  %s"), *Item.Tag, *Item.Date);
		AddLabel(WidgetTree, RowCanvas, MetaText, UiStyle::FontSizeMicro, Item.bPinned ? UiStyle::GoldText : UiStyle::Green,
			FVector2D(16.0f, 12.0f), FVector2D(332.0f, 22.0f), 2);

		FString DisplayTitle = Item.Title;
		if (DisplayTitle.Len() > 24)
		{
			DisplayTitle = DisplayTitle.Left(23) + TEXT("…");
		}
		UTextBlock* TitleTxt = AddLabel(WidgetTree, RowCanvas, DisplayTitle, UiStyle::FontSizeBody, UiStyle::Ink,
			FVector2D(16.0f, 38.0f), FVector2D(332.0f, 28.0f), 2);

		const FString SummaryLine = Item.Summary.IsEmpty() ? Item.Body.Left(26) : Item.Summary;
		AddLabel(WidgetTree, RowCanvas, SummaryLine, UiStyle::FontSizeMicro, UiStyle::InkDim,
			FVector2D(16.0f, 72.0f), FVector2D(332.0f, 28.0f), 2);

		UCleanSoftTissueLobbyIndexButtonProxy* Proxy = NewObject<UCleanSoftTissueLobbyIndexButtonProxy>(this);
		Proxy->Initialize(this, Index);
		RowBtn->OnClicked.AddDynamic(Proxy, &UCleanSoftTissueLobbyIndexButtonProxy::HandleClicked);
		AnnouncementClickProxies.Add(Proxy);

		FAnnouncementRowRefs Refs;
		Refs.RowButton = RowBtn;
		Refs.RowBg = RowBg;
		Refs.TitleText = TitleTxt;
		AnnouncementRows.Add(Refs);

		if (UScrollBoxSlot* RowSlot = Cast<UScrollBoxSlot>(ScrollAnnouncementList->AddChild(RowBtn)))
		{
			RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
		}
	}

	RefreshAnnouncementSelectionUI();
}

//按当前选中公告刷新左右双栏显示
void UCleanSoftTissueLobbyWidget::RefreshAnnouncementSelectionUI()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;

	for (int32 Index = 0; Index < AnnouncementRows.Num(); ++Index)
	{
		const bool bSelected = (Index == SelectedAnnouncementIndex);
		if (AnnouncementRows[Index].RowBg)
		{
			AnnouncementRows[Index].RowBg->SetBrush(bSelected
				? UiStyle::MakeRoundedBrush(UiStyle::GreenLight, UiStyle::SubRadius, UiStyle::Green, UiStyle::EmphasisWidth)
				: UiStyle::MakeRoundedBrush(UiStyle::Card, UiStyle::SubRadius, UiStyle::Line, UiStyle::HairlineWidth));
		}
		if (AnnouncementRows[Index].TitleText)
		{
			AnnouncementRows[Index].TitleText->SetColorAndOpacity(FSlateColor(bSelected ? UiStyle::Green : UiStyle::Ink));
		}
	}

	if (!LoadedAnnouncements.IsValidIndex(SelectedAnnouncementIndex))
	{
		return;
	}

	const FCleanSoftTissueAnnouncementItem& Current = LoadedAnnouncements[SelectedAnnouncementIndex];
	if (TxtAnnouncementBadge)
	{
		const FString BadgeText = Current.bPinned
			? FString::Printf(TEXT("[置顶]  %s   |   发布日期：%s"), *Current.Tag, *Current.Date)
			: FString::Printf(TEXT("%s   |   发布日期：%s"), *Current.Tag, *Current.Date);
		TxtAnnouncementBadge->SetText(FText::FromString(BadgeText));
		TxtAnnouncementBadge->SetColorAndOpacity(FSlateColor(Current.bPinned ? UiStyle::GoldText : UiStyle::Green));
	}
	if (TxtAnnouncementTitle)
	{
		TxtAnnouncementTitle->SetText(FText::FromString(Current.Title));
	}
	if (TxtAnnouncementBody)
	{
		TxtAnnouncementBody->SetText(FText::FromString(Current.Body));
	}
	if (ScrollAnnouncementBody)
	{
		ScrollAnnouncementBody->ScrollToStart();
	}
}

//选中指定公告条目并刷新右侧正文
void UCleanSoftTissueLobbyWidget::SelectAnnouncementByIndex(int32 Index)
{
	if (!LoadedAnnouncements.IsValidIndex(Index))
	{
		return;
	}
	SelectedAnnouncementIndex = Index;
	RefreshAnnouncementSelectionUI();
}

//更新设置底栏反馈提示
void UCleanSoftTissueLobbyWidget::SetSettingsToast(const FString& Message, bool bIsError)
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;
	if (TxtSettingsToast)
	{
		TxtSettingsToast->SetText(FText::FromString(Message));
		TxtSettingsToast->SetColorAndOpacity(FSlateColor(bIsError ? UiStyle::Vermilion : UiStyle::Green));
	}
}

//解绑并清理动态公告条目按钮与代理
void UCleanSoftTissueLobbyWidget::ClearAnnouncementListBindings()
{
	for (const FAnnouncementRowRefs& Refs : AnnouncementRows)
	{
		if (Refs.RowButton)
		{
			Refs.RowButton->OnClicked.Clear();
		}
	}
	AnnouncementRows.Reset();
	AnnouncementClickProxies.Reset();
}
//*******************************************************************弹窗管理*******************************************************************//


//*******************************************************************标题大厅按钮回调*******************************************************************//
//进入独立玩法选择界面ModeHub
void UCleanSoftTissueLobbyWidget::OnClickStartGame()
{
	CloseActiveModal(true);
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->ShowModeHub();
	}
}

//打开设置弹窗
void UCleanSoftTissueLobbyWidget::OnClickOpenSettings()
{
	OpenModal(EActiveModal::Settings);
}

//打开公告弹窗
void UCleanSoftTissueLobbyWidget::OnClickOpenAnnouncements()
{
	OpenModal(EActiveModal::Announcements);
}

//打开关于弹窗
void UCleanSoftTissueLobbyWidget::OnClickOpenAbout()
{
	OpenModal(EActiveModal::About);
}

//打开退出二次确认弹窗
void UCleanSoftTissueLobbyWidget::OnClickOpenQuitConfirm()
{
	OpenModal(EActiveModal::QuitConfirm);
}

//关闭当前激活弹窗（含遮罩点击）
void UCleanSoftTissueLobbyWidget::OnClickCloseActiveModal()
{
	CloseActiveModal(true);
}
//*******************************************************************标题大厅按钮回调*******************************************************************//


//*******************************************************************设置弹窗按钮回调*******************************************************************//
void UCleanSoftTissueLobbyWidget::OnClickMasterVolDec()
{
	DraftSettings.MasterVolume = FMath::Clamp(DraftSettings.MasterVolume - 5, 0, 100);
	FCleanSoftTissueLobbySettingsHelper::ApplyAudioTransientVolume(GetWorld(), DraftSettings.MasterVolume, DraftSettings.bMuted);
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickMasterVolInc()
{
	DraftSettings.MasterVolume = FMath::Clamp(DraftSettings.MasterVolume + 5, 0, 100);
	FCleanSoftTissueLobbySettingsHelper::ApplyAudioTransientVolume(GetWorld(), DraftSettings.MasterVolume, DraftSettings.bMuted);
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickMuteToggle()
{
	DraftSettings.bMuted = !DraftSettings.bMuted;
	FCleanSoftTissueLobbySettingsHelper::ApplyAudioTransientVolume(GetWorld(), DraftSettings.MasterVolume, DraftSettings.bMuted);
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickBgmVolDec()
{
	DraftSettings.BgmVolume = FMath::Clamp(DraftSettings.BgmVolume - 5, 0, 100);
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickBgmVolInc()
{
	DraftSettings.BgmVolume = FMath::Clamp(DraftSettings.BgmVolume + 5, 0, 100);
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickSfxVolDec()
{
	DraftSettings.SfxVolume = FMath::Clamp(DraftSettings.SfxVolume - 5, 0, 100);
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickSfxVolInc()
{
	DraftSettings.SfxVolume = FMath::Clamp(DraftSettings.SfxVolume + 5, 0, 100);
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickWindowModeFullscreen()
{
	DraftSettings.WindowMode = EWindowMode::Fullscreen;
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickWindowModeBorderless()
{
	DraftSettings.WindowMode = EWindowMode::WindowedFullscreen;
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickWindowModeWindowed()
{
	DraftSettings.WindowMode = EWindowMode::Windowed;
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickResolution0() { HandleSelectResolutionIndex(0); }
void UCleanSoftTissueLobbyWidget::OnClickResolution1() { HandleSelectResolutionIndex(1); }
void UCleanSoftTissueLobbyWidget::OnClickResolution2() { HandleSelectResolutionIndex(2); }
void UCleanSoftTissueLobbyWidget::OnClickResolution3() { HandleSelectResolutionIndex(3); }

void UCleanSoftTissueLobbyWidget::HandleSelectResolutionIndex(int32 Index)
{
	if (DraftSettings.WindowMode != EWindowMode::Windowed || !AvailableResolutions.IsValidIndex(Index))
	{
		return;
	}
	DraftSettings.Resolution = AvailableResolutions[Index];
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickVSyncToggle()
{
	DraftSettings.bVSyncEnabled = !DraftSettings.bVSyncEnabled;
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickFps30()
{
	DraftSettings.FrameRateLimit = 30.0f;
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickFps60()
{
	DraftSettings.FrameRateLimit = 60.0f;
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickFps120()
{
	DraftSettings.FrameRateLimit = 120.0f;
	RefreshSettingsModalUI();
}

void UCleanSoftTissueLobbyWidget::OnClickFpsUnlimited()
{
	DraftSettings.FrameRateLimit = 0.0f;
	RefreshSettingsModalUI();
}

//恢复默认设置并立即应用落盘
void UCleanSoftTissueLobbyWidget::OnClickSettingsResetDefaults()
{
	AvailableResolutions = FCleanSoftTissueLobbySettingsHelper::GetAvailableResolutions();
	DraftSettings = FCleanSoftTissueLobbySettingsHelper::MakeDefaultSettings(AvailableResolutions);
	FCleanSoftTissueLobbySettingsHelper::SaveAndApplySettings(GetWorld(), DraftSettings);
	SavedSettingsSnapshot = DraftSettings;
	RefreshSettingsModalUI();
	SetSettingsToast(TEXT("已恢复默认设置"));
}

//应用并保存当前设置
void UCleanSoftTissueLobbyWidget::OnClickSettingsApplySave()
{
	FCleanSoftTissueLobbySettingsHelper::SaveAndApplySettings(GetWorld(), DraftSettings);
	SavedSettingsSnapshot = DraftSettings;
	RefreshSettingsModalUI();
	SetSettingsToast(TEXT("设置已保存"));
}

//取消并回滚未保存设置
void UCleanSoftTissueLobbyWidget::OnClickSettingsCancel()
{
	CloseActiveModal(true);
}
//*******************************************************************设置弹窗按钮回调*******************************************************************//


//*******************************************************************退出确认按钮回调*******************************************************************//
//防重入退出游戏
void UCleanSoftTissueLobbyWidget::OnClickConfirmQuitGame()
{
	if (bQuitRequested)
	{
		return;
	}
	bQuitRequested = true;
	print(UI, Display, TEXT("UCleanSoftTissueLobbyWidget::OnClickConfirmQuitGame quitting game"));
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
//*******************************************************************退出确认按钮回调*******************************************************************//
