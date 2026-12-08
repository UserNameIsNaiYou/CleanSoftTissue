#include "Gameplay/Lobby/CleanSoftTissueModeHubWidget.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Network/CleanSoftTissueNetworkSubsystem.h"
#include "Base/Support/UI/CleanSoftTissueUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Gameplay/Lobby/CleanSoftTissueLobbySettingsHelper.h"
#include "Gameplay/Lobby/CleanSoftTissueScenarioLobby.h"
#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"
#include "Styling/SlateTypes.h"

namespace CleanSoftTissueModeHubPrivate
{
	namespace UiStyle = CleanSoftTissueUIStyle;

	constexpr float DesignWidth = UiStyle::CanvasWidth;
	constexpr float DesignHeight = UiStyle::CanvasHeight;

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

	UButton* AddPillButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, int32 FontSize,
		const FLinearColor& NormalFill, const FLinearColor& HoverFill, const FLinearColor& PressFill, const FLinearColor& TextColor,
		FVector2D Pos, FVector2D Size, int32 ZOrder = 4,
		const FLinearColor& NormalOutline = UiStyle::Transparent, float OutlineWidth = 0.0f,
		const FLinearColor& HoverOutline = UiStyle::Transparent, const FLinearColor& PressOutline = UiStyle::Transparent)
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		const FLinearColor EffectiveHoverOutline = (HoverOutline.A > 0.0f) ? HoverOutline : NormalOutline;
		const FLinearColor EffectivePressOutline = (PressOutline.A > 0.0f) ? PressOutline : EffectiveHoverOutline;
		const float PressOutlineWidth = (OutlineWidth > 0.0f) ? FMath::Max(OutlineWidth, UiStyle::EmphasisWidth) : 0.0f;

		FButtonStyle ButtonStyle = Btn->GetStyle();
		ButtonStyle.Normal = UiStyle::MakePillBrush(NormalFill, Size.Y, NormalOutline, OutlineWidth);
		ButtonStyle.Hovered = UiStyle::MakePillBrush(HoverFill, Size.Y, EffectiveHoverOutline, OutlineWidth);
		ButtonStyle.Pressed = UiStyle::MakePillBrush(PressFill, Size.Y, EffectivePressOutline, PressOutlineWidth);
		ButtonStyle.Disabled = UiStyle::MakePillBrush(UiStyle::CardSub, Size.Y, UiStyle::Line, UiStyle::HairlineWidth);
		ButtonStyle.NormalPadding = FMargin(0.0f);
		ButtonStyle.PressedPadding = FMargin(0.0f);
		Btn->SetStyle(ButtonStyle);

		UTextBlock* Txt = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Txt->SetText(FText::FromString(Label));
		FSlateFontInfo FontInfo = Txt->GetFont();
		FontInfo.Size = FontSize;
		Txt->SetFont(FontInfo);
		Txt->SetColorAndOpacity(FSlateColor(TextColor));
		Txt->SetJustification(ETextJustify::Center);
		Txt->SetVisibility(ESlateVisibility::HitTestInvisible);
		Btn->AddChild(Txt);
		if (UButtonSlot* BtnSlot = Cast<UButtonSlot>(Txt->Slot))
		{
			BtnSlot->SetHorizontalAlignment(HAlign_Center);
			BtnSlot->SetVerticalAlignment(VAlign_Center);
		}
		Place(Canvas, Btn, Pos, Size, ZOrder);
		return Btn;
	}

	UButton* AddPrimaryButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, int32 FontSize,
		FVector2D Pos, FVector2D Size, int32 ZOrder = 4)
	{
		return AddPillButton(Tree, Canvas, Label, FontSize, UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress,
			UiStyle::Card, Pos, Size, ZOrder);
	}

	UButton* AddGhostButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, int32 FontSize,
		FVector2D Pos, FVector2D Size, int32 ZOrder = 4)
	{
		return AddPillButton(Tree, Canvas, Label, FontSize, UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine,
			UiStyle::Ink, Pos, Size, ZOrder, UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green, UiStyle::Green);
	}

	UButton* AddDangerOutlineButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, int32 FontSize,
		FVector2D Pos, FVector2D Size, int32 ZOrder = 4)
	{
		return AddPillButton(Tree, Canvas, Label, FontSize, UiStyle::Card, UiStyle::VermilionLight, UiStyle::VermilionLight,
			UiStyle::Vermilion, Pos, Size, ZOrder, UiStyle::Vermilion, UiStyle::HairlineWidth, UiStyle::VermilionHover, UiStyle::Vermilion);
	}

	UEditableTextBox* AddPillInput(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& HintText,
		FVector2D Pos, FVector2D Size, int32 ZOrder)
	{
		UEditableTextBox* Input = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
		Input->SetHintText(FText::FromString(HintText));
		FEditableTextBoxStyle InputStyle = Input->GetWidgetStyle();
		InputStyle.BackgroundImageNormal = UiStyle::MakePillBrush(UiStyle::CardSub, Size.Y, UiStyle::LineStrong, UiStyle::HairlineWidth);
		InputStyle.BackgroundImageHovered = UiStyle::MakePillBrush(UiStyle::CardSub, Size.Y, UiStyle::Green, UiStyle::HairlineWidth);
		InputStyle.BackgroundImageFocused = UiStyle::MakePillBrush(UiStyle::Card, Size.Y, UiStyle::Green, UiStyle::EmphasisWidth);
		InputStyle.BackgroundImageReadOnly = UiStyle::MakePillBrush(UiStyle::CardSub, Size.Y, UiStyle::Line, UiStyle::HairlineWidth);
		InputStyle.Padding = FMargin(20.0f, 0.0f);
		InputStyle.ForegroundColor = FSlateColor(UiStyle::Ink);
		InputStyle.FocusedForegroundColor = FSlateColor(UiStyle::Ink);
		InputStyle.ReadOnlyForegroundColor = FSlateColor(UiStyle::InkMid);
		InputStyle.TextStyle.Font.Size = UiStyle::FontSizeBody;
		InputStyle.TextStyle.SetColorAndOpacity(FSlateColor(UiStyle::Ink));
		Input->SetWidgetStyle(InputStyle);
		Place(Canvas, Input, Pos, Size, ZOrder);
		return Input;
	}
}

