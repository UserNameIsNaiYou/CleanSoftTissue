#include "Gameplay/Lobby/CleanSoftTissueLobbyWidget.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Network/CleanSoftTissueNetworkSubsystem.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioSubsystem.h"
#include "Base/Support/UI/CleanSoftTissueUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"
#include "GameplayTagContainer.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Styling/SlateTypes.h"

namespace CleanSoftTissueLobbyWidgetPrivate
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
		FVector2D Pos, FVector2D Size, int32 ZOrder = 4, const FLinearColor& OutlineColor = UiStyle::Transparent, float OutlineWidth = 0.0f)
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle ButtonStyle = Btn->GetStyle();
		ButtonStyle.Normal = UiStyle::MakePillBrush(NormalFill, Size.Y, OutlineColor, OutlineWidth);
		ButtonStyle.Hovered = UiStyle::MakePillBrush(HoverFill, Size.Y, OutlineColor, OutlineWidth);
		ButtonStyle.Pressed = UiStyle::MakePillBrush(PressFill, Size.Y, OutlineColor, OutlineWidth);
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
		return AddPillButton(Tree, Canvas, Label, FontSize, UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLight,
			UiStyle::Ink, Pos, Size, ZOrder, UiStyle::LineStrong, UiStyle::HairlineWidth);
	}

	UButton* AddDangerOutlineButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, int32 FontSize,
		FVector2D Pos, FVector2D Size, int32 ZOrder = 4)
	{
		return AddPillButton(Tree, Canvas, Label, FontSize, UiStyle::Card, UiStyle::VermilionLight, UiStyle::VermilionLight,
			UiStyle::Vermilion, Pos, Size, ZOrder, UiStyle::Vermilion, UiStyle::HairlineWidth);
	}

	UButton* AddDangerButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, int32 FontSize,
		FVector2D Pos, FVector2D Size, int32 ZOrder = 4)
	{
		return AddPillButton(Tree, Canvas, Label, FontSize, UiStyle::Vermilion, UiStyle::VermilionHover, UiStyle::Vermilion,
			UiStyle::Card, Pos, Size, ZOrder);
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
		InputStyle.Padding = FMargin(24.0f, 0.0f);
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
//按青岚Bento视觉规范构建大厅控件树
TSharedRef<SWidget> UCleanSoftTissueLobbyWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildWidgetTree();
	}
	return Super::RebuildWidget();
}

//绑定子系统事件与按钮回调并刷新显示
void UCleanSoftTissueLobbyWidget::NativeConstruct()
{
	Super::NativeConstruct();
	bPendingAbandonForNewSolo = false;

	if (!bButtonsBound)
	{
		bButtonsBound = true;
		if (BtnRename) BtnRename->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickRename);
		if (BtnOpenHistory) BtnOpenHistory->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickOpenHistory);
		if (BtnReconnect) BtnReconnect->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReconnect);
		if (BtnCloseHistory) BtnCloseHistory->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCloseHistory);
		if (BtnRefreshHistory) BtnRefreshHistory->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickRefreshHistory);
		if (BtnHistoryPrevPage) BtnHistoryPrevPage->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickHistoryPrevPage);
		if (BtnHistoryNextPage) BtnHistoryNextPage->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickHistoryNextPage);
		if (BtnResumeMatch) BtnResumeMatch->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickResumeMatch);
		if (BtnAbandonActive) BtnAbandonActive->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickAbandonActive);
		if (BtnStartSolo) BtnStartSolo->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickStartSolo);
		if (BtnRandomMatch) BtnRandomMatch->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickRandomMatch);
		if (BtnDuoMatch) BtnDuoMatch->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickDuoMatch);
		if (BtnConfirmSoloMode) BtnConfirmSoloMode->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickConfirmSoloMode);
		if (BtnConfirmMatchMode) BtnConfirmMatchMode->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickConfirmMatchMode);
		if (BtnConfirmDuoMode) BtnConfirmDuoMode->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickConfirmDuoMode);
		if (BtnReturnMainMenu) BtnReturnMainMenu->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReturnMainMenu);
		if (BtnCloseDuoModal) BtnCloseDuoModal->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCloseDuoModal);
		if (BtnCreateDuoRoom) BtnCreateDuoRoom->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCreateDuoRoom);
		if (BtnJoinDuoRoom) BtnJoinDuoRoom->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickJoinDuoRoom);
		if (BtnCopyDuoRoomCode) BtnCopyDuoRoomCode->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickCopyDuoRoomCode);
		if (BtnStartDuoMatch) BtnStartDuoMatch->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickStartDuoMatch);
		if (BtnLeaveDuoRoom) BtnLeaveDuoRoom->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickLeaveDuoRoom);
		if (BtnBattleTest) BtnBattleTest->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickBattleTest);

		if (HistoryMatchRows[0].BtnSelect) HistoryMatchRows[0].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch0);
		if (HistoryMatchRows[1].BtnSelect) HistoryMatchRows[1].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch1);
		if (HistoryMatchRows[2].BtnSelect) HistoryMatchRows[2].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch2);
		if (HistoryMatchRows[3].BtnSelect) HistoryMatchRows[3].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch3);
		if (HistoryMatchRows[4].BtnSelect) HistoryMatchRows[4].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch4);
		if (HistoryMatchRows[5].BtnSelect) HistoryMatchRows[5].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch5);

		if (HistoryBattleRows[0].BtnReplay) HistoryBattleRows[0].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle0);
		if (HistoryBattleRows[1].BtnReplay) HistoryBattleRows[1].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle1);
		if (HistoryBattleRows[2].BtnReplay) HistoryBattleRows[2].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle2);
		if (HistoryBattleRows[3].BtnReplay) HistoryBattleRows[3].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle3);
		if (HistoryBattleRows[4].BtnReplay) HistoryBattleRows[4].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle4);
		if (HistoryBattleRows[5].BtnReplay) HistoryBattleRows[5].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle5);
		if (HistoryBattleRows[6].BtnReplay) HistoryBattleRows[6].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle6);
		if (HistoryBattleRows[7].BtnReplay) HistoryBattleRows[7].BtnReplay->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle7);
	}

	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnAuthUpdated.RemoveAll(this);
		MatchSub->OnMatchStateUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
		MatchSub->OnMatchHistoryUpdated.RemoveAll(this);
		MatchSub->OnRoomUpdated.RemoveAll(this);

		MatchSub->OnAuthUpdated.AddDynamic(this, &UCleanSoftTissueLobbyWidget::HandleAuthUpdated);
		MatchSub->OnMatchStateUpdated.AddDynamic(this, &UCleanSoftTissueLobbyWidget::HandleMatchStateUpdated);
		MatchSub->OnMatchRequestFailed.AddDynamic(this, &UCleanSoftTissueLobbyWidget::HandleMatchRequestFailed);
		MatchSub->OnMatchHistoryUpdated.AddDynamic(this, &UCleanSoftTissueLobbyWidget::HandleMatchHistoryUpdated);
		MatchSub->OnRoomUpdated.AddDynamic(this, &UCleanSoftTissueLobbyWidget::HandleRoomUpdated);

		if (MatchSub->IsLoggedIn() && !MatchSub->IsRequestInFlight())
		{
			MatchSub->FetchMatchHistory();
		}
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UCleanSoftTissueNetworkSubsystem* Network = GI->GetSubsystem<UCleanSoftTissueNetworkSubsystem>())
		{
			Network->OnWebSocketStateChanged.RemoveAll(this);
			Network->OnWebSocketStateChanged.AddDynamic(this, &UCleanSoftTissueLobbyWidget::HandleWebSocketStateChanged);
		}
	}

	ShowMainMenu();
	RefreshView();
	RefreshStatsDisplay();
	RefreshDuoRoomModal();
}

//解绑子系统事件
void UCleanSoftTissueLobbyWidget::NativeDestruct()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnAuthUpdated.RemoveAll(this);
		MatchSub->OnMatchStateUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
		MatchSub->OnMatchHistoryUpdated.RemoveAll(this);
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


