#include "Gameplay/Lobby/CleanSoftTissueLobbyWidget.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Network/CleanSoftTissueNetworkSubsystem.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioSubsystem.h"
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

namespace CleanSoftTissueLobbyWidgetPrivate
{
	constexpr float DesignWidth = 1920.0f;
	constexpr float DesignHeight = 1080.0f;

	FLinearColor Srgb(uint8 R, uint8 G, uint8 B, uint8 A = 255)
	{
		return FLinearColor::FromSRGBColor(FColor(R, G, B, A));
	}

	const FLinearColor ColPaper = Srgb(0xF6, 0xF0, 0xE3);
	const FLinearColor ColPaper2 = Srgb(0xED, 0xE6, 0xD5);
	const FLinearColor ColSheet = Srgb(0xFC, 0xF9, 0xF1);
	const FLinearColor ColInk = Srgb(0x11, 0x1B, 0x1C);
	const FLinearColor ColInkMid = Srgb(0x2B, 0x3B, 0x3C);
	const FLinearColor ColInkDim = Srgb(0x56, 0x67, 0x68);
	const FLinearColor ColRule = Srgb(0xC8, 0xC0, 0xAF);
	const FLinearColor ColQinglu = Srgb(0x1B, 0x5D, 0x60);
	const FLinearColor ColQingluHover = Srgb(0x14, 0x4B, 0x4D);
	const FLinearColor ColQingluFill = Srgb(0xD3, 0xE9, 0xE5);
	const FLinearColor ColSeal = Srgb(0xB3, 0x34, 0x29);
	const FLinearColor ColSealHover = Srgb(0x96, 0x28, 0x1E);
	const FLinearColor ColGoldFill = Srgb(0xF9, 0xF2, 0xDF);
	const FLinearColor ColGoldBorder = Srgb(0xB9, 0x8B, 0x38);
	const FLinearColor ColGoldText = Srgb(0x8F, 0x60, 0x12);
	const FLinearColor ColMuted = Srgb(0xDF, 0xD8, 0xC8);
	const FLinearColor ColScrim = FLinearColor(0.06f, 0.09f, 0.10f, 0.65f);
	const FLinearColor ColClear = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);

	UTexture2D* GetWhiteTex()
	{
		static UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
		return Tex;
	}

	FSlateBrush MakeBoxBrush(const FLinearColor& Fill, float Radius = 0.0f, const FLinearColor& Border = ColClear, float BorderWidth = 0.0f)
	{
		FSlateBrush Brush;
		if (UTexture2D* Tex = GetWhiteTex())
		{
			Brush.SetResourceObject(Tex);
		}
		if (Radius > 0.0f || BorderWidth > 0.0f)
		{
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
			Brush.OutlineSettings.Color = Border;
			Brush.OutlineSettings.Width = BorderWidth;
		}
		else
		{
			Brush.DrawAs = ESlateBrushDrawType::Box;
		}
		Brush.TintColor = FSlateColor(Fill);
		return Brush;
	}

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

	UImage* AddPanelBg(UWidgetTree* Tree, UCanvasPanel* Canvas, const FLinearColor& Fill, FVector2D Pos, FVector2D Size, int32 ZOrder,
		float Radius = 0.0f, const FLinearColor& Border = ColClear, float BorderWidth = 0.0f)
	{
		UImage* Img = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		Img->SetBrush(MakeBoxBrush(Fill, Radius, Border, BorderWidth));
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

	UButton* AddStyledButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, int32 FontSize,
		const FLinearColor& NormalBg, const FLinearColor& HoverBg, const FLinearColor& TextColor,
		FVector2D Pos, FVector2D Size, int32 ZOrder = 4, const FLinearColor& BorderColor = ColClear, float BorderWidth = 0.0f)
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle Style = Btn->GetStyle();
		Style.Normal = MakeBoxBrush(NormalBg, 6.0f, BorderColor, BorderWidth);
		Style.Hovered = MakeBoxBrush(HoverBg, 6.0f, BorderColor, BorderWidth);
		Style.Pressed = MakeBoxBrush(HoverBg, 6.0f, BorderColor, BorderWidth);
		Style.Disabled = MakeBoxBrush(ColMuted, 6.0f, ColRule, 1.0f);
		Btn->SetStyle(Style);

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
//按宋院宣卷视觉规范构建大厅控件树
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
//构建1920x1080自适应缩放画布与全部控件
void UCleanSoftTissueLobbyWidget::BuildWidgetTree()
{
	using namespace CleanSoftTissueLobbyWidgetPrivate;
	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = RootCanvas;

	//全屏宣纸底色
	UImage* FullBg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FullBg->SetBrush(MakeBoxBrush(ColPaper));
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

	//1. 顶栏装裱
	AddPanelBg(WidgetTree, Canvas, ColSheet, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, 116.0f), 1, 0.0f, ColRule, 1.0f);
	AddPanelBg(WidgetTree, Canvas, ColSeal, FVector2D(64.0f, 28.0f), FVector2D(60.0f, 60.0f), 2, 6.0f);
	AddLabel(WidgetTree, Canvas, TEXT("论剑"), 22, ColSheet, FVector2D(64.0f, 40.0f), FVector2D(60.0f, 36.0f), 3, ETextJustify::Center);
	AddLabel(WidgetTree, Canvas, TEXT("清风剑域 · 灵宠论剑"), 32, ColInk, FVector2D(144.0f, 22.0f), FVector2D(520.0f, 44.0f), 3);
	AddLabel(WidgetTree, Canvas, TEXT("轻联网策略构筑 · 权威战报演出"), 15, ColInkDim, FVector2D(146.0f, 68.0f), FVector2D(520.0f, 28.0f), 3);

	//右上角联机，战绩与昵称栏
	TxtServerStatus = AddLabel(WidgetTree, Canvas, TEXT("连接服务端中..."), 14, ColQinglu, FVector2D(620.0f, 16.0f), FVector2D(520.0f, 24.0f), 3, ETextJustify::Right);
	TxtUserId = AddLabel(WidgetTree, Canvas, TEXT("游客身份未就绪"), 13, ColInkDim, FVector2D(620.0f, 44.0f), FVector2D(520.0f, 24.0f), 3, ETextJustify::Right);
	TxtPlayerStats = AddLabel(WidgetTree, Canvas, TEXT("随机匹配积分 1000  |  胜率 --  |  连胜 0  |  幽灵池 0"), 13, ColGoldText, FVector2D(620.0f, 74.0f), FVector2D(520.0f, 24.0f), 3, ETextJustify::Right);

	InputDisplayName = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	InputDisplayName->SetHintText(FText::FromString(TEXT("输入道号昵称")));
	Place(Canvas, InputDisplayName, FVector2D(1164.0f, 32.0f), FVector2D(216.0f, 50.0f), 4);

	BtnRename = AddStyledButton(WidgetTree, Canvas, TEXT("改名"), 15, ColQinglu, ColQingluHover, ColSheet,
		FVector2D(1392.0f, 32.0f), FVector2D(94.0f, 50.0f), 4);
	BtnOpenHistory = AddStyledButton(WidgetTree, Canvas, TEXT("战报历史"), 15, ColGoldFill, ColPaper, ColGoldText,
		FVector2D(1498.0f, 32.0f), FVector2D(164.0f, 50.0f), 4, ColGoldBorder, 1.5f);
	BtnReconnect = AddStyledButton(WidgetTree, Canvas, TEXT("重连登录"), 15, ColPaper2, ColQingluFill, ColInk,
		FVector2D(1674.0f, 32.0f), FVector2D(170.0f, 50.0f), 4, ColQinglu, 1.5f);

	//2. 未完成对局恢复横幅
	UCanvasPanel* ResumeBanner = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, ResumeBanner, FVector2D(98.0f, 144.0f), FVector2D(1724.0f, 82.0f), 3);
	PanelResumeBanner = ResumeBanner;
	AddPanelBg(WidgetTree, ResumeBanner, ColGoldFill, FVector2D(0.0f, 0.0f), FVector2D(1724.0f, 82.0f), 0, 8.0f, ColGoldBorder, 2.0f);
	TxtResumeInfo = AddLabel(WidgetTree, ResumeBanner, TEXT("检测到未完成的对局，可继续上次进度或放弃重开"), 20, ColGoldText,
		FVector2D(32.0f, 24.0f), FVector2D(1160.0f, 36.0f), 2);
	BtnResumeMatch = AddStyledButton(WidgetTree, ResumeBanner, TEXT("继续对局"), 18, ColQinglu, ColQingluHover, ColSheet,
		FVector2D(1300.0f, 16.0f), FVector2D(196.0f, 50.0f), 3);
	BtnAbandonActive = AddStyledButton(WidgetTree, ResumeBanner, TEXT("放弃旧局"), 18, ColSheet, ColPaper2, ColSeal,
		FVector2D(1514.0f, 16.0f), FVector2D(180.0f, 50.0f), 3, ColSeal, 1.5f);
	ResumeBanner->SetVisibility(ESlateVisibility::Collapsed);

	//3. 四大玩法主入口卡片
	struct FModeCardSpec
	{
		const TCHAR* Seal;
		const TCHAR* Title;
		const TCHAR* SubTitle;
		const TCHAR* Desc;
		const TCHAR* BtnText;
		FLinearColor Accent;
		FLinearColor BtnBg;
		FLinearColor BtnHover;
		FLinearColor BtnTextCol;
		bool bPrimary;
	};

	const FModeCardSpec Cards[4] = {
		{
			TEXT("爬塔"),
			TEXT("单机游玩"),
			TEXT("AI妖兽与妖王 · 15关阶梯挑战"),
			TEXT("5心10胜通关，每回合10金+1次免费刷新。\n购置灵宠、主动招式、6门秘术与丹药，同名自动升至三星，无回合倒计时。"),
			TEXT("开始单机游玩"),
			ColSeal, ColSeal, ColSealHover, ColSheet, true
		},
		{
			TEXT("幽灵"),
			TEXT("随机匹配"),
			TEXT("异步真人幽灵池 · 0秒秒匹"),
			TEXT("5心10胜异步真人镜像对抗，按同回合/相近胜场抽样真实玩家阵容（冷启动自动回退AI），累计积分、胜率、连胜与历史战报回放。"),
			TEXT("开始随机匹配"),
			ColQinglu, ColQinglu, ColQingluHover, ColSheet, true
		},
		{
			TEXT("双人"),
			TEXT("双人对战"),
			TEXT("房间码好友实时 1v1 同桌"),
			TEXT("创建4位房间码邀请好友同桌对决，默认6心决胜，每回合60秒倒计时+3秒宽限自动锁阵，WebSocket实时推送并支持断线重连。"),
			TEXT("进入双人房间"),
			ColGoldBorder, ColGoldBorder, ColGoldText, ColSheet, true
		},
		{
			TEXT("演武"),
			TEXT("演武测试"),
			TEXT("自由配装与权威战报沙盒"),
			TEXT("无经济与心数限制，自由任选灵宠、主动大招、任意数量秘术与挑战强敌，直连服务端模拟战报验证数值与特效。"),
			TEXT("进入演武测试"),
			ColQinglu, ColQinglu, ColQingluHover, ColSheet, true
		},
	};

	const float CardStartX = 98.0f;
	const float CardY = 258.0f;
	const float CardW = 410.0f;
	const float CardH = 610.0f;
	const float CardGap = 28.0f;

	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FModeCardSpec& Spec = Cards[Index];
		const float X = CardStartX + Index * (CardW + CardGap);
		const FLinearColor BorderCol = Spec.bPrimary ? Spec.Accent : ColRule;

		AddPanelBg(WidgetTree, Canvas, ColSheet, FVector2D(X, CardY), FVector2D(CardW, CardH), 2, 10.0f, BorderCol, Spec.bPrimary ? 2.5f : 1.5f);
		AddPanelBg(WidgetTree, Canvas, Spec.Accent, FVector2D(X, CardY), FVector2D(CardW, 8.0f), 3);

		AddPanelBg(WidgetTree, Canvas, Spec.Accent, FVector2D(X + 32.0f, CardY + 42.0f), FVector2D(72.0f, 36.0f), 3, 4.0f);
		AddLabel(WidgetTree, Canvas, Spec.Seal, 16, ColSheet, FVector2D(X + 32.0f, CardY + 48.0f), FVector2D(72.0f, 26.0f), 4, ETextJustify::Center);

		AddLabel(WidgetTree, Canvas, Spec.Title, 32, ColInk, FVector2D(X + 32.0f, CardY + 104.0f), FVector2D(CardW - 64.0f, 44.0f), 3);
		AddLabel(WidgetTree, Canvas, Spec.SubTitle, 16, Spec.Accent, FVector2D(X + 32.0f, CardY + 158.0f), FVector2D(CardW - 64.0f, 32.0f), 3);
		AddPanelBg(WidgetTree, Canvas, ColRule, FVector2D(X + 32.0f, CardY + 206.0f), FVector2D(CardW - 64.0f, 1.5f), 3);
		AddLabel(WidgetTree, Canvas, Spec.Desc, 16, ColInkMid, FVector2D(X + 32.0f, CardY + 230.0f), FVector2D(CardW - 64.0f, 240.0f), 3, ETextJustify::Left, true);

		UButton* ActionBtn = AddStyledButton(WidgetTree, Canvas, Spec.BtnText, 20, Spec.BtnBg, Spec.BtnHover, Spec.BtnTextCol,
			FVector2D(X + 32.0f, CardY + CardH - 96.0f), FVector2D(CardW - 64.0f, 64.0f), 4);

		if (Index == 0) BtnStartSolo = ActionBtn;
		else if (Index == 1) BtnRandomMatch = ActionBtn;
		else if (Index == 2) BtnDuoMatch = ActionBtn;
		else BtnBattleTest = ActionBtn;
	}

	//4. 底部状态栏
	AddPanelBg(WidgetTree, Canvas, ColPaper2, FVector2D(98.0f, 922.0f), FVector2D(1724.0f, 88.0f), 2, 8.0f, ColRule, 1.0f);
	TxtToast = AddLabel(WidgetTree, Canvas, TEXT("正在自动执行游客登录，请确保本地服务端 Server\\scripts\\run_local.bat 已运行..."),
		17, ColInkMid, FVector2D(128.0f, 950.0f), FVector2D(1664.0f, 36.0f), 3, ETextJustify::Center);

	//5. 战绩统计与历史战报回放弹窗
	UCanvasPanel* HistoryOverlay = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, HistoryOverlay, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 60);
	PanelHistoryModal = HistoryOverlay;
	AddPanelBg(WidgetTree, HistoryOverlay, ColScrim, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);

	const float ModalX = 160.0f;
	const float ModalY = 96.0f;
	const float ModalW = 1600.0f;
	const float ModalH = 888.0f;
	AddPanelBg(WidgetTree, HistoryOverlay, ColSheet, FVector2D(ModalX, ModalY), FVector2D(ModalW, ModalH), 1, 10.0f, ColGoldBorder, 2.5f);
	AddPanelBg(WidgetTree, HistoryOverlay, ColQinglu, FVector2D(ModalX, ModalY), FVector2D(ModalW, 8.0f), 2);
	AddLabel(WidgetTree, HistoryOverlay, TEXT("战绩统计与历史战报回放"), 28, ColInk, FVector2D(ModalX + 36.0f, ModalY + 26.0f), FVector2D(620.0f, 40.0f), 3);

	BtnRefreshHistory = AddStyledButton(WidgetTree, HistoryOverlay, TEXT("刷新战报"), 16, ColPaper2, ColQingluFill, ColInk,
		FVector2D(ModalX + ModalW - 320.0f, ModalY + 22.0f), FVector2D(132.0f, 46.0f), 4, ColQinglu, 1.5f);
	BtnCloseHistory = AddStyledButton(WidgetTree, HistoryOverlay, TEXT("关闭"), 16, ColSeal, ColSealHover, ColSheet,
		FVector2D(ModalX + ModalW - 170.0f, ModalY + 22.0f), FVector2D(132.0f, 46.0f), 4);

	//战绩统计横幅
	AddPanelBg(WidgetTree, HistoryOverlay, ColGoldFill, FVector2D(ModalX + 36.0f, ModalY + 86.0f), FVector2D(ModalW - 72.0f, 56.0f), 2, 6.0f, ColGoldBorder, 1.5f);
	TxtHistoryStatsBanner = AddLabel(WidgetTree, HistoryOverlay, TEXT("正在加载随机匹配积分、胜率、连胜与幽灵池统计..."),
		17, ColGoldText, FVector2D(ModalX + 54.0f, ModalY + 100.0f), FVector2D(ModalW - 108.0f, 30.0f), 3);

	//左栏：近期对局列表（最多6行）
	const float LeftPaneX = ModalX + 36.0f;
	const float LeftPaneY = ModalY + 162.0f;
	const float LeftPaneW = 680.0f;
	const float LeftPaneH = 692.0f;
	AddPanelBg(WidgetTree, HistoryOverlay, ColPaper, FVector2D(LeftPaneX, LeftPaneY), FVector2D(LeftPaneW, LeftPaneH), 2, 8.0f, ColRule, 1.5f);
	AddLabel(WidgetTree, HistoryOverlay, TEXT("近期对局记录（点击右侧「查看」展开各回合战报）"), 16, ColInk,
		FVector2D(LeftPaneX + 18.0f, LeftPaneY + 14.0f), FVector2D(LeftPaneW - 36.0f, 28.0f), 3);
	TxtHistoryEmpty = AddLabel(WidgetTree, HistoryOverlay, TEXT("暂无历史对局记录，完成任意回合战斗后即可在此回放。"),
		16, ColInkDim, FVector2D(LeftPaneX + 24.0f, LeftPaneY + 80.0f), FVector2D(LeftPaneW - 48.0f, 60.0f), 4, ETextJustify::Center, true);

	for (int32 Index = 0; Index < 6; ++Index)
	{
		const float RowY = LeftPaneY + 54.0f + Index * 104.0f;
		UCanvasPanel* RowPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(HistoryOverlay, RowPanel, FVector2D(LeftPaneX + 16.0f, RowY), FVector2D(LeftPaneW - 32.0f, 92.0f), 4);

		FHistoryMatchRowWidgets& Row = HistoryMatchRows[Index];
		Row.Root = RowPanel;
		Row.Bg = AddPanelBg(WidgetTree, RowPanel, ColSheet, FVector2D(0.0f, 0.0f), FVector2D(LeftPaneW - 32.0f, 92.0f), 0, 6.0f, ColRule, 1.5f);
		Row.Title = AddLabel(WidgetTree, RowPanel, TEXT(""), 17, ColInk, FVector2D(16.0f, 12.0f), FVector2D(500.0f, 28.0f), 2);
		Row.Detail = AddLabel(WidgetTree, RowPanel, TEXT(""), 14, ColInkMid, FVector2D(16.0f, 46.0f), FVector2D(500.0f, 34.0f), 2);
		Row.BtnSelect = AddStyledButton(WidgetTree, RowPanel, TEXT("查看战报"), 14, ColQinglu, ColQingluHover, ColSheet,
			FVector2D(LeftPaneW - 152.0f, 22.0f), FVector2D(104.0f, 48.0f), 3);
		RowPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	//右栏：选中对局的逐回合战报（每页8条 + 翻页）
	const float RightPaneX = LeftPaneX + LeftPaneW + 24.0f;
	const float RightPaneY = LeftPaneY;
	const float RightPaneW = ModalW - 72.0f - LeftPaneW - 24.0f;
	const float RightPaneH = LeftPaneH;
	AddPanelBg(WidgetTree, HistoryOverlay, ColPaper, FVector2D(RightPaneX, RightPaneY), FVector2D(RightPaneW, RightPaneH), 2, 8.0f, ColRule, 1.5f);
	TxtHistoryBattlesHeader = AddLabel(WidgetTree, HistoryOverlay, TEXT("该局回合战报"), 16, ColInk,
		FVector2D(RightPaneX + 18.0f, RightPaneY + 14.0f), FVector2D(RightPaneW - 36.0f, 28.0f), 3);

	for (int32 Index = 0; Index < 8; ++Index)
	{
		const float RowY = RightPaneY + 52.0f + Index * 72.0f;
		UCanvasPanel* RowPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(HistoryOverlay, RowPanel, FVector2D(RightPaneX + 16.0f, RowY), FVector2D(RightPaneW - 32.0f, 64.0f), 4);

		FHistoryBattleRowWidgets& Row = HistoryBattleRows[Index];
		Row.Root = RowPanel;
		Row.Bg = AddPanelBg(WidgetTree, RowPanel, ColSheet, FVector2D(0.0f, 0.0f), FVector2D(RightPaneW - 32.0f, 64.0f), 0, 6.0f, ColRule, 1.0f);
		Row.Title = AddLabel(WidgetTree, RowPanel, TEXT(""), 16, ColInk, FVector2D(16.0f, 8.0f), FVector2D(RightPaneW - 180.0f, 24.0f), 2);
		Row.Detail = AddLabel(WidgetTree, RowPanel, TEXT(""), 13, ColInkDim, FVector2D(16.0f, 34.0f), FVector2D(RightPaneW - 180.0f, 22.0f), 2);
		Row.BtnReplay = AddStyledButton(WidgetTree, RowPanel, TEXT("重播"), 14, ColSeal, ColSealHover, ColSheet,
			FVector2D(RightPaneW - 144.0f, 12.0f), FVector2D(96.0f, 40.0f), 3);
		RowPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	BtnHistoryPrevPage = AddStyledButton(WidgetTree, HistoryOverlay, TEXT("上一页"), 14, ColSheet, ColPaper2, ColInk,
		FVector2D(RightPaneX + 16.0f, RightPaneY + RightPaneH - 52.0f), FVector2D(110.0f, 38.0f), 4, ColRule, 1.0f);
	TxtHistoryPageInfo = AddLabel(WidgetTree, HistoryOverlay, TEXT("第 1 / 1 页"), 14, ColInkMid,
		FVector2D(RightPaneX + 140.0f, RightPaneY + RightPaneH - 44.0f), FVector2D(RightPaneW - 280.0f, 26.0f), 4, ETextJustify::Center);
	BtnHistoryNextPage = AddStyledButton(WidgetTree, HistoryOverlay, TEXT("下一页"), 14, ColSheet, ColPaper2, ColInk,
		FVector2D(RightPaneX + RightPaneW - 126.0f, RightPaneY + RightPaneH - 52.0f), FVector2D(110.0f, 38.0f), 4, ColRule, 1.0f);

	HistoryOverlay->SetVisibility(ESlateVisibility::Collapsed);

	//6. 双人好友1v1房间弹窗
	UCanvasPanel* DuoOverlay = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, DuoOverlay, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 65);
	PanelDuoRoomModal = DuoOverlay;
	AddPanelBg(WidgetTree, DuoOverlay, ColScrim, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);

	const float DuoX = 420.0f;
	const float DuoY = 210.0f;
	const float DuoW = 1080.0f;
	const float DuoH = 660.0f;
	AddPanelBg(WidgetTree, DuoOverlay, ColSheet, FVector2D(DuoX, DuoY), FVector2D(DuoW, DuoH), 1, 10.0f, ColGoldBorder, 2.5f);
	AddPanelBg(WidgetTree, DuoOverlay, ColGoldBorder, FVector2D(DuoX, DuoY), FVector2D(DuoW, 8.0f), 2);
	AddLabel(WidgetTree, DuoOverlay, TEXT("双人好友 1v1 论剑房"), 28, ColInk, FVector2D(DuoX + 36.0f, DuoY + 26.0f), FVector2D(620.0f, 40.0f), 3);
	BtnCloseDuoModal = AddStyledButton(WidgetTree, DuoOverlay, TEXT("关闭"), 16, ColPaper2, ColQingluFill, ColInk,
		FVector2D(DuoX + DuoW - 156.0f, DuoY + 22.0f), FVector2D(120.0f, 46.0f), 4, ColRule, 1.5f);

	//6a. 建房/进房入口视图
	UCanvasPanel* EntryPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(DuoOverlay, EntryPanel, FVector2D(DuoX + 36.0f, DuoY + 96.0f), FVector2D(DuoW - 72.0f, DuoH - 132.0f), 3);
	PanelDuoEntry = EntryPanel;

	//左侧：创建房间
	AddPanelBg(WidgetTree, EntryPanel, ColPaper, FVector2D(0.0f, 0.0f), FVector2D(484.0f, 510.0f), 0, 8.0f, ColGoldBorder, 1.5f);
	AddLabel(WidgetTree, EntryPanel, TEXT("创建新房间"), 24, ColInk, FVector2D(28.0f, 32.0f), FVector2D(428.0f, 36.0f), 2);
	AddLabel(WidgetTree, EntryPanel, TEXT("生成唯一 4 位大写房间码邀请好友同桌对决。\n\n· 初始道心：6 颗（先归零者负）\n· 备战限时：60 秒 + 3 秒宽限自动锁阵\n· 同桌同步：双方锁阵即刻开打，播同一场战报\n· 断线保护：重启客户端即可无缝恢复本局"),
		16, ColInkMid, FVector2D(28.0f, 88.0f), FVector2D(428.0f, 260.0f), 2, ETextJustify::Left, true);
	BtnCreateDuoRoom = AddStyledButton(WidgetTree, EntryPanel, TEXT("创建房间（生成4位房码）"), 19, ColGoldBorder, ColGoldText, ColSheet,
		FVector2D(28.0f, 402.0f), FVector2D(428.0f, 68.0f), 4);

	//右侧：输入房码加入
	AddPanelBg(WidgetTree, EntryPanel, ColPaper, FVector2D(524.0f, 0.0f), FVector2D(484.0f, 510.0f), 0, 8.0f, ColQinglu, 1.5f);
	AddLabel(WidgetTree, EntryPanel, TEXT("输入房间码加入"), 24, ColInk, FVector2D(552.0f, 32.0f), FVector2D(428.0f, 36.0f), 2);
	AddLabel(WidgetTree, EntryPanel, TEXT("输入好友报出的 4 位房间码（不区分大小写）即可入座，房主点击开战后双方自动同步进入第 1 回合商店。"),
		16, ColInkMid, FVector2D(552.0f, 88.0f), FVector2D(428.0f, 120.0f), 2, ETextJustify::Left, true);
	InputDuoRoomCode = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	InputDuoRoomCode->SetHintText(FText::FromString(TEXT("输入 4 位房间码（如 K7M9）")));
	Place(EntryPanel, InputDuoRoomCode, FVector2D(552.0f, 238.0f), FVector2D(428.0f, 58.0f), 4);
	BtnJoinDuoRoom = AddStyledButton(WidgetTree, EntryPanel, TEXT("加入好友房间"), 19, ColQinglu, ColQingluHover, ColSheet,
		FVector2D(552.0f, 402.0f), FVector2D(428.0f, 68.0f), 4);

	//6b. 等待室视图
	UCanvasPanel* WaitPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(DuoOverlay, WaitPanel, FVector2D(DuoX + 36.0f, DuoY + 96.0f), FVector2D(DuoW - 72.0f, DuoH - 132.0f), 3);
	PanelDuoWaiting = WaitPanel;

	AddPanelBg(WidgetTree, WaitPanel, ColGoldFill, FVector2D(0.0f, 0.0f), FVector2D(1008.0f, 108.0f), 0, 8.0f, ColGoldBorder, 2.0f);
	TxtDuoRoomCode = AddLabel(WidgetTree, WaitPanel, TEXT("房间码：----"), 36, ColGoldText, FVector2D(32.0f, 26.0f), FVector2D(660.0f, 56.0f), 2);
	BtnCopyDuoRoomCode = AddStyledButton(WidgetTree, WaitPanel, TEXT("复制房码"), 17, ColSheet, ColPaper2, ColGoldText,
		FVector2D(816.0f, 28.0f), FVector2D(160.0f, 52.0f), 4, ColGoldBorder, 1.5f);

	//双人席位卡
	AddPanelBg(WidgetTree, WaitPanel, ColPaper, FVector2D(0.0f, 132.0f), FVector2D(484.0f, 180.0f), 0, 8.0f, ColQinglu, 2.0f);
	AddLabel(WidgetTree, WaitPanel, TEXT("席位一 · 房主"), 15, ColQinglu, FVector2D(28.0f, 154.0f), FVector2D(428.0f, 28.0f), 2);
	TxtDuoHostName = AddLabel(WidgetTree, WaitPanel, TEXT("--"), 26, ColInk, FVector2D(28.0f, 200.0f), FVector2D(428.0f, 44.0f), 2);

	AddPanelBg(WidgetTree, WaitPanel, ColPaper, FVector2D(524.0f, 132.0f), FVector2D(484.0f, 180.0f), 0, 8.0f, ColRule, 2.0f);
	AddLabel(WidgetTree, WaitPanel, TEXT("席位二 · 挑战者"), 15, ColSeal, FVector2D(552.0f, 154.0f), FVector2D(428.0f, 28.0f), 2);
	TxtDuoGuestName = AddLabel(WidgetTree, WaitPanel, TEXT("等待好友加入..."), 24, ColInkDim, FVector2D(552.0f, 200.0f), FVector2D(428.0f, 44.0f), 2);

	TxtDuoRoomStatus = AddLabel(WidgetTree, WaitPanel, TEXT("把 4 位房间码发给好友，好友加入后即可开战"), 17, ColInkMid,
		FVector2D(0.0f, 344.0f), FVector2D(1008.0f, 44.0f), 2, ETextJustify::Center);

	BtnStartDuoMatch = AddStyledButton(WidgetTree, WaitPanel, TEXT("开始双人对决"), 20, ColSeal, ColSealHover, ColSheet,
		FVector2D(180.0f, 424.0f), FVector2D(300.0f, 68.0f), 4);
	BtnLeaveDuoRoom = AddStyledButton(WidgetTree, WaitPanel, TEXT("离开房间"), 18, ColSheet, ColPaper2, ColSeal,
		FVector2D(528.0f, 424.0f), FVector2D(300.0f, 68.0f), 4, ColSeal, 1.5f);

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
			TxtServerStatus->SetColorAndOpacity(FSlateColor(ColQinglu));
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
			TxtServerStatus->SetColorAndOpacity(FSlateColor(ColSeal));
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
			Row.Bg->SetBrush(MakeBoxBrush(bSelected ? ColQingluFill : ColSheet, 6.0f, bSelected ? ColQinglu : ColRule, bSelected ? 2.5f : 1.0f));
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
			Row.Bg->SetBrush(MakeBoxBrush(bWon ? ColSheet : ColPaper2, 6.0f, bWon ? ColQinglu : ColRule, 1.0f));
		}
		if (Row.Title)
		{
			Row.Title->SetText(FText::FromString(FString::Printf(TEXT("第 %d 回合  |  [%s]  vs  %s"),
				Battle.Turn, *ResultTag, *Battle.OpponentName)));
			Row.Title->SetColorAndOpacity(FSlateColor(bWon ? ColQinglu : ColSeal));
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
			TxtDuoGuestName->SetColorAndOpacity(FSlateColor(ColInkDim));
		}
		else
		{
			TxtDuoGuestName->SetText(FText::FromString(Room.GuestDisplayName.IsEmpty() ? TEXT("已就位好友") : Room.GuestDisplayName));
			TxtDuoGuestName->SetColorAndOpacity(FSlateColor(ColQinglu));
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
	if (!TxtToast)
	{
		return;
	}
	TxtToast->SetText(FText::FromString(Message));
	TxtToast->SetColorAndOpacity(FSlateColor(bIsError ? ColSeal : ColQinglu));
}
//*******************************************************************界面刷新*******************************************************************//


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