//*******************************************************************生命周期*******************************************************************//
//按青岚Bento规范构建玩法选择控件树
TSharedRef<SWidget> UCleanSoftTissueModeHubWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildWidgetTree();
	}
	return Super::RebuildWidget();
}

//绑定按钮回调与子系统委托
void UCleanSoftTissueModeHubWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (BtnReturnTitle) { BtnReturnTitle->OnClicked.RemoveAll(this); BtnReturnTitle->OnClicked.AddDynamic(this, &UCleanSoftTissueModeHubWidget::OnClickReturnTitle); }
	if (BtnRename) { BtnRename->OnClicked.RemoveAll(this); BtnRename->OnClicked.AddDynamic(this, &UCleanSoftTissueModeHubWidget::OnClickRename); }
	if (BtnOpenHistory) { BtnOpenHistory->OnClicked.RemoveAll(this); BtnOpenHistory->OnClicked.AddDynamic(this, &UCleanSoftTissueModeHubWidget::OnClickOpenHistory); }
	if (BtnReconnect) { BtnReconnect->OnClicked.RemoveAll(this); BtnReconnect->OnClicked.AddDynamic(this, &UCleanSoftTissueModeHubWidget::OnClickReconnect); }
	if (BtnResumeMatch) { BtnResumeMatch->OnClicked.RemoveAll(this); BtnResumeMatch->OnClicked.AddDynamic(this, &UCleanSoftTissueModeHubWidget::OnClickResumeMatch); }
	if (BtnAbandonActive) { BtnAbandonActive->OnClicked.RemoveAll(this); BtnAbandonActive->OnClicked.AddDynamic(this, &UCleanSoftTissueModeHubWidget::OnClickAbandonActive); }
	if (BtnStartSolo) { BtnStartSolo->OnClicked.RemoveAll(this); BtnStartSolo->OnClicked.AddDynamic(this, &UCleanSoftTissueModeHubWidget::OnClickStartSolo); }
	if (BtnStartRandomMatch) { BtnStartRandomMatch->OnClicked.RemoveAll(this); BtnStartRandomMatch->OnClicked.AddDynamic(this, &UCleanSoftTissueModeHubWidget::OnClickStartRandomMatch); }
	if (BtnEnterDuoRoom) { BtnEnterDuoRoom->OnClicked.RemoveAll(this); BtnEnterDuoRoom->OnClicked.AddDynamic(this, &UCleanSoftTissueModeHubWidget::OnClickEnterDuoRoom); }
	if (BtnEnterBattleTest) { BtnEnterBattleTest->OnClicked.RemoveAll(this); BtnEnterBattleTest->OnClicked.AddDynamic(this, &UCleanSoftTissueModeHubWidget::OnClickEnterBattleTest); }

	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnAuthUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
		MatchSub->OnRoomUpdated.RemoveAll(this);

		MatchSub->OnAuthUpdated.AddDynamic(this, &UCleanSoftTissueModeHubWidget::HandleAuthUpdated);
		MatchSub->OnMatchRequestFailed.AddDynamic(this, &UCleanSoftTissueModeHubWidget::HandleMatchRequestFailed);
		MatchSub->OnRoomUpdated.AddDynamic(this, &UCleanSoftTissueModeHubWidget::HandleRoomUpdated);
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UCleanSoftTissueNetworkSubsystem* Network = GI->GetSubsystem<UCleanSoftTissueNetworkSubsystem>())
		{
			Network->OnWebSocketStateChanged.RemoveAll(this);
			Network->OnWebSocketStateChanged.AddDynamic(this, &UCleanSoftTissueModeHubWidget::HandleWebSocketStateChanged);
		}
	}

	RefreshView();
}