//*******************************************************************界面刷新*******************************************************************//
//构建2560x1440自适应缩放画布与全部控件
void UCleanSoftTissueLobbyWidget::BuildWidgetTree()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;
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

	//等比缩放容器，适配任意PIE窗口尺寸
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

	//大厅主菜单屏
	UCanvasPanel* MainMenuCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, MainMenuCanvas, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 1);
	MainMenuCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	PanelMainMenu = MainMenuCanvas;

	//1. 顶栏
	AddSurface(WidgetTree, MainMenuCanvas, UiStyle::MakeCardBrush(), FVector2D(53.0f, 40.0f), FVector2D(2454.0f, 160.0f), 1);
	AddSurface(WidgetTree, MainMenuCanvas, UiStyle::MakeCircleBrush(80.0f, UiStyle::Green), FVector2D(93.0f, 80.0f), FVector2D(80.0f, 80.0f), 2);
	AddCenteredLabel(WidgetTree, MainMenuCanvas, TEXT("论剑"), UiStyle::FontSizeBody, UiStyle::Card,
		FVector2D(93.0f, 80.0f), FVector2D(80.0f, 80.0f), 3);
	AddLabel(WidgetTree, MainMenuCanvas, TEXT("清风剑域 · 灵宠论剑"), UiStyle::FontSizeDisplay, UiStyle::Ink,
		FVector2D(201.0f, 75.0f), FVector2D(760.0f, 56.0f), 3);
	AddLabel(WidgetTree, MainMenuCanvas, TEXT("轻联网策略构筑 · 权威战报演出"), UiStyle::FontSizeCaption, UiStyle::InkDim,
		FVector2D(201.0f, 137.0f), FVector2D(760.0f, 28.0f), 3);

	//右上角联机，战绩与昵称栏
	TxtServerStatus = AddLabel(WidgetTree, MainMenuCanvas, TEXT("连接服务端中..."), UiStyle::FontSizeBody, UiStyle::Green,
		FVector2D(827.0f, 70.0f), FVector2D(640.0f, 28.0f), 3, ETextJustify::Right);
	TxtUserId = AddLabel(WidgetTree, MainMenuCanvas, TEXT("游客身份未就绪"), UiStyle::FontSizeMicro, UiStyle::InkDim,
		FVector2D(827.0f, 106.0f), FVector2D(640.0f, 24.0f), 3, ETextJustify::Right);
	TxtPlayerStats = AddLabel(WidgetTree, MainMenuCanvas, TEXT("随机匹配积分 1000  |  胜率 --  |  连胜 0  |  幽灵池 0"),
		UiStyle::FontSizeCaption, UiStyle::GoldText, FVector2D(827.0f, 136.0f), FVector2D(640.0f, 26.0f), 3, ETextJustify::Right);

	InputDisplayName = AddPillInput(WidgetTree, MainMenuCanvas, TEXT("输入道号昵称"),
		FVector2D(1499.0f, 90.0f), FVector2D(320.0f, 60.0f), 4);
	BtnRename = AddPrimaryButton(WidgetTree, MainMenuCanvas, TEXT("改名"), UiStyle::FontSizeBody,
		FVector2D(1835.0f, 90.0f), FVector2D(140.0f, 60.0f), 4);
	BtnOpenHistory = AddPillButton(WidgetTree, MainMenuCanvas, TEXT("战报历史"), UiStyle::FontSizeBody,
		UiStyle::GoldLight, UiStyle::Card, UiStyle::Card, UiStyle::GoldText,
		FVector2D(1991.0f, 90.0f), FVector2D(230.0f, 60.0f), 4, UiStyle::Gold, UiStyle::HairlineWidth);
	BtnReconnect = AddGhostButton(WidgetTree, MainMenuCanvas, TEXT("重连登录"), UiStyle::FontSizeBody,
		FVector2D(2237.0f, 90.0f), FVector2D(230.0f, 60.0f), 4);

	//2. 未完成对局恢复横幅
	UCanvasPanel* ResumeBanner = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(MainMenuCanvas, ResumeBanner, FVector2D(53.0f, 216.0f), FVector2D(2454.0f, 110.0f), 3);
	PanelResumeBanner = ResumeBanner;
	AddSurface(WidgetTree, ResumeBanner, UiStyle::MakeGoldCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(2454.0f, 110.0f), 0);
	TxtResumeInfo = AddCenteredLabel(WidgetTree, ResumeBanner, TEXT("检测到未完成的对局，可继续上次进度或放弃重开"),
		UiStyle::FontSizeTitle, UiStyle::GoldText, FVector2D(40.0f, 0.0f), FVector2D(1806.0f, 110.0f), 2, ETextJustify::Left);
	BtnResumeMatch = AddPrimaryButton(WidgetTree, ResumeBanner, TEXT("继续对局"), UiStyle::FontSizeTitle,
		FVector2D(1878.0f, 26.0f), FVector2D(280.0f, 58.0f), 3);
	BtnAbandonActive = AddDangerOutlineButton(WidgetTree, ResumeBanner, TEXT("放弃旧局"), UiStyle::FontSizeTitle,
		FVector2D(2174.0f, 26.0f), FVector2D(240.0f, 58.0f), 3);
	ResumeBanner->SetVisibility(ESlateVisibility::Collapsed);

	//3. 四大玩法主入口卡片
	struct FModeCardSpec
	{
		const TCHAR* Seal;
		const TCHAR* Title;
		const TCHAR* SubTitle;
		const TCHAR* Desc;
		const TCHAR* BtnText;
		bool bSecondary;
	};

	const FModeCardSpec Cards[4] = {
		{
			TEXT("爬塔"),
			TEXT("单机游玩"),
			TEXT("AI妖兽与妖王 · 15关阶梯挑战"),
			TEXT("5心10胜通关，每回合10金+1次免费刷新。\n购置灵宠、主动招式、6门秘术与丹药，同名自动升至三星，无回合倒计时。"),
			TEXT("开始单机游玩"),
			false
		},
		{
			TEXT("幽灵"),
			TEXT("随机匹配"),
			TEXT("异步真人幽灵池 · 0秒秒匹"),
			TEXT("5心10胜异步真人镜像对抗，按同回合/相近胜场抽样真实玩家阵容（冷启动自动回退AI），累计积分、胜率、连胜与历史战报回放。"),
			TEXT("开始随机匹配"),
			false
		},
		{
			TEXT("双人"),
			TEXT("双人对战"),
			TEXT("房间码好友实时 1v1 同桌"),
			TEXT("创建4位房间码邀请好友同桌对决，默认6心决胜，每回合60秒倒计时+3秒宽限自动锁阵，WebSocket实时推送并支持断线重连。"),
			TEXT("进入双人房间"),
			false
		},
		{
			TEXT("演武"),
			TEXT("演武测试"),
			TEXT("自由配装与权威战报沙盒"),
			TEXT("无经济与心数限制，自由任选灵宠、主动大招、任意数量秘术与挑战强敌，直连服务端模拟战报验证数值与特效。"),
			TEXT("进入演武测试"),
			true
		},
	};

	const float CardStartX = 53.0f;
	const float CardY = 342.0f;
	const float CardW = 601.0f;
	const float CardH = 903.0f;
	const float CardGap = 16.0f;

	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FModeCardSpec& Spec = Cards[Index];
		const float X = CardStartX + Index * (CardW + CardGap);
		const FLinearColor TagFill = Spec.bSecondary ? UiStyle::Card : UiStyle::GreenLight;
		const FLinearColor TagLine = Spec.bSecondary ? UiStyle::Line : UiStyle::GreenLine;
		const FLinearColor TagText = Spec.bSecondary ? UiStyle::InkMid : UiStyle::Green;
		const FLinearColor SubText = Spec.bSecondary ? UiStyle::InkMid : UiStyle::Green;

		AddSurface(WidgetTree, MainMenuCanvas, Spec.bSecondary ? UiStyle::MakeSubCardBrush() : UiStyle::MakeCardBrush(),
			FVector2D(X, CardY), FVector2D(CardW, CardH), 2);
		AddSurface(WidgetTree, MainMenuCanvas, UiStyle::MakePillBrush(TagFill, 48.0f, TagLine, UiStyle::HairlineWidth),
			FVector2D(X + 43.0f, CardY + 56.0f), FVector2D(96.0f, 48.0f), 3);
		AddCenteredLabel(WidgetTree, MainMenuCanvas, Spec.Seal, UiStyle::FontSizeBody, TagText,
			FVector2D(X + 43.0f, CardY + 56.0f), FVector2D(96.0f, 48.0f), 4);

		AddLabel(WidgetTree, MainMenuCanvas, Spec.Title, UiStyle::FontSizeHero, UiStyle::Ink,
			FVector2D(X + 43.0f, CardY + 139.0f), FVector2D(CardW - 86.0f, 59.0f), 3);
		AddLabel(WidgetTree, MainMenuCanvas, Spec.SubTitle, UiStyle::FontSizeBody, SubText,
			FVector2D(X + 43.0f, CardY + 211.0f), FVector2D(CardW - 86.0f, 43.0f), 3);
		AddHairline(WidgetTree, MainMenuCanvas, FVector2D(X + 43.0f, CardY + 275.0f), FVector2D(CardW - 86.0f, UiStyle::HairlineWidth), 3);
		AddLabel(WidgetTree, MainMenuCanvas, Spec.Desc, UiStyle::FontSizeBody, UiStyle::InkMid,
			FVector2D(X + 43.0f, CardY + 307.0f), FVector2D(CardW - 86.0f, 320.0f), 3, ETextJustify::Left, true);

		const FVector2D BtnPos(X + 43.0f, CardY + CardH - 128.0f);
		const FVector2D BtnSize(CardW - 86.0f, 85.0f);
		UButton* ActionBtn = Spec.bSecondary
			? AddGhostButton(WidgetTree, MainMenuCanvas, Spec.BtnText, UiStyle::FontSizeTitle, BtnPos, BtnSize, 4)
			: AddPrimaryButton(WidgetTree, MainMenuCanvas, Spec.BtnText, UiStyle::FontSizeTitle, BtnPos, BtnSize, 4);

		if (Index == 0) BtnStartSolo = ActionBtn;
		else if (Index == 1) BtnRandomMatch = ActionBtn;
		else if (Index == 2) BtnDuoMatch = ActionBtn;
		else BtnBattleTest = ActionBtn;
	}

	//4. 底部状态栏
	AddSurface(WidgetTree, MainMenuCanvas, UiStyle::MakeCardBrush(), FVector2D(53.0f, 1261.0f), FVector2D(2454.0f, 110.0f), 2);
	TxtToast = AddCenteredLabel(WidgetTree, MainMenuCanvas, TEXT("正在自动执行游客登录，请确保本地服务端 Server\\scripts\\run_local.bat 已运行..."),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(93.0f, 1261.0f), FVector2D(2374.0f, 110.0f), 3);

	//5. 模式选择屏
	UCanvasPanel* ModeCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, ModeCanvas, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 1);
	PanelModeSelect = ModeCanvas;
	ModeCanvas->SetVisibility(ESlateVisibility::Collapsed);

	AddLabel(WidgetTree, ModeCanvas, TEXT("选择模式"), UiStyle::FontSizeDisplay, UiStyle::Ink,
		FVector2D(53.0f, 53.0f), FVector2D(900.0f, 60.0f), 2);
	AddLabel(WidgetTree, ModeCanvas, TEXT("三个模式共用同一套备战与战斗界面，差别只在对手来源与结算方式。"),
		UiStyle::FontSizeCaption, UiStyle::InkMid, FVector2D(53.0f, 125.0f), FVector2D(1400.0f, 32.0f), 2);

	struct FModeDetailSpec
	{
		const TCHAR* Name;
		const TCHAR* Summary;
		const TCHAR* RowKeys[5];
		const TCHAR* RowValues[5];
		const TCHAR* BtnText;
	};

	const FModeDetailSpec ModeDetails[3] = {
		{
			TEXT("单机游玩"),
			TEXT("AI妖兽与妖王15关阶梯挑战，无回合倒计时。"),
			{ TEXT("目标"), TEXT("道心"), TEXT("对手"), TEXT("计时"), TEXT("备战") },
			{ TEXT("10胜通关"), TEXT("5颗"), TEXT("AI妖兽与妖王"), TEXT("无回合倒计时"), TEXT("每回合10金+1次免费刷新") },
			TEXT("开始单机游玩")
		},
		{
			TEXT("随机匹配"),
			TEXT("按同回合与相近胜场抽样真实玩家阵容，冷启动自动回退AI。"),
			{ TEXT("目标"), TEXT("道心"), TEXT("对手"), TEXT("结算"), TEXT("战绩") },
			{ TEXT("10胜通关"), TEXT("5颗"), TEXT("异步真人幽灵池"), TEXT("服务端算完下发，客户端完整重放"), TEXT("累计积分、胜率、连胜与历史战报") },
			TEXT("开始随机匹配")
		},
		{
			TEXT("双人对战"),
			TEXT("创建4位房间码邀请好友同桌对决，默认6心决胜。"),
			{ TEXT("目标"), TEXT("道心"), TEXT("对手"), TEXT("计时"), TEXT("同步") },
			{ TEXT("先归零道心者负"), TEXT("6颗"), TEXT("房间码好友"), TEXT("每回合60秒+3秒宽限"), TEXT("WebSocket实时推送并支持断线重连") },
			TEXT("进入双人房间")
		},
	};

	const float ModeCardY = 190.0f;
	const float ModeCardW = 807.0f;
	const float ModeCardH = 860.0f;
	const float ModeCardGap = 16.0f;

	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FModeDetailSpec& Spec = ModeDetails[Index];
		const float X = 53.0f + Index * (ModeCardW + ModeCardGap);

		UImage* CardBg = AddSurface(WidgetTree, ModeCanvas, UiStyle::MakeCardBrush(),
			FVector2D(X, ModeCardY), FVector2D(ModeCardW, ModeCardH), 2);
		AddLabel(WidgetTree, ModeCanvas, Spec.Name, UiStyle::FontSizeHero, UiStyle::Ink,
			FVector2D(X + 40.0f, ModeCardY + 40.0f), FVector2D(ModeCardW - 80.0f, 48.0f), 3);
		AddLabel(WidgetTree, ModeCanvas, Spec.Summary, UiStyle::FontSizeBody, UiStyle::InkMid,
			FVector2D(X + 40.0f, ModeCardY + 100.0f), FVector2D(ModeCardW - 80.0f, 60.0f), 3, ETextJustify::Left, true);
		AddHairline(WidgetTree, ModeCanvas, FVector2D(X + 40.0f, ModeCardY + 176.0f),
			FVector2D(ModeCardW - 80.0f, UiStyle::HairlineWidth), 3);

		for (int32 RowIndex = 0; RowIndex < 5; ++RowIndex)
		{
			const float RowY = ModeCardY + 190.0f + RowIndex * 88.0f;
			AddCenteredLabel(WidgetTree, ModeCanvas, Spec.RowKeys[RowIndex], UiStyle::FontSizeCaption, UiStyle::InkDim,
				FVector2D(X + 40.0f, RowY), FVector2D(240.0f, 88.0f), 3, ETextJustify::Left);
			AddCenteredLabel(WidgetTree, ModeCanvas, Spec.RowValues[RowIndex], UiStyle::FontSizeBody, UiStyle::Ink,
				FVector2D(X + 280.0f, RowY), FVector2D(ModeCardW - 320.0f, 88.0f), 3, ETextJustify::Right);
			if (RowIndex < 4)
			{
				AddHairline(WidgetTree, ModeCanvas, FVector2D(X + 40.0f, RowY + 87.0f),
					FVector2D(ModeCardW - 80.0f, UiStyle::HairlineWidth), 3);
			}
		}

		UButton* ConfirmBtn = AddPrimaryButton(WidgetTree, ModeCanvas, Spec.BtnText, UiStyle::FontSizeTitle,
			FVector2D(X + 40.0f, ModeCardY + ModeCardH - 128.0f), FVector2D(ModeCardW - 80.0f, 88.0f), 4);

		if (Index == 0)
		{
			ImgModeCardSolo = CardBg;
			BtnConfirmSoloMode = ConfirmBtn;
		}
		else if (Index == 1)
		{
			ImgModeCardMatch = CardBg;
			BtnConfirmMatchMode = ConfirmBtn;
		}
		else
		{
			ImgModeCardDuo = CardBg;
			BtnConfirmDuoMode = ConfirmBtn;
		}
	}

	//匹配模式说明与返回主菜单
	AddSurface(WidgetTree, ModeCanvas, UiStyle::MakeGreenCardBrush(), FVector2D(53.0f, 1066.0f), FVector2D(2454.0f, 196.0f), 2);
	AddLabel(WidgetTree, ModeCanvas, TEXT("匹配模式说明：点击对战后服务端按你当前胜场取一位对手，在服务端完成整场演算并下发结果；客户端收到对手队伍快照后完整重放整场战斗，你不可干预，可自动播放、倍速或跳过。"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(93.0f, 1106.0f), FVector2D(1900.0f, 116.0f), 3, ETextJustify::Left, true);
	BtnReturnMainMenu = AddGhostButton(WidgetTree, ModeCanvas, TEXT("返回主菜单"), UiStyle::FontSizeBody,
		FVector2D(2147.0f, 1124.0f), FVector2D(320.0f, 80.0f), 4);

	//模式选择屏状态栏
	AddSurface(WidgetTree, ModeCanvas, UiStyle::MakeCardBrush(), FVector2D(53.0f, 1278.0f), FVector2D(2454.0f, 110.0f), 2);
	TxtModeToast = AddCenteredLabel(WidgetTree, ModeCanvas, TEXT("请选择模式，点击卡片主按钮开始对局。"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(93.0f, 1278.0f), FVector2D(2374.0f, 110.0f), 3);

	//6. 战绩统计与历史战报回放弹窗
	UCanvasPanel* HistoryOverlay = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, HistoryOverlay, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 60);
	PanelHistoryModal = HistoryOverlay;
	AddSurface(WidgetTree, HistoryOverlay, UiStyle::MakeRoundedBrush(UiStyle::Scrim, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);

	const float ModalX = 213.0f;
	const float ModalY = 128.0f;
	const float ModalW = 2133.0f;
	const float ModalH = 1184.0f;
	AddSurface(WidgetTree, HistoryOverlay, UiStyle::MakeCardBrush(), FVector2D(ModalX, ModalY), FVector2D(ModalW, ModalH), 1);
	AddLabel(WidgetTree, HistoryOverlay, TEXT("战绩统计与历史战报回放"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(ModalX + 48.0f, ModalY + 31.0f), FVector2D(900.0f, 52.0f), 3);

	BtnRefreshHistory = AddGhostButton(WidgetTree, HistoryOverlay, TEXT("刷新战报"), UiStyle::FontSizeBody,
		FVector2D(ModalX + 1709.0f, ModalY + 27.0f), FVector2D(180.0f, 60.0f), 4);
	BtnCloseHistory = AddDangerButton(WidgetTree, HistoryOverlay, TEXT("关闭"), UiStyle::FontSizeBody,
		FVector2D(ModalX + 1905.0f, ModalY + 27.0f), FVector2D(180.0f, 60.0f), 4);

	//战绩统计横幅
	AddSurface(WidgetTree, HistoryOverlay, UiStyle::MakeRoundedBrush(UiStyle::GoldLight, UiStyle::SubRadius, UiStyle::Gold, UiStyle::EmphasisWidth),
		FVector2D(ModalX + 48.0f, ModalY + 114.0f), FVector2D(ModalW - 96.0f, 75.0f), 2);
	TxtHistoryStatsBanner = AddCenteredLabel(WidgetTree, HistoryOverlay, TEXT("正在加载随机匹配积分、胜率、连胜与幽灵池统计..."),
		UiStyle::FontSizeBody, UiStyle::GoldText, FVector2D(ModalX + 72.0f, ModalY + 114.0f), FVector2D(ModalW - 144.0f, 75.0f), 3, ETextJustify::Left);

	//左栏：近期对局列表（最多6行）
	const float LeftPaneX = ModalX + 48.0f;
	const float LeftPaneY = ModalY + 216.0f;
	const float LeftPaneW = 907.0f;
	const float LeftPaneH = 923.0f;
	AddSurface(WidgetTree, HistoryOverlay, UiStyle::MakeSubCardBrush(), FVector2D(LeftPaneX, LeftPaneY), FVector2D(LeftPaneW, LeftPaneH), 2);
	AddLabel(WidgetTree, HistoryOverlay, TEXT("近期对局记录（点击右侧「查看」展开各回合战报）"), UiStyle::FontSizeBody, UiStyle::Ink,
		FVector2D(LeftPaneX + 24.0f, LeftPaneY + 18.0f), FVector2D(LeftPaneW - 48.0f, 36.0f), 3);
	TxtHistoryEmpty = AddLabel(WidgetTree, HistoryOverlay, TEXT("暂无历史对局记录，完成任意回合战斗后即可在此回放。"),
		UiStyle::FontSizeBody, UiStyle::InkDim, FVector2D(LeftPaneX + 32.0f, LeftPaneY + 106.0f), FVector2D(LeftPaneW - 64.0f, 80.0f), 4, ETextJustify::Center, true);

	for (int32 Index = 0; Index < 6; ++Index)
	{
		const float RowY = LeftPaneY + 72.0f + Index * 139.0f;
		const float RowW = LeftPaneW - 44.0f;
		const float RowH = 123.0f;
		UCanvasPanel* RowPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(HistoryOverlay, RowPanel, FVector2D(LeftPaneX + 22.0f, RowY), FVector2D(RowW, RowH), 4);

		FHistoryMatchRowWidgets& Row = HistoryMatchRows[Index];
		Row.Root = RowPanel;
		Row.Bg = AddSurface(WidgetTree, RowPanel, UiStyle::MakeCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(RowW, RowH), 0);
		Row.Title = AddLabel(WidgetTree, RowPanel, TEXT(""), UiStyle::FontSizeBody, UiStyle::Ink,
			FVector2D(22.0f, 18.0f), FVector2D(RowW - 220.0f, 36.0f), 2);
		Row.Detail = AddLabel(WidgetTree, RowPanel, TEXT(""), UiStyle::FontSizeCaption, UiStyle::InkMid,
			FVector2D(22.0f, 64.0f), FVector2D(RowW - 220.0f, 36.0f), 2);
		Row.BtnSelect = AddGhostButton(WidgetTree, RowPanel, TEXT("查看战报"), UiStyle::FontSizeCaption,
			FVector2D(RowW - 164.0f, 32.0f), FVector2D(140.0f, 60.0f), 3);
		RowPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	//右栏：选中对局的逐回合战报（每页8条 + 翻页）
	const float RightPaneX = LeftPaneX + LeftPaneW + 32.0f;
	const float RightPaneY = LeftPaneY;
	const float RightPaneW = ModalW - 96.0f - LeftPaneW - 32.0f;
	const float RightPaneH = LeftPaneH;
	AddSurface(WidgetTree, HistoryOverlay, UiStyle::MakeSubCardBrush(), FVector2D(RightPaneX, RightPaneY), FVector2D(RightPaneW, RightPaneH), 2);
	TxtHistoryBattlesHeader = AddLabel(WidgetTree, HistoryOverlay, TEXT("该局回合战报"), UiStyle::FontSizeBody, UiStyle::Ink,
		FVector2D(RightPaneX + 24.0f, RightPaneY + 18.0f), FVector2D(RightPaneW - 48.0f, 36.0f), 3);

	for (int32 Index = 0; Index < 8; ++Index)
	{
		const float RowY = RightPaneY + 70.0f + Index * 96.0f;
		const float RowW = RightPaneW - 44.0f;
		const float RowH = 85.0f;
		UCanvasPanel* RowPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(HistoryOverlay, RowPanel, FVector2D(RightPaneX + 22.0f, RowY), FVector2D(RowW, RowH), 4);

		FHistoryBattleRowWidgets& Row = HistoryBattleRows[Index];
		Row.Root = RowPanel;
		Row.Bg = AddSurface(WidgetTree, RowPanel, UiStyle::MakeCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(RowW, RowH), 0);
		Row.Title = AddLabel(WidgetTree, RowPanel, TEXT(""), UiStyle::FontSizeBody, UiStyle::Ink,
			FVector2D(22.0f, 12.0f), FVector2D(RowW - 200.0f, 32.0f), 2);
		Row.Detail = AddLabel(WidgetTree, RowPanel, TEXT(""), UiStyle::FontSizeCaption, UiStyle::InkDim,
			FVector2D(22.0f, 46.0f), FVector2D(RowW - 200.0f, 28.0f), 2);
		Row.BtnReplay = AddPrimaryButton(WidgetTree, RowPanel, TEXT("重播"), UiStyle::FontSizeCaption,
			FVector2D(RowW - 152.0f, 16.0f), FVector2D(128.0f, 54.0f), 3);
		RowPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	BtnHistoryPrevPage = AddGhostButton(WidgetTree, HistoryOverlay, TEXT("上一页"), UiStyle::FontSizeCaption,
		FVector2D(RightPaneX + 22.0f, RightPaneY + RightPaneH - 70.0f), FVector2D(147.0f, 52.0f), 4);
	TxtHistoryPageInfo = AddCenteredLabel(WidgetTree, HistoryOverlay, TEXT("第 1 / 1 页"), UiStyle::FontSizeCaption, UiStyle::InkMid,
		FVector2D(RightPaneX + 185.0f, RightPaneY + RightPaneH - 70.0f), FVector2D(RightPaneW - 370.0f, 52.0f), 4);
	BtnHistoryNextPage = AddGhostButton(WidgetTree, HistoryOverlay, TEXT("下一页"), UiStyle::FontSizeCaption,
		FVector2D(RightPaneX + RightPaneW - 169.0f, RightPaneY + RightPaneH - 70.0f), FVector2D(147.0f, 52.0f), 4);

	HistoryOverlay->SetVisibility(ESlateVisibility::Collapsed);

	//7. 双人好友1v1房间弹窗
	UCanvasPanel* DuoOverlay = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, DuoOverlay, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 65);
	PanelDuoRoomModal = DuoOverlay;
	AddSurface(WidgetTree, DuoOverlay, UiStyle::MakeRoundedBrush(UiStyle::Scrim, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);

	const float DuoX = 560.0f;
	const float DuoY = 280.0f;
	const float DuoW = 1440.0f;
	const float DuoH = 880.0f;
	AddSurface(WidgetTree, DuoOverlay, UiStyle::MakeCardBrush(), FVector2D(DuoX, DuoY), FVector2D(DuoW, DuoH), 1);
	AddLabel(WidgetTree, DuoOverlay, TEXT("双人好友 1v1 论剑房"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(DuoX + 48.0f, DuoY + 38.0f), FVector2D(900.0f, 52.0f), 3);
	BtnCloseDuoModal = AddGhostButton(WidgetTree, DuoOverlay, TEXT("关闭"), UiStyle::FontSizeBody,
		FVector2D(DuoX + DuoW - 208.0f, DuoY + 34.0f), FVector2D(160.0f, 60.0f), 4);

	//7a. 建房/进房入口视图
	UCanvasPanel* EntryPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(DuoOverlay, EntryPanel, FVector2D(DuoX + 48.0f, DuoY + 128.0f), FVector2D(DuoW - 96.0f, DuoH - 176.0f), 3);
	PanelDuoEntry = EntryPanel;

	//左侧：创建房间
	AddSurface(WidgetTree, EntryPanel, UiStyle::MakeSubCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(645.0f, 680.0f), 0);
	AddLabel(WidgetTree, EntryPanel, TEXT("创建新房间"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(36.0f, 40.0f), FVector2D(573.0f, 44.0f), 2);
	AddLabel(WidgetTree, EntryPanel, TEXT("生成唯一 4 位大写房间码邀请好友同桌对决。\n\n· 初始道心：6 颗（先归零者负）\n· 备战限时：60 秒 + 3 秒宽限自动锁阵\n· 同桌同步：双方锁阵即刻开打，播同一场战报\n· 断线保护：重启客户端即可无缝恢复本局"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(36.0f, 112.0f), FVector2D(573.0f, 340.0f), 2, ETextJustify::Left, true);
	BtnCreateDuoRoom = AddPrimaryButton(WidgetTree, EntryPanel, TEXT("创建房间（生成4位房码）"), UiStyle::FontSizeTitle,
		FVector2D(36.0f, 556.0f), FVector2D(573.0f, 88.0f), 4);

	//右侧：输入房码加入
	AddSurface(WidgetTree, EntryPanel, UiStyle::MakeSubCardBrush(), FVector2D(699.0f, 0.0f), FVector2D(645.0f, 680.0f), 0);
	AddLabel(WidgetTree, EntryPanel, TEXT("输入房间码加入"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(735.0f, 40.0f), FVector2D(573.0f, 44.0f), 2);
	AddLabel(WidgetTree, EntryPanel, TEXT("输入好友报出的 4 位房间码（不区分大小写）即可入座，房主点击开战后双方自动同步进入第 1 回合商店。"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(735.0f, 112.0f), FVector2D(573.0f, 160.0f), 2, ETextJustify::Left, true);
	InputDuoRoomCode = AddPillInput(WidgetTree, EntryPanel, TEXT("输入 4 位房间码（如 K7M9）"),
		FVector2D(735.0f, 318.0f), FVector2D(573.0f, 78.0f), 4);
	BtnJoinDuoRoom = AddPrimaryButton(WidgetTree, EntryPanel, TEXT("加入好友房间"), UiStyle::FontSizeTitle,
		FVector2D(735.0f, 556.0f), FVector2D(573.0f, 88.0f), 4);

	//7b. 等待室视图
	UCanvasPanel* WaitPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(DuoOverlay, WaitPanel, FVector2D(DuoX + 48.0f, DuoY + 128.0f), FVector2D(DuoW - 96.0f, DuoH - 176.0f), 3);
	PanelDuoWaiting = WaitPanel;

	AddSurface(WidgetTree, WaitPanel, UiStyle::MakeGreenCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(1344.0f, 144.0f), 0);
	TxtDuoRoomCode = AddCenteredLabel(WidgetTree, WaitPanel, TEXT("房间码：----"), UiStyle::FontSizeDisplay, UiStyle::Green,
		FVector2D(43.0f, 0.0f), FVector2D(880.0f, 144.0f), 2, ETextJustify::Left);
	BtnCopyDuoRoomCode = AddGhostButton(WidgetTree, WaitPanel, TEXT("复制房码"), UiStyle::FontSizeBody,
		FVector2D(1088.0f, 38.0f), FVector2D(213.0f, 68.0f), 4);

	//双人席位卡
	AddSurface(WidgetTree, WaitPanel, UiStyle::MakeSubCardBrush(), FVector2D(0.0f, 176.0f), FVector2D(645.0f, 240.0f), 0);
	AddLabel(WidgetTree, WaitPanel, TEXT("席位一 · 房主"), UiStyle::FontSizeCaption, UiStyle::Green,
		FVector2D(36.0f, 206.0f), FVector2D(573.0f, 36.0f), 2);
	TxtDuoHostName = AddLabel(WidgetTree, WaitPanel, TEXT("--"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(36.0f, 256.0f), FVector2D(573.0f, 56.0f), 2);

	AddSurface(WidgetTree, WaitPanel, UiStyle::MakeSubCardBrush(), FVector2D(699.0f, 176.0f), FVector2D(645.0f, 240.0f), 0);
	AddLabel(WidgetTree, WaitPanel, TEXT("席位二 · 挑战者"), UiStyle::FontSizeCaption, UiStyle::InkMid,
		FVector2D(735.0f, 206.0f), FVector2D(573.0f, 36.0f), 2);
	TxtDuoGuestName = AddLabel(WidgetTree, WaitPanel, TEXT("等待好友加入..."), UiStyle::FontSizeHero, UiStyle::InkDim,
		FVector2D(735.0f, 256.0f), FVector2D(573.0f, 56.0f), 2);

	TxtDuoRoomStatus = AddCenteredLabel(WidgetTree, WaitPanel, TEXT("把 4 位房间码发给好友，好友加入后即可开战"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(0.0f, 460.0f), FVector2D(1344.0f, 60.0f), 2);

	BtnStartDuoMatch = AddPrimaryButton(WidgetTree, WaitPanel, TEXT("开始双人对决"), UiStyle::FontSizeTitle,
		FVector2D(240.0f, 566.0f), FVector2D(400.0f, 90.0f), 4);
	BtnLeaveDuoRoom = AddDangerOutlineButton(WidgetTree, WaitPanel, TEXT("离开房间"), UiStyle::FontSizeTitle,
		FVector2D(704.0f, 566.0f), FVector2D(400.0f, 90.0f), 4);

	WaitPanel->SetVisibility(ESlateVisibility::Collapsed);
	DuoOverlay->SetVisibility(ESlateVisibility::Collapsed);
}

//按当前登录态与活跃对局刷新界面显示
void UCleanSoftTissueLobbyWidget::RefreshView()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;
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
		if (InputDisplayName)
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
		TxtResumeInfo->SetText(FText::FromString(FString::Printf(TEXT("检测到未完成对局 (%s)，可点击右侧「继续对局」恢复进度"), *Profile.ActiveMatchId.Left(18))));
	}
	RefreshStatsDisplay();
}

//刷新顶栏与历史弹窗中的战绩统计
void UCleanSoftTissueLobbyWidget::RefreshStatsDisplay()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	const FCleanSoftTissuePlayerStats& Stats = MatchSub->GetPlayerStats();
	const int32 EloValue = Stats.bLoaded ? Stats.EloRating : MatchSub->GetUserProfile().EloRating;
	if (TxtPlayerStats)
	{
		if (Stats.bLoaded)
		{
			TxtPlayerStats->SetText(FText::FromString(FString::Printf(
				TEXT("积分 %d  |  胜率 %.1f%%  |  连胜 %d (最高 %d)  |  幽灵池 %d"),
				EloValue, Stats.WinRatePct, Stats.CurrentWinStreak, Stats.BestWinStreak, Stats.GhostPoolCount)));
		}
		else
		{
			TxtPlayerStats->SetText(FText::FromString(FString::Printf(
				TEXT("随机匹配积分 %d  |  点击「战报历史」查看战绩与幽灵池"), EloValue)));
		}
	}
	if (TxtHistoryStatsBanner)
	{
		TxtHistoryStatsBanner->SetText(FText::FromString(FString::Printf(
			TEXT("积分 %d   |   随机匹配 %d 局（十胜 %d 次）   |   小局 %d 胜 %d 负（胜率 %.1f%%）   |   当前连胜 %d / 最高 %d   |   幽灵池 %d 份"),
			EloValue, Stats.TotalMatches, Stats.TotalTenWins,
			Stats.BattleWins, Stats.BattleLosses, Stats.WinRatePct,
			Stats.CurrentWinStreak, Stats.BestWinStreak, Stats.GhostPoolCount)));
	}
}

//按当前历史对局缓存刷新弹窗内容
void UCleanSoftTissueLobbyWidget::RefreshHistoryModal()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}

	RefreshStatsDisplay();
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

//按当前双人房状态刷新建房进房与等待视图
void UCleanSoftTissueLobbyWidget::RefreshDuoRoomModal()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	const FCleanSoftTissueRoomInfo& Room = MatchSub->GetCurrentRoom();
	const bool bInWaiting = Room.bInRoom;
	if (PanelDuoEntry)
	{
		PanelDuoEntry->SetVisibility(bInWaiting ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (PanelDuoWaiting)
	{
		PanelDuoWaiting->SetVisibility(bInWaiting ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (!bInWaiting)
	{
		return;
	}

	if (TxtDuoRoomCode)
	{
		TxtDuoRoomCode->SetText(FText::FromString(FString::Printf(TEXT("房间码：%s   （%d 心 · %d 秒/回合）"),
			*Room.RoomCode, Room.MaxLives, Room.TurnDurationSec)));
	}
	if (TxtDuoHostName)
	{
		TxtDuoHostName->SetText(FText::FromString(Room.HostDisplayName.IsEmpty() ? TEXT("房主") : Room.HostDisplayName));
	}
	if (TxtDuoGuestName)
	{
		if (Room.GuestUserId.IsEmpty())
		{
			TxtDuoGuestName->SetText(FText::FromString(TEXT("等待好友输入房间码加入...")));
			TxtDuoGuestName->SetColorAndOpacity(FSlateColor(UiStyle::InkDim));
		}
		else
		{
			TxtDuoGuestName->SetText(FText::FromString(Room.GuestDisplayName.IsEmpty() ? TEXT("已就位好友") : Room.GuestDisplayName));
			TxtDuoGuestName->SetColorAndOpacity(FSlateColor(UiStyle::Green));
		}
	}
	if (TxtDuoRoomStatus)
	{
		if (Room.bIsHost)
		{
			TxtDuoRoomStatus->SetText(FText::FromString(Room.bCanStart
				? TEXT("好友已就位！点击「开始双人对决」，双方立即同步进入第 1 回合商店")
				: TEXT("请把上方 4 位房间码告知好友（本机双开PIE将自动分配不同游客账号）")));
		}
		else
		{
			TxtDuoRoomStatus->SetText(FText::FromString(TEXT("已成功入座，等待房主点击「开始双人对决」后自动同步进局...")));
		}
	}
	if (BtnStartDuoMatch)
	{
		BtnStartDuoMatch->SetVisibility(Room.bIsHost ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		BtnStartDuoMatch->SetIsEnabled(Room.bCanStart);
	}
}

//更新底部状态提示
void UCleanSoftTissueLobbyWidget::SetToastMessage(const FString& Message, bool bIsError)
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;
	const FSlateColor ToastColor(bIsError ? UiStyle::Vermilion : UiStyle::Green);
	if (TxtToast)
	{
		TxtToast->SetText(FText::FromString(Message));
		TxtToast->SetColorAndOpacity(ToastColor);
	}
	if (TxtModeToast)
	{
		TxtModeToast->SetText(FText::FromString(Message));
		TxtModeToast->SetColorAndOpacity(ToastColor);
	}
}
//*******************************************************************界面刷新*******************************************************************//


//*******************************************************************界面导航*******************************************************************//
//切回大厅主菜单屏
void UCleanSoftTissueLobbyWidget::ShowMainMenu()
{
	if (PanelMainMenu)
	{
		PanelMainMenu->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	if (PanelModeSelect)
	{
		PanelModeSelect->SetVisibility(ESlateVisibility::Collapsed);
	}
}

//切到模式选择屏并定位指定模式
void UCleanSoftTissueLobbyWidget::ShowModeSelect(int32 ModeIndex)
{
	FocusedModeIndex = ModeIndex;
	if (PanelMainMenu)
	{
		PanelMainMenu->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (PanelModeSelect)
	{
		PanelModeSelect->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	RefreshModeSelectCards();
}

//按当前定位模式刷新三张模式详情卡底板
void UCleanSoftTissueLobbyWidget::RefreshModeSelectCards()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;
	if (ImgModeCardSolo)
	{
		ImgModeCardSolo->SetBrush(FocusedModeIndex == 0 ? UiStyle::MakeGreenCardBrush() : UiStyle::MakeCardBrush());
	}
	if (ImgModeCardMatch)
	{
		ImgModeCardMatch->SetBrush(FocusedModeIndex == 1 ? UiStyle::MakeGreenCardBrush() : UiStyle::MakeCardBrush());
	}
	if (ImgModeCardDuo)
	{
		ImgModeCardDuo->SetBrush(FocusedModeIndex == 2 ? UiStyle::MakeGreenCardBrush() : UiStyle::MakeCardBrush());
	}
}

//校验登录与未完成对局并给出提示
bool UCleanSoftTissueLobbyWidget::PassModeEntryGate(bool bIsDuoMode)
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return false;
	}
	if (!MatchSub->IsLoggedIn())
	{
		SetToastMessage(TEXT("尚未登录服务端，请先启动本地服务端并点击重连"), true);
		MatchSub->LoginGuest();
		return false;
	}
	if (!MatchSub->GetUserProfile().ActiveMatchId.IsEmpty())
	{
		SetToastMessage(bIsDuoMode
			? TEXT("已有未完成对局，请先点击上方「继续对局」恢复或「放弃旧局」")
			: TEXT("已有未完成对局，请点击上方「继续对局」或「放弃旧局」"), true);
		return false;
	}
	return true;
}
//*******************************************************************界面导航*******************************************************************//


//*******************************************************************按钮回调*******************************************************************//
//提交昵称修改
void UCleanSoftTissueLobbyWidget::OnClickRename()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub || !InputDisplayName)
	{
		return;
	}
	const FString NewName = InputDisplayName->GetText().ToString().TrimStartAndEnd();
	if (NewName.IsEmpty())
	{
		SetToastMessage(TEXT("昵称不能为空"), true);
		return;
	}
	SetToastMessage(TEXT("正在保存新道号..."));
	MatchSub->UpdateDisplayName(NewName);
}

//重新执行游客登录
void UCleanSoftTissueLobbyWidget::OnClickReconnect()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	SetToastMessage(TEXT("正在重新连接服务端并执行游客登录..."));
	MatchSub->LoginGuest();
}

//打开战绩与历史战报弹窗
void UCleanSoftTissueLobbyWidget::OnClickOpenHistory()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub || !MatchSub->IsLoggedIn())
	{
		SetToastMessage(TEXT("尚未登录服务端，请先完成游客登录"), true);
		return;
	}
	if (PanelHistoryModal)
	{
		PanelHistoryModal->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	SelectedHistoryMatchIndex = 0;
	HistoryBattlePage = 0;
	RefreshHistoryModal();
	MatchSub->FetchMatchHistory();
}

//关闭历史战报弹窗
void UCleanSoftTissueLobbyWidget::OnClickCloseHistory()
{
	if (PanelHistoryModal)
	{
		PanelHistoryModal->SetVisibility(ESlateVisibility::Collapsed);
	}
}

//刷新历史战报与战绩统计
void UCleanSoftTissueLobbyWidget::OnClickRefreshHistory()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->FetchMatchHistory();
	}
}

//历史战报翻上一页
void UCleanSoftTissueLobbyWidget::OnClickHistoryPrevPage()
{
	if (HistoryBattlePage > 0)
	{
		--HistoryBattlePage;
		RefreshHistoryModal();
	}
}

//历史战报翻下一页
void UCleanSoftTissueLobbyWidget::OnClickHistoryNextPage()
{
	++HistoryBattlePage;
	RefreshHistoryModal();
}

//继续未完成对局
void UCleanSoftTissueLobbyWidget::OnClickResumeMatch()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	const FString ActiveId = MatchSub->GetUserProfile().ActiveMatchId;
	if (ActiveId.IsEmpty())
	{
		SetToastMessage(TEXT("当前没有可恢复的对局"), true);
		return;
	}
	bPendingAbandonForNewSolo = false;
	SetToastMessage(TEXT("正在拉取对局进度..."));
	MatchSub->ResumeMatch(ActiveId);
}

//放弃未完成旧局
void UCleanSoftTissueLobbyWidget::OnClickAbandonActive()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	const FString ActiveId = MatchSub->GetUserProfile().ActiveMatchId;
	if (ActiveId.IsEmpty())
	{
		return;
	}
	bPendingAbandonForNewSolo = true;
	SetToastMessage(TEXT("正在加载旧局并执行放弃..."));
	MatchSub->ResumeMatch(ActiveId);
}

//通过门禁后切到模式选择屏单机卡
void UCleanSoftTissueLobbyWidget::OnClickStartSolo()
{
	if (!PassModeEntryGate(false))
	{
		return;
	}
	bPendingAbandonForNewSolo = false;
	ShowModeSelect(0);
}

//开启随机匹配（异步真人幽灵池）
void UCleanSoftTissueLobbyWidget::OnClickRandomMatch()
{
	if (!PassModeEntryGate(false))
	{
		return;
	}
	bPendingAbandonForNewSolo = false;
	ShowModeSelect(1);
}

//模式选择屏开启单机游玩爬塔
void UCleanSoftTissueLobbyWidget::OnClickConfirmSoloMode()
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
	bPendingAbandonForNewSolo = false;
	SetToastMessage(TEXT("正在创建单机爬塔对局..."));
	MatchSub->StartMatch(TEXT("solo"));
}

//模式选择屏开启随机匹配
void UCleanSoftTissueLobbyWidget::OnClickConfirmMatchMode()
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
	bPendingAbandonForNewSolo = false;
	SetToastMessage(TEXT("正在开启随机匹配（异步真人幽灵池）对局..."));
	MatchSub->StartMatch(TEXT("match"));
}