//开启单机游玩爬塔
void UCleanSoftTissueLobbyWidget::OnClickStartSolo()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (!MatchSub->IsLoggedIn())
	{
		SetToastMessage(TEXT("尚未登录服务端，请先启动本地服务端并点击重连"), true);
		MatchSub->LoginGuest();
		return;
	}
	if (!MatchSub->GetUserProfile().ActiveMatchId.IsEmpty())
	{
		SetToastMessage(TEXT("已有未完成对局，请点击上方「继续对局」或「放弃旧局」"), true);
		return;
	}
	bPendingAbandonForNewSolo = false;
	SetToastMessage(TEXT("正在创建单机爬塔对局..."));
	MatchSub->StartMatch(TEXT("solo"));
}

//开启随机匹配（异步真人幽灵池）
void UCleanSoftTissueLobbyWidget::OnClickRandomMatch()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (!MatchSub->IsLoggedIn())
	{
		SetToastMessage(TEXT("尚未登录服务端，请先启动本地服务端并点击重连"), true);
		MatchSub->LoginGuest();
		return;
	}
	if (!MatchSub->GetUserProfile().ActiveMatchId.IsEmpty())
	{
		SetToastMessage(TEXT("已有未完成对局，请点击上方「继续对局」或「放弃旧局」"), true);
		return;
	}
	bPendingAbandonForNewSolo = false;
	SetToastMessage(TEXT("正在开启随机匹配（异步真人幽灵池）对局..."));
	MatchSub->StartMatch(TEXT("match"));
}