//解绑全部子系统委托与按钮回调
void UCleanSoftTissueModeHubWidget::NativeDestruct()
{
	UButton* Buttons[] = {
		BtnReturnTitle, BtnRename, BtnOpenHistory, BtnReconnect,
		BtnResumeMatch, BtnAbandonActive, BtnStartSolo, BtnStartRandomMatch,
		BtnEnterDuoRoom, BtnEnterBattleTest
	};
	for (UButton* Button : Buttons)
	{
		if (Button)
		{
			Button->OnClicked.RemoveAll(this);
		}
	}

	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnAuthUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
		MatchSub->OnRoomUpdated.RemoveAll(this);
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UCleanSoftTissueNetworkSubsystem* Network = GI->GetSubsystem<UCleanSoftTissueNetworkSubsystem>())
		{
			Network->OnWebSocketStateChanged.RemoveAll(this);
		}
	}

	Super::NativeDestruct();
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************界面构建与门禁*******************************************************************//
//构建2560x1440自适应缩放画布与全部控件
void UCleanSoftTissueModeHubWidget::BuildWidgetTree()
{
	using namespace CleanSoftTissueModeHubPrivate;

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = RootCanvas;

	//全屏底色
	UImage* FullBg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FullBg->SetBrush(UiStyle::MakeRoundedBrush(UiStyle::CanvasColor, 0.0f));
	FullBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(FullBg))
	{
		BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		BgSlot->SetOffsets(FMargin(0.0f));
		BgSlot->SetZOrder(0);
	}

	//等比缩放容器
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

	//1. 顶栏导航与身份联机区
	AddSurface(WidgetTree, Canvas, UiStyle::MakeCardBrush(), FVector2D(53.0f, 40.0f), FVector2D(2454.0f, 144.0f), 1);

	BtnReturnTitle = AddGhostButton(WidgetTree, Canvas, TEXT("← 返回标题"), UiStyle::FontSizeBody,
		FVector2D(85.0f, 82.0f), FVector2D(200.0f, 60.0f), 4);
	AddLabel(WidgetTree, Canvas, TEXT("选择玩法"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(313.0f, 64.0f), FVector2D(360.0f, 44.0f), 3);
	AddLabel(WidgetTree, Canvas, TEXT("择一模式即刻开局，对战与构筑共用同一套灵宠体系"), UiStyle::FontSizeCaption, UiStyle::InkDim,
		FVector2D(313.0f, 114.0f), FVector2D(660.0f, 28.0f), 3);

	TxtServerStatus = AddLabel(WidgetTree, Canvas, TEXT("连接服务端中..."), UiStyle::FontSizeBody, UiStyle::Green,
		FVector2D(1010.0f, 70.0f), FVector2D(650.0f, 28.0f), 3, ETextJustify::Right);
	TxtUserId = AddLabel(WidgetTree, Canvas, TEXT("游客身份未就绪"), UiStyle::FontSizeCaption, UiStyle::InkDim,
		FVector2D(1010.0f, 108.0f), FVector2D(650.0f, 26.0f), 3, ETextJustify::Right);

	InputDisplayName = AddPillInput(WidgetTree, Canvas, TEXT("输入道号昵称"),
		FVector2D(1687.0f, 84.0f), FVector2D(280.0f, 56.0f), 4);
	BtnRename = AddPrimaryButton(WidgetTree, Canvas, TEXT("改名"), UiStyle::FontSizeBody,
		FVector2D(1983.0f, 84.0f), FVector2D(110.0f, 56.0f), 4);
	BtnOpenHistory = AddPillButton(WidgetTree, Canvas, TEXT("战报历史"), UiStyle::FontSizeBody,
		UiStyle::GoldLight, UiStyle::Card, UiStyle::CardSub, UiStyle::GoldText,
		FVector2D(2109.0f, 84.0f), FVector2D(180.0f, 56.0f), 4, UiStyle::Gold, UiStyle::HairlineWidth, UiStyle::Gold, UiStyle::Gold);
	BtnReconnect = AddGhostButton(WidgetTree, Canvas, TEXT("重连登录"), UiStyle::FontSizeBody,
		FVector2D(2305.0f, 84.0f), FVector2D(170.0f, 56.0f), 4);

	//2. 条件未完成对局恢复横幅
	UCanvasPanel* ResumeBanner = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, ResumeBanner, FVector2D(53.0f, 202.0f), FVector2D(2454.0f, 102.0f), 3);
	PanelResumeBanner = ResumeBanner;
	AddSurface(WidgetTree, ResumeBanner, UiStyle::MakeGoldCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(2454.0f, 102.0f), 0);
	TxtResumeInfo = AddCenteredLabel(WidgetTree, ResumeBanner, TEXT("检测到未完成对局，可继续上次进度或放弃重开"),
		UiStyle::FontSizeTitle, UiStyle::GoldText, FVector2D(40.0f, 0.0f), FVector2D(1880.0f, 102.0f), 2, ETextJustify::Left);
	BtnResumeMatch = AddPrimaryButton(WidgetTree, ResumeBanner, TEXT("继续对局"), UiStyle::FontSizeTitle,
		FVector2D(1946.0f, 23.0f), FVector2D(240.0f, 56.0f), 3);
	BtnAbandonActive = AddDangerOutlineButton(WidgetTree, ResumeBanner, TEXT("放弃旧局"), UiStyle::FontSizeTitle,
		FVector2D(2206.0f, 23.0f), FVector2D(208.0f, 56.0f), 3);
	ResumeBanner->SetVisibility(ESlateVisibility::Collapsed);

	//3. 四大玩法一键直达2x2卡片（仅保留印章、名称、1句定位短标与主按钮）
	struct FModeCardSpec
	{
		const TCHAR* Seal;
		const TCHAR* Title;
		const TCHAR* Tagline;
		const TCHAR* ButtonText;
		bool bGoldAccent;
		bool bSecondaryCard;
		const TCHAR* WatermarkAsset;
		const TCHAR* WatermarkPng;
	};

	const FModeCardSpec Cards[4] = {
		{
			TEXT("爬塔"),
			TEXT("单机游玩"),
			TEXT("AI 妖兽与妖王阶梯挑战，随时开打"),
			TEXT("开始爬塔"),
			false,
			false,
			TEXT("/Game/Art/ui/ui_ico_battle.ui_ico_battle"),
			TEXT("Art/ui/ui_ico_battle.png")
		},
		{
			TEXT("匹配"),
			TEXT("随机匹配"),
			TEXT("异步真人镜像对抗，即时开局"),
			TEXT("开始匹配"),
			false,
			false,
			TEXT("/Game/Art/ui/ui_circle_frame_qinglu.ui_circle_frame_qinglu"),
			TEXT("Art/ui/ui_circle_frame_qinglu.png")
		},
		{
			TEXT("双人"),
			TEXT("双人对战"),
			TEXT("4 位房间码邀请好友实时 1v1 同桌"),
			TEXT("进入房间"),
			true,
			false,
			TEXT("/Game/Art/ui/ui_circle_frame_seal.ui_circle_frame_seal"),
			TEXT("Art/ui/ui_circle_frame_seal.png")
		},
		{
			TEXT("演武"),
			TEXT("演武测试"),
			TEXT("自由配装与权威战报验证沙盒"),
			TEXT("进入演武"),
			false,
			true,
			TEXT("/Game/Art/ui/ui_ico_battle.ui_ico_battle"),
			TEXT("Art/ui/ui_ico_battle.png")
		}
	};

	const float GridStartX = 53.0f;
	const float GridStartY = 326.0f;
	const float CardW = 1219.0f;
	const float CardH = 475.0f;
	const float GridGap = UiStyle::GridGap;

	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FModeCardSpec& Spec = Cards[Index];
		const int32 Col = Index % 2;
		const int32 Row = Index / 2;
		const float X = GridStartX + Col * (CardW + GridGap);
		const float Y = GridStartY + Row * (CardH + GridGap);

		AddSurface(WidgetTree, Canvas, Spec.bSecondaryCard ? UiStyle::MakeSubCardBrush() : UiStyle::MakeCardBrush(),
			FVector2D(X, Y), FVector2D(CardW, CardH), 2);

		//右上低对比度水印图标
		UImage* Watermark = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Watermark->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (FCleanSoftTissueLobbySettingsHelper::LoadAssetFirstToImage(Watermark, Spec.WatermarkAsset, Spec.WatermarkPng))
		{
			Watermark->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, 0.15f));
			Place(Canvas, Watermark, FVector2D(X + CardW - 144.0f, Y + 40.0f), FVector2D(96.0f, 96.0f), 3);
		}
		else
		{
			Watermark->SetVisibility(ESlateVisibility::Collapsed);
		}

		//印章胶囊
		const FLinearColor SealFill = Spec.bGoldAccent ? UiStyle::GoldLight : (Spec.bSecondaryCard ? UiStyle::Card : UiStyle::GreenLight);
		const FLinearColor SealLine = Spec.bGoldAccent ? UiStyle::Gold : (Spec.bSecondaryCard ? UiStyle::Line : UiStyle::GreenLine);
		const FLinearColor SealText = Spec.bGoldAccent ? UiStyle::GoldText : (Spec.bSecondaryCard ? UiStyle::InkMid : UiStyle::Green);

		AddSurface(WidgetTree, Canvas, UiStyle::MakePillBrush(SealFill, 48.0f, SealLine, UiStyle::HairlineWidth),
			FVector2D(X + 48.0f, Y + 48.0f), FVector2D(104.0f, 48.0f), 3);
		AddCenteredLabel(WidgetTree, Canvas, Spec.Seal, UiStyle::FontSizeBody, SealText,
			FVector2D(X + 48.0f, Y + 48.0f), FVector2D(104.0f, 48.0f), 4);

		//名称、分割线与1句定位短标
		AddLabel(WidgetTree, Canvas, Spec.Title, UiStyle::FontSizeHero, UiStyle::Ink,
			FVector2D(X + 48.0f, Y + 124.0f), FVector2D(CardW - 220.0f, 48.0f), 3);
		AddHairline(WidgetTree, Canvas, FVector2D(X + 48.0f, Y + 190.0f), FVector2D(CardW - 96.0f, UiStyle::HairlineWidth), 3);
		AddLabel(WidgetTree, Canvas, Spec.Tagline, UiStyle::FontSizeTitle, UiStyle::InkMid,
			FVector2D(X + 48.0f, Y + 220.0f), FVector2D(CardW - 96.0f, 96.0f), 3, ETextJustify::Left, true);

		//右下角直达主按钮
		const FVector2D BtnPos(X + CardW - 48.0f - 280.0f, Y + CardH - 48.0f - 68.0f);
		const FVector2D BtnSize(280.0f, 68.0f);
		UButton* ActionBtn = Spec.bSecondaryCard
			? AddGhostButton(WidgetTree, Canvas, Spec.ButtonText, UiStyle::FontSizeTitle, BtnPos, BtnSize, 4)
			: AddPrimaryButton(WidgetTree, Canvas, Spec.ButtonText, UiStyle::FontSizeTitle, BtnPos, BtnSize, 4);

		if (Index == 0) BtnStartSolo = ActionBtn;
		else if (Index == 1) BtnStartRandomMatch = ActionBtn;
		else if (Index == 2) BtnEnterDuoRoom = ActionBtn;
		else BtnEnterBattleTest = ActionBtn;
	}

	//4. 底部状态提示栏
	AddSurface(WidgetTree, Canvas, UiStyle::MakeCardBrush(), FVector2D(53.0f, 1312.0f), FVector2D(2454.0f, 88.0f), 2);
	TxtToast = AddCenteredLabel(WidgetTree, Canvas, TEXT("请选择玩法模式，或点右上角「战报历史」查看往期对局。"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(93.0f, 1312.0f), FVector2D(2374.0f, 88.0f), 3);
}