//通过门禁后切到模式选择屏双人对战卡
void UCleanSoftTissueLobbyWidget::OnClickDuoMatch()
{
	if (!PassModeEntryGate(true))
	{
		return;
	}
	ShowModeSelect(2);
}

//模式选择屏打开双人对战好友房间弹窗
void UCleanSoftTissueLobbyWidget::OnClickConfirmDuoMode()
{
	if (!PassModeEntryGate(true))
	{
		return;
	}
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (PanelDuoRoomModal)
	{
		PanelDuoRoomModal->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	RefreshDuoRoomModal();
	if (!MatchSub->IsRequestInFlight())
	{
		MatchSub->FetchCurrentRoom();
	}
}

//模式选择屏返回大厅主菜单
void UCleanSoftTissueLobbyWidget::OnClickReturnMainMenu()
{
	ShowMainMenu();
}

//关闭双人房间弹窗
void UCleanSoftTissueLobbyWidget::OnClickCloseDuoModal()
{
	if (PanelDuoRoomModal)
	{
		PanelDuoRoomModal->SetVisibility(ESlateVisibility::Collapsed);
	}
}

//创建4位房间码好友双人房
void UCleanSoftTissueLobbyWidget::OnClickCreateDuoRoom()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		SetToastMessage(TEXT("正在创建 4 位房间码双人房..."));
		MatchSub->CreateDuoRoom(6, 60);
	}
}

