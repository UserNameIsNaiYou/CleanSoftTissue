#include "Gameplay/Lobby/CleanSoftTissueHistoryWidget.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/UI/CleanSoftTissueUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Gameplay/Lobby/CleanSoftTissueScenarioLobby.h"
#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"
#include "InputCoreTypes.h"
#include "Styling/SlateTypes.h"

namespace CleanSoftTissueHistoryPrivate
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
		const FLinearColor& HoverOutline = UiStyle::Transparent)
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		const FLinearColor EffectiveHoverOutline = (HoverOutline.A > 0.0f) ? HoverOutline : NormalOutline;

		FButtonStyle ButtonStyle = Btn->GetStyle();
		ButtonStyle.Normal = UiStyle::MakePillBrush(NormalFill, Size.Y, NormalOutline, OutlineWidth);
		ButtonStyle.Hovered = UiStyle::MakePillBrush(HoverFill, Size.Y, EffectiveHoverOutline, OutlineWidth);
		ButtonStyle.Pressed = UiStyle::MakePillBrush(PressFill, Size.Y, EffectiveHoverOutline, OutlineWidth);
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
}

//*******************************************************************生命周期*******************************************************************//
//构建战报历史双栏模态控件树
TSharedRef<SWidget> UCleanSoftTissueHistoryWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildWidgetTree();
	}
	return Super::RebuildWidget();
}

//绑定按钮回调与历史更新委托
void UCleanSoftTissueHistoryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);

	if (BtnScrimDismiss) { BtnScrimDismiss->OnClicked.RemoveAll(this); BtnScrimDismiss->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickClose); }
	if (BtnCloseHistory) { BtnCloseHistory->OnClicked.RemoveAll(this); BtnCloseHistory->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickClose); }
	if (BtnRefreshHistory) { BtnRefreshHistory->OnClicked.RemoveAll(this); BtnRefreshHistory->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickRefresh); }
	if (BtnHistoryPrevPage) { BtnHistoryPrevPage->OnClicked.RemoveAll(this); BtnHistoryPrevPage->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickPrevPage); }
	if (BtnHistoryNextPage) { BtnHistoryNextPage->OnClicked.RemoveAll(this); BtnHistoryNextPage->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickNextPage); }

	if (HistoryMatchRows[0].BtnSelect) { HistoryMatchRows[0].BtnSelect->OnClicked.RemoveAll(this); HistoryMatchRows[0].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickSelectMatch0); }
	if (HistoryMatchRows[1].BtnSelect) { HistoryMatchRows[1].BtnSelect->OnClicked.RemoveAll(this); HistoryMatchRows[1].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickSelectMatch1); }
	if (HistoryMatchRows[2].BtnSelect) { HistoryMatchRows[2].BtnSelect->OnClicked.RemoveAll(this); HistoryMatchRows[2].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickSelectMatch2); }
	if (HistoryMatchRows[3].BtnSelect) { HistoryMatchRows[3].BtnSelect->OnClicked.RemoveAll(this); HistoryMatchRows[3].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickSelectMatch3); }
	if (HistoryMatchRows[4].BtnSelect) { HistoryMatchRows[4].BtnSelect->OnClicked.RemoveAll(this); HistoryMatchRows[4].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickSelectMatch4); }
	if (HistoryMatchRows[5].BtnSelect) { HistoryMatchRows[5].BtnSelect->OnClicked.RemoveAll(this); HistoryMatchRows[5].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickSelectMatch5); }

	if (HistoryBattleRows[0].BtnReplay) { HistoryBattleRows[0].BtnReplay->OnClicked.RemoveAll(this); HistoryBattleRows[0].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickReplayBattle0); }
	if (HistoryBattleRows[1].BtnReplay) { HistoryBattleRows[1].BtnReplay->OnClicked.RemoveAll(this); HistoryBattleRows[1].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickReplayBattle1); }
	if (HistoryBattleRows[2].BtnReplay) { HistoryBattleRows[2].BtnReplay->OnClicked.RemoveAll(this); HistoryBattleRows[2].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickReplayBattle2); }
	if (HistoryBattleRows[3].BtnReplay) { HistoryBattleRows[3].BtnReplay->OnClicked.RemoveAll(this); HistoryBattleRows[3].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickReplayBattle3); }
	if (HistoryBattleRows[4].BtnReplay) { HistoryBattleRows[4].BtnReplay->OnClicked.RemoveAll(this); HistoryBattleRows[4].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickReplayBattle4); }
	if (HistoryBattleRows[5].BtnReplay) { HistoryBattleRows[5].BtnReplay->OnClicked.RemoveAll(this); HistoryBattleRows[5].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickReplayBattle5); }
	if (HistoryBattleRows[6].BtnReplay) { HistoryBattleRows[6].BtnReplay->OnClicked.RemoveAll(this); HistoryBattleRows[6].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickReplayBattle6); }
	if (HistoryBattleRows[7].BtnReplay) { HistoryBattleRows[7].BtnReplay->OnClicked.RemoveAll(this); HistoryBattleRows[7].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueHistoryWidget::OnClickReplayBattle7); }

	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnMatchHistoryUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
		MatchSub->OnMatchHistoryUpdated.AddDynamic(this, &UCleanSoftTissueHistoryWidget::HandleMatchHistoryUpdated);
		MatchSub->OnMatchRequestFailed.AddDynamic(this, &UCleanSoftTissueHistoryWidget::HandleMatchRequestFailed);
	}

	RefreshHistoryView();
	SetKeyboardFocus();
}