//校验联机登录与未完成旧局门禁并输出提示
bool UCleanSoftTissueModeHubWidget::PassModeEntryGate(bool bIsDuoMode)
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return false;
	}
	if (!MatchSub->IsLoggedIn())
	{
		SetToastMessage(TEXT("尚未连接服务端，正在尝试自动重连，请确认本地服务端已启动"), true);
		if (!MatchSub->IsRequestInFlight())
		{
			MatchSub->LoginGuest();
		}
		return false;
	}
	if (!MatchSub->GetUserProfile().ActiveMatchId.IsEmpty())
	{
		if (PanelResumeBanner)
		{
			PanelResumeBanner->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		SetToastMessage(bIsDuoMode
			? TEXT("检测到未完成对局，请先点击上方「继续对局」或「放弃旧局」后再进入双人房")
			: TEXT("检测到未完成对局，请先点击上方「继续对局」或「放弃旧局」"), true);
		return false;
	}
	return true;
}
//*******************************************************************界面构建与门禁*******************************************************************//


//*******************************************************************外部刷新接口*******************************************************************//
//按当前登录态与活跃对局刷新界面显示
void UCleanSoftTissueModeHubWidget::RefreshView()
{
	using namespace CleanSoftTissueModeHubPrivate;
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}

	const FCleanSoftTissueUserProfile& Profile = MatchSub->GetUserProfile();
	if (Profile.bLoggedIn)
	{
		if (TxtServerStatus)
		{
			const bool bWsOnline = MatchSub->IsWebSocketConnected();
			TxtServerStatus->SetText(FText::FromString(bWsOnline
				? TEXT("已连接服务端 · WebSocket 实时推送在线")
				: TEXT("已连接服务端 (127.0.0.1:18080)")));
			TxtServerStatus->SetColorAndOpacity(FSlateColor(UiStyle::Green));
		}
		if (TxtUserId)
		{
			TxtUserId->SetText(FText::FromString(FString::Printf(TEXT("道号：%s | ID：%s"), *Profile.DisplayName, *Profile.UserId.Left(14))));
		}
		if (InputDisplayName && !InputDisplayName->HasKeyboardFocus())
		{
			InputDisplayName->SetText(FText::FromString(Profile.DisplayName));
		}
	}
	else
	{
		if (TxtServerStatus)
		{
			TxtServerStatus->SetText(FText::FromString(TEXT("未登录 / 等待服务端")));
			TxtServerStatus->SetColorAndOpacity(FSlateColor(UiStyle::Vermilion));
		}
		if (TxtUserId)
		{
			TxtUserId->SetText(FText::FromString(TEXT("请启动 Server\\scripts\\run_local.bat 后点击重连")));
		}
	}

	const bool bHasUnfinished = Profile.bLoggedIn && !Profile.ActiveMatchId.IsEmpty();
	if (PanelResumeBanner)
	{
		PanelResumeBanner->SetVisibility(bHasUnfinished ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (TxtResumeInfo && bHasUnfinished)
	{
		TxtResumeInfo->SetText(FText::FromString(FString::Printf(
			TEXT("检测到未完成对局 (%s)，可继续上次进度或放弃重开"), *Profile.ActiveMatchId.Left(18))));
	}
}

//更新底部状态提示条
void UCleanSoftTissueModeHubWidget::SetToastMessage(const FString& Message, bool bIsError)
{
	using namespace CleanSoftTissueModeHubPrivate;
	if (TxtToast)
	{
		TxtToast->SetText(FText::FromString(Message));
		TxtToast->SetColorAndOpacity(FSlateColor(bIsError ? UiStyle::Vermilion : UiStyle::Green));
	}
}
//*******************************************************************外部刷新接口*******************************************************************//


//*******************************************************************按钮回调*******************************************************************//
//返回纯标题大厅
void UCleanSoftTissueModeHubWidget::OnClickReturnTitle()
{
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->ShowTitleLobby();
	}
}