//按输入房间码加入好友双人房
void UCleanSoftTissueLobbyWidget::OnClickJoinDuoRoom()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub || !InputDuoRoomCode)
	{
		return;
	}
	const FString Code = InputDuoRoomCode->GetText().ToString().TrimStartAndEnd().ToUpper();
	if (Code.IsEmpty())
	{
		SetToastMessage(TEXT("请先输入 4 位房间码"), true);
		return;
	}
	SetToastMessage(FString::Printf(TEXT("正在加入房间 %s..."), *Code));
	MatchSub->JoinDuoRoom(Code);
}

//复制当前4位房间码至剪贴板
void UCleanSoftTissueLobbyWidget::OnClickCopyDuoRoomCode()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		const FString Code = MatchSub->GetCurrentRoom().RoomCode;
		if (!Code.IsEmpty())
		{
			FPlatformApplicationMisc::ClipboardCopy(*Code);
			SetToastMessage(FString::Printf(TEXT("已复制房间码 %s 至剪贴板！"), *Code));
		}
	}
}

//由房主正式开始双人对局
void UCleanSoftTissueLobbyWidget::OnClickStartDuoMatch()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		SetToastMessage(TEXT("正在同步双方开启双人 1v1 对局..."));
		MatchSub->StartDuoRoom();
	}
}