//打开双人对战好友房间弹窗
void UCleanSoftTissueLobbyWidget::OnClickDuoMatch()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (!MatchSub->IsLoggedIn())
	{
		SetToastMessage(TEXT("尚未登录服务端，请先启动本地服务端并点击重连"), true);
		MatchSub->LoginGuest();
		return;
	}
	if (!MatchSub->GetUserProfile().ActiveMatchId.IsEmpty())
	{
		SetToastMessage(TEXT("已有未完成对局，请先点击上方「继续对局」恢复或「放弃旧局」"), true);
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
		FButtonStyle Style = BtnReturnLobby->GetStyle();
		Style.Normal = MakeBoxBrush(ColSheet, 6.0f, ColQinglu, 2.0f);
		Style.Hovered = MakeBoxBrush(ColQingluFill, 6.0f, ColQinglu, 2.0f);
		Style.Pressed = MakeBoxBrush(ColQingluFill, 6.0f, ColQinglu, 2.0f);
		BtnReturnLobby->SetStyle(Style);

		UTextBlock* Txt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Txt->SetText(FText::FromString(TEXT("← 返回大厅")));
		FSlateFontInfo FontInfo = Txt->GetFont();
		FontInfo.Size = 16;
		Txt->SetFont(FontInfo);
		Txt->SetColorAndOpacity(FSlateColor(ColQinglu));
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