//提交道号修改
void UCleanSoftTissueModeHubWidget::OnClickRename()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub || !InputDisplayName)
	{
		return;
	}
	if (!MatchSub->IsLoggedIn())
	{
		SetToastMessage(TEXT("尚未连接服务端，无法修改道号"), true);
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		SetToastMessage(TEXT("请求处理中，请稍候"), true);
		return;
	}
	const FString NewName = InputDisplayName->GetText().ToString().TrimStartAndEnd();
	if (NewName.IsEmpty())
	{
		SetToastMessage(TEXT("道号不能为空"), true);
		return;
	}
	SetToastMessage(TEXT("正在保存新道号..."));
	MatchSub->UpdateDisplayName(NewName);
}

//打开独立战报历史界面
void UCleanSoftTissueModeHubWidget::OnClickOpenHistory()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub || !MatchSub->IsLoggedIn())
	{
		SetToastMessage(TEXT("尚未连接服务端，请先完成游客登录"), true);
		return;
	}
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->OpenHistory();
	}
}

//手动触发重连与游客登录
void UCleanSoftTissueModeHubWidget::OnClickReconnect()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		SetToastMessage(TEXT("请求处理中，请稍候"), true);
		return;
	}
	SetToastMessage(TEXT("正在重新连接服务端并执行游客登录..."));
	MatchSub->LoginGuest();
}