//退出当前等待中的双人房间
void UCleanSoftTissueLobbyWidget::OnClickLeaveDuoRoom()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		SetToastMessage(TEXT("正在退出双人房间..."));
		MatchSub->LeaveDuoRoom();
	}
}

//进入演武测试配装台
void UCleanSoftTissueLobbyWidget::OnClickBattleTest()
{
	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
	{
		FString SwitchErr;
		ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Default")), false), SwitchErr);
	}
}

void UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch0() { HandleSelectHistoryMatch(0); }
void UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch1() { HandleSelectHistoryMatch(1); }
void UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch2() { HandleSelectHistoryMatch(2); }
void UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch3() { HandleSelectHistoryMatch(3); }
void UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch4() { HandleSelectHistoryMatch(4); }
void UCleanSoftTissueLobbyWidget::OnClickSelectHistoryMatch5() { HandleSelectHistoryMatch(5); }

void UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle0() { HandleReplayHistoryBattle(0); }
void UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle1() { HandleReplayHistoryBattle(1); }
void UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle2() { HandleReplayHistoryBattle(2); }
void UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle3() { HandleReplayHistoryBattle(3); }
void UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle4() { HandleReplayHistoryBattle(4); }
void UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle5() { HandleReplayHistoryBattle(5); }
void UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle6() { HandleReplayHistoryBattle(6); }
void UCleanSoftTissueLobbyWidget::OnClickReplayHistoryBattle7() { HandleReplayHistoryBattle(7); }