//解绑全部委托与按钮回调
void UCleanSoftTissueHistoryWidget::NativeDestruct()
{
	UButton* StaticButtons[] = {
		BtnScrimDismiss, BtnCloseHistory, BtnRefreshHistory, BtnHistoryPrevPage, BtnHistoryNextPage
	};
	for (UButton* Button : StaticButtons)
	{
		if (Button)
		{
			Button->OnClicked.RemoveAll(this);
		}
	}
	for (int32 Index = 0; Index < 6; ++Index)
	{
		if (HistoryMatchRows[Index].BtnSelect)
		{
			HistoryMatchRows[Index].BtnSelect->OnClicked.RemoveAll(this);
		}
	}
	for (int32 Index = 0; Index < 8; ++Index)
	{
		if (HistoryBattleRows[Index].BtnReplay)
		{
			HistoryBattleRows[Index].BtnReplay->OnClicked.RemoveAll(this);
		}
	}

	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnMatchHistoryUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
	}
	Super::NativeDestruct();
}

//响应Esc键关闭弹窗
FReply UCleanSoftTissueHistoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		OnClickClose();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************界面构建与刷新*******************************************************************//
//构建2560x1440遮罩与2133x1184双栏弹窗
void UCleanSoftTissueHistoryWidget::BuildWidgetTree()
{
	using namespace CleanSoftTissueHistoryPrivate;

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = RootCanvas;

	//全屏遮罩拦截底层点击
	BtnScrimDismiss = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle ScrimStyle = BtnScrimDismiss->GetStyle();
	const FSlateBrush ScrimBrush = UiStyle::MakeRoundedBrush(UiStyle::Scrim, 0.0f);
	ScrimStyle.Normal = ScrimBrush;
	ScrimStyle.Hovered = ScrimBrush;
	ScrimStyle.Pressed = ScrimBrush;
	BtnScrimDismiss->SetStyle(ScrimStyle);
	if (UCanvasPanelSlot* ScrimSlot = RootCanvas->AddChildToCanvas(BtnScrimDismiss))
	{
		ScrimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		ScrimSlot->SetOffsets(FMargin(0.0f));
		ScrimSlot->SetZOrder(0);
	}

	UScaleBox* ScaleBox = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
	ScaleBox->SetStretch(EStretch::ScaleToFit);
	ScaleBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* ScaleSlot = RootCanvas->AddChildToCanvas(ScaleBox))
	{
		ScaleSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		ScaleSlot->SetOffsets(FMargin(0.0f));
		ScaleSlot->SetZOrder(1);
	}

	USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	SizeBox->SetWidthOverride(DesignWidth);
	SizeBox->SetHeightOverride(DesignHeight);
	SizeBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ScaleBox->AddChild(SizeBox);

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SizeBox->AddChild(Canvas);

	const float ModalX = 213.0f;
	const float ModalY = 128.0f;
	const float ModalW = 2133.0f;
	const float ModalH = 1184.0f;

	UImage* CardSurface = AddSurface(WidgetTree, Canvas, UiStyle::MakeCardBrush(), FVector2D(ModalX, ModalY), FVector2D(ModalW, ModalH), 1);
	CardSurface->SetVisibility(ESlateVisibility::Visible);

	AddLabel(WidgetTree, Canvas, TEXT("战绩统计与历史战报回放"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(ModalX + 48.0f, ModalY + 31.0f), FVector2D(900.0f, 52.0f), 3);

	BtnRefreshHistory = AddPillButton(WidgetTree, Canvas, TEXT("刷新战报"), UiStyle::FontSizeBody,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(ModalX + 1709.0f, ModalY + 27.0f), FVector2D(180.0f, 60.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
	BtnCloseHistory = AddPillButton(WidgetTree, Canvas, TEXT("关闭"), UiStyle::FontSizeBody,
		UiStyle::Vermilion, UiStyle::VermilionHover, UiStyle::Vermilion, UiStyle::Card,
		FVector2D(ModalX + 1905.0f, ModalY + 27.0f), FVector2D(180.0f, 60.0f), 4);

	//顶部随机匹配战绩统计横幅
	AddSurface(WidgetTree, Canvas, UiStyle::MakeRoundedBrush(UiStyle::GoldLight, UiStyle::SubRadius, UiStyle::Gold, UiStyle::EmphasisWidth),
		FVector2D(ModalX + 48.0f, ModalY + 114.0f), FVector2D(ModalW - 96.0f, 75.0f), 2);
	TxtHistoryStatsBanner = AddCenteredLabel(WidgetTree, Canvas, TEXT("正在加载随机匹配积分、胜率、连胜与幽灵池统计..."),
		UiStyle::FontSizeBody, UiStyle::GoldText, FVector2D(ModalX + 72.0f, ModalY + 114.0f), FVector2D(ModalW - 144.0f, 75.0f), 3, ETextJustify::Left);

	//左栏：近期对局列表（最多6行）
	const float LeftPaneX = ModalX + 48.0f;
	const float LeftPaneY = ModalY + 216.0f;
	const float LeftPaneW = 907.0f;
	const float LeftPaneH = 923.0f;
	AddSurface(WidgetTree, Canvas, UiStyle::MakeSubCardBrush(), FVector2D(LeftPaneX, LeftPaneY), FVector2D(LeftPaneW, LeftPaneH), 2);
	AddLabel(WidgetTree, Canvas, TEXT("近期对局记录（点击右侧「查看战报」展开各回合战报）"), UiStyle::FontSizeBody, UiStyle::Ink,
		FVector2D(LeftPaneX + 24.0f, LeftPaneY + 18.0f), FVector2D(LeftPaneW - 48.0f, 36.0f), 3);
	TxtHistoryEmpty = AddLabel(WidgetTree, Canvas, TEXT("暂无历史对局记录，完成任意回合战斗后即可在此回放。"),
		UiStyle::FontSizeBody, UiStyle::InkDim, FVector2D(LeftPaneX + 32.0f, LeftPaneY + 106.0f), FVector2D(LeftPaneW - 64.0f, 80.0f), 4, ETextJustify::Center, true);

	for (int32 Index = 0; Index < 6; ++Index)
	{
		const float RowY = LeftPaneY + 72.0f + Index * 139.0f;
		const float RowW = LeftPaneW - 44.0f;
		const float RowH = 123.0f;
		UCanvasPanel* RowPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(Canvas, RowPanel, FVector2D(LeftPaneX + 22.0f, RowY), FVector2D(RowW, RowH), 4);

		FHistoryMatchRowWidgets& Row = HistoryMatchRows[Index];
		Row.Root = RowPanel;
		Row.Bg = AddSurface(WidgetTree, RowPanel, UiStyle::MakeCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(RowW, RowH), 0);
		Row.Title = AddLabel(WidgetTree, RowPanel, TEXT(""), UiStyle::FontSizeBody, UiStyle::Ink,
			FVector2D(22.0f, 18.0f), FVector2D(RowW - 220.0f, 36.0f), 2);
		Row.Detail = AddLabel(WidgetTree, RowPanel, TEXT(""), UiStyle::FontSizeCaption, UiStyle::InkMid,
			FVector2D(22.0f, 64.0f), FVector2D(RowW - 220.0f, 36.0f), 2);
		Row.BtnSelect = AddPillButton(WidgetTree, RowPanel, TEXT("查看战报"), UiStyle::FontSizeCaption,
			UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
			FVector2D(RowW - 164.0f, 32.0f), FVector2D(140.0f, 60.0f), 3,
			UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
		RowPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	//右栏：选中对局的逐回合战报（每页8条 + 翻页）
	const float RightPaneX = LeftPaneX + LeftPaneW + 32.0f;
	const float RightPaneY = LeftPaneY;
	const float RightPaneW = ModalW - 96.0f - LeftPaneW - 32.0f;
	const float RightPaneH = LeftPaneH;
	AddSurface(WidgetTree, Canvas, UiStyle::MakeSubCardBrush(), FVector2D(RightPaneX, RightPaneY), FVector2D(RightPaneW, RightPaneH), 2);
	TxtHistoryBattlesHeader = AddLabel(WidgetTree, Canvas, TEXT("该局回合战报"), UiStyle::FontSizeBody, UiStyle::Ink,
		FVector2D(RightPaneX + 24.0f, RightPaneY + 18.0f), FVector2D(RightPaneW - 48.0f, 36.0f), 3);

	for (int32 Index = 0; Index < 8; ++Index)
	{
		const float RowY = RightPaneY + 70.0f + Index * 96.0f;
		const float RowW = RightPaneW - 44.0f;
		const float RowH = 85.0f;
		UCanvasPanel* RowPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(Canvas, RowPanel, FVector2D(RightPaneX + 22.0f, RowY), FVector2D(RowW, RowH), 4);

		FHistoryBattleRowWidgets& Row = HistoryBattleRows[Index];
		Row.Root = RowPanel;
		Row.Bg = AddSurface(WidgetTree, RowPanel, UiStyle::MakeCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(RowW, RowH), 0);
		Row.Title = AddLabel(WidgetTree, RowPanel, TEXT(""), UiStyle::FontSizeBody, UiStyle::Ink,
			FVector2D(22.0f, 12.0f), FVector2D(RowW - 200.0f, 32.0f), 2);
		Row.Detail = AddLabel(WidgetTree, RowPanel, TEXT(""), UiStyle::FontSizeCaption, UiStyle::InkDim,
			FVector2D(22.0f, 46.0f), FVector2D(RowW - 200.0f, 28.0f), 2);
		Row.BtnReplay = AddPillButton(WidgetTree, RowPanel, TEXT("重播"), UiStyle::FontSizeCaption,
			UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress, UiStyle::Card,
			FVector2D(RowW - 152.0f, 16.0f), FVector2D(128.0f, 54.0f), 3);
		RowPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	BtnHistoryPrevPage = AddPillButton(WidgetTree, Canvas, TEXT("上一页"), UiStyle::FontSizeCaption,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(RightPaneX + 22.0f, RightPaneY + RightPaneH - 70.0f), FVector2D(147.0f, 52.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
	TxtHistoryPageInfo = AddCenteredLabel(WidgetTree, Canvas, TEXT("第 1 / 1 页"), UiStyle::FontSizeCaption, UiStyle::InkMid,
		FVector2D(RightPaneX + 185.0f, RightPaneY + RightPaneH - 70.0f), FVector2D(RightPaneW - 370.0f, 52.0f), 4);
	BtnHistoryNextPage = AddPillButton(WidgetTree, Canvas, TEXT("下一页"), UiStyle::FontSizeCaption,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(RightPaneX + RightPaneW - 169.0f, RightPaneY + RightPaneH - 70.0f), FVector2D(147.0f, 52.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
}

//刷新顶部随机匹配战绩统计横幅
void UCleanSoftTissueHistoryWidget::RefreshStatsBanner()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub || !TxtHistoryStatsBanner)
	{
		return;
	}
	const FCleanSoftTissuePlayerStats& Stats = MatchSub->GetPlayerStats();
	const int32 EloValue = Stats.bLoaded ? Stats.EloRating : MatchSub->GetUserProfile().EloRating;
	TxtHistoryStatsBanner->SetText(FText::FromString(FString::Printf(
		TEXT("积分 %d   |   随机匹配 %d 局（十胜 %d 次）   |   小局 %d 胜 %d 负（胜率 %.1f%%）   |   当前连胜 %d / 最高 %d   |   幽灵池 %d 份"),
		EloValue, Stats.TotalMatches, Stats.TotalTenWins,
		Stats.BattleWins, Stats.BattleLosses, Stats.WinRatePct,
		Stats.CurrentWinStreak, Stats.BestWinStreak, Stats.GhostPoolCount)));
}

//选中指定历史对局并展开其战报列表
void UCleanSoftTissueHistoryWidget::HandleSelectHistoryMatch(int32 RowIndex)
{
	SelectedHistoryMatchIndex = RowIndex;
	HistoryBattlePage = 0;
	RefreshHistoryView();
}

//按当前页下标发起历史战报重播
void UCleanSoftTissueHistoryWidget::HandleReplayHistoryBattle(int32 RowIndex)
{
	if (!DisplayedBattleIds.IsValidIndex(RowIndex) || DisplayedBattleIds[RowIndex].IsEmpty())
	{
		return;
	}
	const FString BattleId = DisplayedBattleIds[RowIndex];
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->StartHistoryReplay(BattleId);
	}
}
//*******************************************************************界面构建与刷新*******************************************************************//


//*******************************************************************外部刷新接口*******************************************************************//
//重置选中与页码，按需向服务端拉取战报
void UCleanSoftTissueHistoryWidget::ResetSelectionAndRefresh(bool bFetchFromServer)
{
	SelectedHistoryMatchIndex = 0;
	HistoryBattlePage = 0;
	RefreshHistoryView();
	if (bFetchFromServer)
	{
		if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
		{
			if (MatchSub->IsLoggedIn() && !MatchSub->IsRequestInFlight())
			{
				MatchSub->FetchMatchHistory();
			}
		}
	}
}

//按当前缓存刷新统计横幅与左右双栏列表
void UCleanSoftTissueHistoryWidget::RefreshHistoryView()
{
	using namespace CleanSoftTissueHistoryPrivate;
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}

	RefreshStatsBanner();
	const TArray<FCleanSoftTissueMatchHistoryItem>& History = MatchSub->GetMatchHistory();
	const bool bHasMatches = History.Num() > 0;
	if (TxtHistoryEmpty)
	{
		TxtHistoryEmpty->SetVisibility(bHasMatches ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (SelectedHistoryMatchIndex >= History.Num())
	{
		SelectedHistoryMatchIndex = 0;
		HistoryBattlePage = 0;
	}

	for (int32 Index = 0; Index < 6; ++Index)
	{
		FHistoryMatchRowWidgets& Row = HistoryMatchRows[Index];
		if (!Row.Root)
		{
			continue;
		}
		if (Index >= History.Num())
		{
			Row.Root->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		Row.Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		const FCleanSoftTissueMatchHistoryItem& Item = History[Index];
		const bool bSelected = (Index == SelectedHistoryMatchIndex);
		if (Row.Bg)
		{
			Row.Bg->SetBrush(bSelected
				? UiStyle::MakeRoundedBrush(UiStyle::GreenLight, UiStyle::SubRadius, UiStyle::Green, UiStyle::EmphasisWidth)
				: UiStyle::MakeCardBrush());
		}

		const FString ModeLabel = (Item.Mode == TEXT("duo"))
			? TEXT("[双人对战]")
			: ((Item.Mode == TEXT("match")) ? TEXT("[随机匹配]") : TEXT("[单机爬塔]"));
		FString OutcomeLabel = TEXT("进行中");
		if (Item.Outcome == TEXT("victory")) OutcomeLabel = TEXT("十胜通关");
		else if (Item.Outcome == TEXT("defeat")) OutcomeLabel = TEXT("道心耗尽");
		else if (Item.Outcome == TEXT("abandoned")) OutcomeLabel = TEXT("已放弃");

		if (Row.Title)
		{
			Row.Title->SetText(FText::FromString(FString::Printf(TEXT("%s  %s  ·  共 %d 场战报"),
				*ModeLabel, *OutcomeLabel, Item.Battles.Num())));
		}
		if (Row.Detail)
		{
			Row.Detail->SetText(FText::FromString(FString::Printf(TEXT("胜 %d / %d  |  负 %d  |  剩余道心 %d / %d  |  第 %d 回合"),
				Item.Victories, Item.TargetVictories, Item.Losses, Item.Lives, Item.MaxLives, Item.CurrentTurn)));
		}
	}

	DisplayedBattleIds.Reset();
	if (!bHasMatches || !History.IsValidIndex(SelectedHistoryMatchIndex))
	{
		if (TxtHistoryBattlesHeader) TxtHistoryBattlesHeader->SetText(FText::FromString(TEXT("该局回合战报（暂无记录）")));
		if (TxtHistoryPageInfo) TxtHistoryPageInfo->SetText(FText::FromString(TEXT("第 0 / 0 页")));
		if (BtnHistoryPrevPage) BtnHistoryPrevPage->SetIsEnabled(false);
		if (BtnHistoryNextPage) BtnHistoryNextPage->SetIsEnabled(false);
		for (int32 Index = 0; Index < 8; ++Index)
		{
			if (HistoryBattleRows[Index].Root)
			{
				HistoryBattleRows[Index].Root->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		return;
	}

	const FCleanSoftTissueMatchHistoryItem& SelectedMatch = History[SelectedHistoryMatchIndex];
	const int32 TotalBattles = SelectedMatch.Battles.Num();
	const int32 PageSize = 8;
	const int32 TotalPages = FMath::Max(1, (TotalBattles + PageSize - 1) / PageSize);
	HistoryBattlePage = FMath::Clamp(HistoryBattlePage, 0, TotalPages - 1);
	const int32 StartIdx = HistoryBattlePage * PageSize;

	if (TxtHistoryBattlesHeader)
	{
		const FString ModeLabel = (SelectedMatch.Mode == TEXT("duo"))
			? TEXT("双人对战")
			: ((SelectedMatch.Mode == TEXT("match")) ? TEXT("随机匹配") : TEXT("单机爬塔"));
		TxtHistoryBattlesHeader->SetText(FText::FromString(FString::Printf(TEXT("%s (%s) · 共 %d 场可重播战报"),
			*ModeLabel, *SelectedMatch.MatchId.Left(18), TotalBattles)));
	}
	if (TxtHistoryPageInfo)
	{
		TxtHistoryPageInfo->SetText(FText::FromString(FString::Printf(TEXT("第 %d / %d 页"), HistoryBattlePage + 1, TotalPages)));
	}
	if (BtnHistoryPrevPage) BtnHistoryPrevPage->SetIsEnabled(HistoryBattlePage > 0);
	if (BtnHistoryNextPage) BtnHistoryNextPage->SetIsEnabled(HistoryBattlePage + 1 < TotalPages);

	for (int32 RowIdx = 0; RowIdx < PageSize; ++RowIdx)
	{
		FHistoryBattleRowWidgets& Row = HistoryBattleRows[RowIdx];
		if (!Row.Root)
		{
			continue;
		}
		const int32 BattleIdx = StartIdx + RowIdx;
		if (BattleIdx >= TotalBattles)
		{
			Row.Root->SetVisibility(ESlateVisibility::Collapsed);
			DisplayedBattleIds.Add(FString());
			continue;
		}
		Row.Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		const FCleanSoftTissueBattleHistoryItem& Battle = SelectedMatch.Battles[BattleIdx];
		DisplayedBattleIds.Add(Battle.BattleId);

		const bool bWon = (Battle.WinnerSide == TEXT("Myself"));
		const FString ResultTag = bWon ? TEXT("胜") : TEXT("负");
		const FString OppType = Battle.bOpponentIsGhost ? TEXT("真人幽灵") : TEXT("AI镜像");
		if (Row.Bg)
		{
			Row.Bg->SetBrush(bWon ? UiStyle::MakeCardBrush() : UiStyle::MakeSubCardBrush());
		}
		if (Row.Title)
		{
			Row.Title->SetText(FText::FromString(FString::Printf(TEXT("第 %d 回合  |  [%s]  vs  %s"),
				Battle.Turn, *ResultTag, *Battle.OpponentName)));
			Row.Title->SetColorAndOpacity(FSlateColor(bWon ? UiStyle::Green : UiStyle::Vermilion));
		}
		if (Row.Detail)
		{
			Row.Detail->SetText(FText::FromString(FString::Printf(TEXT("对手来源：%s  |  战报号：%s"),
				*OppType, *Battle.BattleId.Left(24))));
		}
	}
}
//*******************************************************************外部刷新接口*******************************************************************//


//*******************************************************************按钮回调*******************************************************************//
//关闭历史战报弹窗
void UCleanSoftTissueHistoryWidget::OnClickClose()
{
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->CloseHistory();
	}
}

//主动向服务端刷新历史战报
void UCleanSoftTissueHistoryWidget::OnClickRefresh()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		if (MatchSub->IsRequestInFlight())
		{
			if (TxtHistoryStatsBanner)
			{
				TxtHistoryStatsBanner->SetText(FText::FromString(TEXT("请求处理中，请稍候...")));
			}
			return;
		}
		MatchSub->FetchMatchHistory();
	}
}

//右侧战报翻上一页
void UCleanSoftTissueHistoryWidget::OnClickPrevPage()
{
	if (HistoryBattlePage > 0)
	{
		--HistoryBattlePage;
		RefreshHistoryView();
	}
}

//右侧战报翻下一页
void UCleanSoftTissueHistoryWidget::OnClickNextPage()
{
	++HistoryBattlePage;
	RefreshHistoryView();
}

void UCleanSoftTissueHistoryWidget::OnClickSelectMatch0() { HandleSelectHistoryMatch(0); }
void UCleanSoftTissueHistoryWidget::OnClickSelectMatch1() { HandleSelectHistoryMatch(1); }
void UCleanSoftTissueHistoryWidget::OnClickSelectMatch2() { HandleSelectHistoryMatch(2); }
void UCleanSoftTissueHistoryWidget::OnClickSelectMatch3() { HandleSelectHistoryMatch(3); }
void UCleanSoftTissueHistoryWidget::OnClickSelectMatch4() { HandleSelectHistoryMatch(4); }
void UCleanSoftTissueHistoryWidget::OnClickSelectMatch5() { HandleSelectHistoryMatch(5); }

void UCleanSoftTissueHistoryWidget::OnClickReplayBattle0() { HandleReplayHistoryBattle(0); }
void UCleanSoftTissueHistoryWidget::OnClickReplayBattle1() { HandleReplayHistoryBattle(1); }
void UCleanSoftTissueHistoryWidget::OnClickReplayBattle2() { HandleReplayHistoryBattle(2); }
void UCleanSoftTissueHistoryWidget::OnClickReplayBattle3() { HandleReplayHistoryBattle(3); }
void UCleanSoftTissueHistoryWidget::OnClickReplayBattle4() { HandleReplayHistoryBattle(4); }
void UCleanSoftTissueHistoryWidget::OnClickReplayBattle5() { HandleReplayHistoryBattle(5); }
void UCleanSoftTissueHistoryWidget::OnClickReplayBattle6() { HandleReplayHistoryBattle(6); }
void UCleanSoftTissueHistoryWidget::OnClickReplayBattle7() { HandleReplayHistoryBattle(7); }
//*******************************************************************按钮回调*******************************************************************//


//*******************************************************************子系统回调*******************************************************************//
//响应服务端历史与统计刷新
void UCleanSoftTissueHistoryWidget::HandleMatchHistoryUpdated(const FCleanSoftTissuePlayerStats& Stats, const TArray<FCleanSoftTissueMatchHistoryItem>& HistoryMatches)
{
	RefreshHistoryView();
}

//拉取失败时提示状态
void UCleanSoftTissueHistoryWidget::HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage)
{
	if (ActionName == TEXT("FetchMatchHistory") && TxtHistoryStatsBanner)
	{
		TxtHistoryStatsBanner->SetText(FText::FromString(FString::Printf(TEXT("拉取历史战报失败：%s"), *ErrorMessage)));
	}
}
//*******************************************************************子系统回调*******************************************************************//