//继续未完成对局
void UCleanSoftTissueModeHubWidget::OnClickResumeMatch()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		SetToastMessage(TEXT("请求处理中，请稍候"), true);
		return;
	}
	const FString ActiveId = MatchSub->GetUserProfile().ActiveMatchId;
	if (ActiveId.IsEmpty())
	{
		SetToastMessage(TEXT("当前没有可恢复的对局"), true);
		return;
	}
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->CancelPendingAbandon();
	}
	SetToastMessage(TEXT("正在拉取对局进度..."));
	MatchSub->ResumeMatch(ActiveId);
}

//通过大厅场景协调放弃未完成旧局
void UCleanSoftTissueModeHubWidget::OnClickAbandonActive()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		SetToastMessage(TEXT("请求处理中，请稍候"), true);
		return;
	}
	const FString ActiveId = MatchSub->GetUserProfile().ActiveMatchId;
	if (ActiveId.IsEmpty())
	{
		return;
	}
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		SetToastMessage(TEXT("正在加载旧局并执行放弃..."));
		ScenarioLobby->RequestAbandonActiveMatch(ActiveId);
	}
}

//一键开启单机爬塔对局
void UCleanSoftTissueModeHubWidget::OnClickStartSolo()
{
	if (!PassModeEntryGate(false))
	{
		return;
	}
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		SetToastMessage(TEXT("请求处理中，请稍候"), true);
		return;
	}
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->CancelPendingAbandon();
	}
	SetToastMessage(TEXT("正在创建单机爬塔对局..."));
	MatchSub->StartMatch(TEXT("solo"));
}