//选中指定历史对局并展开其战报列表
void UCleanSoftTissueLobbyWidget::HandleSelectHistoryMatch(int32 RowIndex)
{
	SelectedHistoryMatchIndex = RowIndex;
	HistoryBattlePage = 0;
	RefreshHistoryModal();
}

//按当前页下标发起历史战报重播
void UCleanSoftTissueLobbyWidget::HandleReplayHistoryBattle(int32 RowIndex)
{
	if (!DisplayedBattleIds.IsValidIndex(RowIndex) || DisplayedBattleIds[RowIndex].IsEmpty())
	{
		return;
	}
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	const FString BattleId = DisplayedBattleIds[RowIndex];
	MatchSub->BeginHistoryReplay(BattleId);
	if (PanelHistoryModal)
	{
		PanelHistoryModal->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
	{
		FString SwitchErr;
		ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Match")), false), SwitchErr);
	}
}
//*******************************************************************按钮回调*******************************************************************//


//*******************************************************************子系统回调*******************************************************************//
//响应登录与改名结果
void UCleanSoftTissueLobbyWidget::HandleAuthUpdated(bool bSuccess, const FString& ErrorMessage)
{
	RefreshView();
	if (bSuccess)
	{
		SetToastMessage(TEXT("游客登录成功！可开始「单机游玩」或「随机匹配（异步幽灵池）」，或点右上角「战报历史」重看往期战报。"));
		if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
		{
			if (!MatchSub->IsRequestInFlight())
			{
				MatchSub->FetchMatchHistory();
			}
		}
	}
	else
	{
		SetToastMessage(FString::Printf(TEXT("登录失败：%s"), *ErrorMessage), true);
	}
}

//开局或恢复成功后切入Scenario.Match
void UCleanSoftTissueLobbyWidget::HandleMatchStateUpdated(const FCleanSoftTissueMatchModel& MatchModel, const FCleanSoftTissueBuildModel& BuildModel)
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (bPendingAbandonForNewSolo && MatchSub)
	{
		if (MatchModel.Phase == ECleanSoftTissueMatchPhase::Abandoned || MatchModel.Phase == ECleanSoftTissueMatchPhase::Finished)
		{
			bPendingAbandonForNewSolo = false;
			MatchSub->ClearLocalMatchState();
			RefreshView();
			SetToastMessage(TEXT("旧对局已放弃，现在可以开启新的单机游玩或随机匹配对局。"));
			return;
		}
		MatchSub->AbandonMatch();
		return;
	}

	if (!MatchModel.bHasActiveMatch)
	{
		RefreshView();
		return;
	}

	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
	{
		FString SwitchErr;
		ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Match")), false), SwitchErr);
	}
}