//一键开启随机匹配对局
void UCleanSoftTissueModeHubWidget::OnClickStartRandomMatch()
{
	if (!PassModeEntryGate(false))
	{
		return;
	}
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		SetToastMessage(TEXT("请求处理中，请稍候"), true);
		return;
	}
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->CancelPendingAbandon();
	}
	SetToastMessage(TEXT("正在开启随机匹配对局..."));
	MatchSub->StartMatch(TEXT("match"));
}

//打开独立双人好友房间界面
void UCleanSoftTissueModeHubWidget::OnClickEnterDuoRoom()
{
	if (!PassModeEntryGate(true))
	{
		return;
	}
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->OpenDuoRoom();
	}
}

//离线直达演武测试沙盒
void UCleanSoftTissueModeHubWidget::OnClickEnterBattleTest()
{
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->EnterBattleTest();
	}
}
//*******************************************************************按钮回调*******************************************************************//


//*******************************************************************子系统回调*******************************************************************//
//响应登录与改名结果
void UCleanSoftTissueModeHubWidget::HandleAuthUpdated(bool bSuccess, const FString& ErrorMessage)
{
	RefreshView();
	if (bSuccess)
	{
		SetToastMessage(TEXT("服务端连接就绪，请选择任意玩法即刻开局。"));
	}
	else
	{
		SetToastMessage(FString::Printf(TEXT("登录失败：%s"), *ErrorMessage), true);
	}
}

//提示请求失败原因
void UCleanSoftTissueModeHubWidget::HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage)
{
	RefreshView();
	SetToastMessage(FString::Printf(TEXT("%s 失败：%s"), *ActionName, *ErrorMessage), true);
}

//响应双人房状态变更提示
void UCleanSoftTissueModeHubWidget::HandleRoomUpdated(const FCleanSoftTissueRoomInfo& RoomInfo)
{
	if (RoomInfo.Status == TEXT("closed"))
	{
		SetToastMessage(TEXT("双人房间已关闭或房主已离开"));
	}
	else if (RoomInfo.Status == TEXT("in_match"))
	{
		SetToastMessage(TEXT("房主已开局，正在同步进入双人对战..."));
	}
	else if (RoomInfo.bInRoom)
	{
		if (!RoomInfo.GuestUserId.IsEmpty())
		{
			SetToastMessage(FString::Printf(TEXT("房间 %s 双方已就位！"), *RoomInfo.RoomCode));
		}
		else
		{
			SetToastMessage(FString::Printf(TEXT("已创建房间 %s，等待好友加入..."), *RoomInfo.RoomCode));
		}
	}
}

//刷新顶栏WebSocket连接指示
void UCleanSoftTissueModeHubWidget::HandleWebSocketStateChanged(bool bConnected)
{
	RefreshView();
}
//*******************************************************************子系统回调*******************************************************************//