//提示请求失败原因
void UCleanSoftTissueLobbyWidget::HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage)
{
	bPendingAbandonForNewSolo = false;
	RefreshView();
	SetToastMessage(FString::Printf(TEXT("%s 失败：%s"), *ActionName, *ErrorMessage), true);
}

//刷新历史对局与战绩统计
void UCleanSoftTissueLobbyWidget::HandleMatchHistoryUpdated(const FCleanSoftTissuePlayerStats& Stats, const TArray<FCleanSoftTissueMatchHistoryItem>& HistoryMatches)
{
	RefreshStatsDisplay();
	if (PanelHistoryModal && PanelHistoryModal->GetVisibility() != ESlateVisibility::Collapsed)
	{
		RefreshHistoryModal();
	}
}

//响应双人房成员变化与开局通知
void UCleanSoftTissueLobbyWidget::HandleRoomUpdated(const FCleanSoftTissueRoomInfo& RoomInfo)
{
	RefreshDuoRoomModal();
	if (RoomInfo.Status == TEXT("closed"))
	{
		SetToastMessage(TEXT("双人房间已关闭或房主已离开"));
	}
	else if (RoomInfo.Status == TEXT("in_match"))
	{
		if (PanelDuoRoomModal)
		{
			PanelDuoRoomModal->SetVisibility(ESlateVisibility::Collapsed);
		}
		SetToastMessage(TEXT("房主已开局，正在同步进入双人对战..."));
	}
	else if (RoomInfo.bInRoom)
	{
		if (PanelDuoRoomModal)
		{
			PanelDuoRoomModal->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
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
void UCleanSoftTissueLobbyWidget::HandleWebSocketStateChanged(bool bConnected)
{
	RefreshView();
}
//*******************************************************************子系统回调*******************************************************************//


//*******************************************************************返回大厅浮标*******************************************************************//
//构建右上角返回大厅按钮
TSharedRef<SWidget> UCleanSoftTissueReturnLobbyOverlay::RebuildWidget()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Root;

		BtnReturnLobby = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle ButtonStyle = BtnReturnLobby->GetStyle();
		ButtonStyle.Normal = UiStyle::MakePillBrush(UiStyle::Card, 44.0f, UiStyle::Green, UiStyle::EmphasisWidth);
		ButtonStyle.Hovered = UiStyle::MakePillBrush(UiStyle::GreenLight, 44.0f, UiStyle::Green, UiStyle::EmphasisWidth);
		ButtonStyle.Pressed = UiStyle::MakePillBrush(UiStyle::GreenLight, 44.0f, UiStyle::Green, UiStyle::EmphasisWidth);
		ButtonStyle.NormalPadding = FMargin(0.0f);
		ButtonStyle.PressedPadding = FMargin(0.0f);
		BtnReturnLobby->SetStyle(ButtonStyle);

		UTextBlock* Txt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Txt->SetText(FText::FromString(TEXT("← 返回大厅")));
		FSlateFontInfo FontInfo = Txt->GetFont();
		FontInfo.Size = UiStyle::FontSizeBody;
		Txt->SetFont(FontInfo);
		Txt->SetColorAndOpacity(FSlateColor(UiStyle::Green));
		Txt->SetJustification(ETextJustify::Center);
		Txt->SetVisibility(ESlateVisibility::HitTestInvisible);
		BtnReturnLobby->AddChild(Txt);
		if (UButtonSlot* BtnSlot = Cast<UButtonSlot>(Txt->Slot))
		{
			BtnSlot->SetHorizontalAlignment(HAlign_Center);
			BtnSlot->SetVerticalAlignment(VAlign_Center);
		}

		if (UCanvasPanelSlot* ReturnSlot = Root->AddChildToCanvas(BtnReturnLobby))
		{
			ReturnSlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
			ReturnSlot->SetAlignment(FVector2D(1.0f, 0.0f));
			ReturnSlot->SetPosition(FVector2D(-54.0f, 24.0f));
			ReturnSlot->SetSize(FVector2D(156.0f, 44.0f));
			ReturnSlot->SetZOrder(50);
		}
	}
	return Super::RebuildWidget();
}

//绑定点击切回Scenario.Lobby
void UCleanSoftTissueReturnLobbyOverlay::NativeConstruct()
{
	Super::NativeConstruct();
	if (!bBound && BtnReturnLobby)
	{
		bBound = true;
		BtnReturnLobby->OnClicked.AddDynamic(this, &UCleanSoftTissueReturnLobbyOverlay::OnClickReturnLobby);
	}
}

//切换回主大厅玩法
void UCleanSoftTissueReturnLobbyOverlay::OnClickReturnLobby()
{
	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
	{
		FString SwitchErr;
		ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Lobby")), false), SwitchErr);
	}
}
//*******************************************************************返回大厅浮标*******************************************************************//
