#include "Gameplay/Match/CleanSoftTissueShopWidget.h"

#include "Base/Support/Library/CleanSoftTissueCommonLibrary.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"
#include "GameplayTagContainer.h"

namespace CleanSoftTissueShopWidgetPrivate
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
	const FLinearColor ColSealSoft = Srgb(0xF6, 0xDF, 0xDB);
	const FLinearColor ColGoldFill = Srgb(0xF9, 0xF2, 0xDF);
	const FLinearColor ColGoldBorder = Srgb(0xB9, 0x8B, 0x38);
	const FLinearColor ColGoldText = Srgb(0x8F, 0x60, 0x12);
	const FLinearColor ColFrozenBg = Srgb(0xE1, 0xEE, 0xF5);
	const FLinearColor ColFrozenBorder = Srgb(0x2B, 0x73, 0x9E);
	const FLinearColor ColMuted = Srgb(0xDF, 0xD8, 0xC8);
	const FLinearColor ColScrim = FLinearColor(0.06f, 0.09f, 0.10f, 0.62f);
	const FLinearColor ColClear = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);

	UTexture2D* GetWhiteTex()
	{
		static UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
		return Tex;
	}

	UTexture2D* GetFallbackIcon(const FString& ShortName)
	{
		const FString Path = FString::Printf(TEXT("/Game/Art/ui/%s.%s"), *ShortName, *ShortName);
		return LoadObject<UTexture2D>(nullptr, *Path);
	}

	void ApplyItemIcon(UImage* ImageWidget, const FString& DiskPath, const FString& FallbackShortName)
	{
		if (!ImageWidget)
		{
			return;
		}
		if (!DiskPath.IsEmpty() && UCleanSoftTissueCommonLibrary::SetImageBrushFromPNG(ImageWidget, DiskPath, false))
		{
			ImageWidget->SetColorAndOpacity(FLinearColor::White);
			return;
		}
		if (UTexture2D* Fallback = GetFallbackIcon(FallbackShortName))
		{
			ImageWidget->SetBrushFromTexture(Fallback, false);
			ImageWidget->SetColorAndOpacity(FLinearColor::White);
		}
		else
		{
			ImageWidget->SetColorAndOpacity(ColPaper2);
		}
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

	template <typename TextPtrType>
	UButton* AddButtonWithText(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, int32 FontSize,
		const FLinearColor& NormalBg, const FLinearColor& HoverBg, const FLinearColor& TextColor,
		FVector2D Pos, FVector2D Size, int32 ZOrder, TextPtrType& OutText,
		const FLinearColor& BorderColor = ColClear, float BorderWidth = 0.0f)
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle Style = Btn->GetStyle();
		Style.Normal = MakeBoxBrush(NormalBg, 6.0f, BorderColor, BorderWidth);
		Style.Hovered = MakeBoxBrush(HoverBg, 6.0f, BorderColor, BorderWidth);
		Style.Pressed = MakeBoxBrush(HoverBg, 6.0f, BorderColor, BorderWidth);
		Style.Disabled = MakeBoxBrush(ColMuted, 6.0f, ColRule, 1.0f);
		Btn->SetStyle(Style);

		UTextBlock* LabelWidget = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		LabelWidget->SetText(FText::FromString(Label));
		FSlateFontInfo FontInfo = LabelWidget->GetFont();
		FontInfo.Size = FontSize;
		LabelWidget->SetFont(FontInfo);
		LabelWidget->SetColorAndOpacity(FSlateColor(TextColor));
		LabelWidget->SetJustification(ETextJustify::Center);
		LabelWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		Btn->AddChild(LabelWidget);
		if (UButtonSlot* BtnSlot = Cast<UButtonSlot>(LabelWidget->Slot))
		{
			BtnSlot->SetHorizontalAlignment(HAlign_Center);
			BtnSlot->SetVerticalAlignment(VAlign_Center);
		}
		OutText = LabelWidget;
		Place(Canvas, Btn, Pos, Size, ZOrder);
		return Btn;
	}

	FString FallbackIconForKind(const FString& ItemKind)
	{
		if (ItemKind == TEXT("pet")) return TEXT("ui_ico_home");
		if (ItemKind == TEXT("trick")) return TEXT("ui_ico_loadout");
		if (ItemKind == TEXT("occultism")) return TEXT("ui_ico_codex");
		return TEXT("ui_ico_battle");
	}
}

//*******************************************************************生命周期*******************************************************************//
//按宋院宣卷视觉规范构建商店与阵容控件树
TSharedRef<SWidget> UCleanSoftTissueShopWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildWidgetTree();
	}
	return Super::RebuildWidget();
}

//绑定子系统事件与按钮回调并刷新界面
void UCleanSoftTissueShopWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (!bButtonsBound)
	{
		bButtonsBound = true;
		if (BtnRoll) BtnRoll->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickRoll);
		if (BtnEndTurn) BtnEndTurn->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickEndTurn);
		if (BtnAbandon) BtnAbandon->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickAbandon);
		if (BtnWaitingRefresh) BtnWaitingRefresh->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickRefreshSync);
		if (BtnWaitingAbandon) BtnWaitingAbandon->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickAbandon);
		if (BtnBackLobby) BtnBackLobby->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickBackLobby);
		if (BtnPlayAgain) BtnPlayAgain->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickPlayAgain);
		if (BtnSettleBackLobby) BtnSettleBackLobby->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickBackLobby);
		if (BtnSellPet) BtnSellPet->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickSellPet);
		if (BtnSellTrick) BtnSellTrick->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickSellTrick);

		if (ShopSlots[0].BtnBuy) ShopSlots[0].BtnBuy->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickBuy0);
		if (ShopSlots[1].BtnBuy) ShopSlots[1].BtnBuy->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickBuy1);
		if (ShopSlots[2].BtnBuy) ShopSlots[2].BtnBuy->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickBuy2);
		if (ShopSlots[3].BtnBuy) ShopSlots[3].BtnBuy->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickBuy3);
		if (ShopSlots[4].BtnBuy) ShopSlots[4].BtnBuy->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickBuy4);

		if (ShopSlots[0].BtnFreeze) ShopSlots[0].BtnFreeze->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickFreeze0);
		if (ShopSlots[1].BtnFreeze) ShopSlots[1].BtnFreeze->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickFreeze1);
		if (ShopSlots[2].BtnFreeze) ShopSlots[2].BtnFreeze->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickFreeze2);
		if (ShopSlots[3].BtnFreeze) ShopSlots[3].BtnFreeze->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickFreeze3);
		if (ShopSlots[4].BtnFreeze) ShopSlots[4].BtnFreeze->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickFreeze4);

		if (OccSlots[0].BtnSell) OccSlots[0].BtnSell->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickSellOcc0);
		if (OccSlots[1].BtnSell) OccSlots[1].BtnSell->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickSellOcc1);
		if (OccSlots[2].BtnSell) OccSlots[2].BtnSell->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickSellOcc2);
		if (OccSlots[3].BtnSell) OccSlots[3].BtnSell->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickSellOcc3);
		if (OccSlots[4].BtnSell) OccSlots[4].BtnSell->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickSellOcc4);
		if (OccSlots[5].BtnSell) OccSlots[5].BtnSell->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickSellOcc5);
	}

	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnMatchStateUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
		MatchSub->OnMatchStateUpdated.AddDynamic(this, &UCleanSoftTissueShopWidget::HandleMatchStateUpdated);
		MatchSub->OnMatchRequestFailed.AddDynamic(this, &UCleanSoftTissueShopWidget::HandleMatchRequestFailed);
	}

	RefreshFromSubsystem();
}

//双人模式实时刷新倒计时与等待提示
void UCleanSoftTissueShopWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	using namespace CleanSoftTissueShopWidgetPrivate;
	Super::NativeTick(MyGeometry, InDeltaTime);

	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub || !MatchSub->HasActiveMatch())
	{
		return;
	}
	const FCleanSoftTissueMatchModel& Match = MatchSub->GetCurrentMatch();
	if (Match.Mode != TEXT("duo"))
	{
		return;
	}
	const float RemainingSec = MatchSub->GetRemainingTurnSeconds();
	const int32 CeilSec = (RemainingSec >= 0.0f) ? FMath::CeilToInt(RemainingSec) : 0;

	if (TxtCountdown)
	{
		if (Match.Phase == ECleanSoftTissueMatchPhase::Build || Match.Phase == ECleanSoftTissueMatchPhase::WaitingOpponent)
		{
			TxtCountdown->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			if (RemainingSec <= 0.0f && Match.TurnEndUnixMs > 0)
			{
				TxtCountdown->SetText(FText::FromString(TEXT("宽限锁阵中...")));
				TxtCountdown->SetColorAndOpacity(FSlateColor(ColSeal));
			}
			else
			{
				TxtCountdown->SetText(FText::FromString(FString::Printf(TEXT("倒计时 %d 秒"), CeilSec)));
				TxtCountdown->SetColorAndOpacity(FSlateColor(CeilSec <= 10 ? ColSeal : ColQinglu));
			}
		}
		else
		{
			TxtCountdown->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (Match.Phase == ECleanSoftTissueMatchPhase::WaitingOpponent && TxtWaitingDetail)
	{
		const FString OppName = Match.OpponentName.IsEmpty() ? TEXT("好友对手") : Match.OpponentName;
		const FString TimerText = (RemainingSec <= 0.0f && Match.TurnEndUnixMs > 0)
			? TEXT("倒计时已到，宽限3秒内自动推进...")
			: FString::Printf(TEXT("剩余倒计时 %d 秒（超时+3秒自动锁阵）"), CeilSec);
		TxtWaitingDetail->SetText(FText::FromString(FString::Printf(
			TEXT("对手：%s   |   对手道心 %d / %d\n%s"),
			*OppName, Match.OpponentLives, FMath::Max(1, Match.OpponentMaxLives), *TimerText)));
	}
}

//解绑子系统事件
void UCleanSoftTissueShopWidget::NativeDestruct()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnMatchStateUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
	}
	Super::NativeDestruct();
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************界面刷新*******************************************************************//
//构建1920x1080自适应缩放画布与商店布局
void UCleanSoftTissueShopWidget::BuildWidgetTree()
{
	using namespace CleanSoftTissueShopWidgetPrivate;
	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = RootCanvas;

	UImage* FullBg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FullBg->SetBrush(MakeBoxBrush(ColPaper));
	FullBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(FullBg))
	{
		BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		BgSlot->SetOffsets(FMargin(0.0f));
		BgSlot->SetZOrder(0);
	}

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

	//1. 顶部信息栏
	AddPanelBg(WidgetTree, Canvas, ColSheet, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, 92.0f), 1, 0.0f, ColRule, 1.5f);
	ImgModeBadgeBg = AddPanelBg(WidgetTree, Canvas, ColSeal, FVector2D(48.0f, 20.0f), FVector2D(82.0f, 52.0f), 2, 6.0f);
	TxtModeBadge = AddLabel(WidgetTree, Canvas, TEXT("爬塔"), 20, ColSheet, FVector2D(48.0f, 30.0f), FVector2D(82.0f, 32.0f), 3, ETextJustify::Center);

	TxtTurnTier = AddLabel(WidgetTree, Canvas, TEXT("第 1 回合  |  商店 1 阶"), 24, ColInk, FVector2D(150.0f, 28.0f), FVector2D(340.0f, 38.0f), 3);
	TxtLives = AddLabel(WidgetTree, Canvas, TEXT("道心 5 / 5"), 22, ColSeal, FVector2D(506.0f, 29.0f), FVector2D(180.0f, 36.0f), 3);
	TxtVictories = AddLabel(WidgetTree, Canvas, TEXT("胜场 0 / 10"), 22, ColQinglu, FVector2D(700.0f, 29.0f), FVector2D(250.0f, 36.0f), 3);
	TxtGold = AddLabel(WidgetTree, Canvas, TEXT("灵石 10  |  免费刷新 1"), 22, ColGoldText, FVector2D(964.0f, 29.0f), FVector2D(360.0f, 36.0f), 3);
	TxtCountdown = AddLabel(WidgetTree, Canvas, TEXT("倒计时 60 秒"), 22, ColSeal, FVector2D(1338.0f, 29.0f), FVector2D(196.0f, 36.0f), 3, ETextJustify::Right);
	TxtCountdown->SetVisibility(ESlateVisibility::Collapsed);

	UTextBlock* DummyTxt = nullptr;
	BtnAbandon = AddButtonWithText(WidgetTree, Canvas, TEXT("放弃本局"), 16, ColSheet, ColSealSoft, ColSeal,
		FVector2D(1548.0f, 22.0f), FVector2D(148.0f, 48.0f), 4, DummyTxt, ColSeal, 1.5f);
	BtnBackLobby = AddButtonWithText(WidgetTree, Canvas, TEXT("返回大厅"), 16, ColPaper2, ColQingluFill, ColInk,
		FVector2D(1716.0f, 22.0f), FVector2D(156.0f, 48.0f), 4, DummyTxt, ColQinglu, 1.5f);

	//2. 左栏：我方道体与阵容（X=48, W=760, Y=114..1040）
	const float LeftX = 48.0f;
	const float LeftW = 760.0f;

	//2a. 道体基础面板
	AddPanelBg(WidgetTree, Canvas, ColSheet, FVector2D(LeftX, 114.0f), FVector2D(LeftW, 138.0f), 1, 8.0f, ColQinglu, 2.0f);
	TxtHeroTitle = AddLabel(WidgetTree, Canvas, TEXT("无名剑修  |  已服丹药 0 枚"), 22, ColInk, FVector2D(LeftX + 24.0f, 130.0f), FVector2D(LeftW - 48.0f, 34.0f), 3);
	TxtHeroStats = AddLabel(WidgetTree, Canvas, TEXT("攻 2400  |  防 860  |  血 12000  |  速 320"), 17, ColQinglu,
		FVector2D(LeftX + 24.0f, 174.0f), FVector2D(LeftW - 48.0f, 64.0f), 3, ETextJustify::Left, true);

	//2b. 灵宠槽与主动招式槽并排
	const float TrioY = 268.0f;
	const float HalfW = 372.0f;
	const float TrioH = 196.0f;

	//灵宠卡
	AddPanelBg(WidgetTree, Canvas, ColSheet, FVector2D(LeftX, TrioY), FVector2D(HalfW, TrioH), 1, 8.0f, ColRule, 1.5f);
	AddLabel(WidgetTree, Canvas, TEXT("伴生灵宠（1槽）"), 14, ColQinglu, FVector2D(LeftX + 18.0f, TrioY + 12.0f), FVector2D(200.0f, 24.0f), 3);
	ImgPetIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgPetIcon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Place(Canvas, ImgPetIcon, FVector2D(LeftX + 18.0f, TrioY + 46.0f), FVector2D(64.0f, 64.0f), 3);
	TxtPetName = AddLabel(WidgetTree, Canvas, TEXT("空槽位"), 19, ColInk, FVector2D(LeftX + 94.0f, TrioY + 46.0f), FVector2D(260.0f, 32.0f), 3);
	TxtPetDesc = AddLabel(WidgetTree, Canvas, TEXT("在右侧商店购买灵宠上阵"), 13, ColInkMid, FVector2D(LeftX + 94.0f, TrioY + 82.0f), FVector2D(260.0f, 60.0f), 3, ETextJustify::Left, true);
	BtnSellPet = AddButtonWithText(WidgetTree, Canvas, TEXT("卖出 (+1金)"), 14, ColPaper2, ColSealSoft, ColSeal,
		FVector2D(LeftX + 18.0f, TrioY + 146.0f), FVector2D(HalfW - 36.0f, 38.0f), 4, TxtSellPet, ColSeal, 1.0f);

	//主动招式卡
	const float TrickX = LeftX + HalfW + 16.0f;
	AddPanelBg(WidgetTree, Canvas, ColSheet, FVector2D(TrickX, TrioY), FVector2D(HalfW, TrioH), 1, 8.0f, ColRule, 1.5f);
	AddLabel(WidgetTree, Canvas, TEXT("主动绝招（1槽）"), 14, ColQinglu, FVector2D(TrickX + 18.0f, TrioY + 12.0f), FVector2D(200.0f, 24.0f), 3);
	ImgTrickIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgTrickIcon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Place(Canvas, ImgTrickIcon, FVector2D(TrickX + 18.0f, TrioY + 46.0f), FVector2D(64.0f, 64.0f), 3);
	TxtTrickName = AddLabel(WidgetTree, Canvas, TEXT("空槽位"), 19, ColInk, FVector2D(TrickX + 94.0f, TrioY + 46.0f), FVector2D(260.0f, 32.0f), 3);
	TxtTrickDesc = AddLabel(WidgetTree, Canvas, TEXT("在右侧商店购买主动招式"), 13, ColInkMid, FVector2D(TrickX + 94.0f, TrioY + 82.0f), FVector2D(260.0f, 60.0f), 3, ETextJustify::Left, true);
	BtnSellTrick = AddButtonWithText(WidgetTree, Canvas, TEXT("卖出 (+1金)"), 14, ColPaper2, ColSealSoft, ColSeal,
		FVector2D(TrickX + 18.0f, TrioY + 146.0f), FVector2D(HalfW - 36.0f, 38.0f), 4, TxtSellTrick, ColSeal, 1.0f);

	//2c. 秘术6槽位区（Y=480..1036）
	const float OccPanelY = 480.0f;
	const float OccPanelH = 556.0f;
	AddPanelBg(WidgetTree, Canvas, ColSheet, FVector2D(LeftX, OccPanelY), FVector2D(LeftW, OccPanelH), 1, 8.0f, ColRule, 1.5f);
	TxtOccHeader = AddLabel(WidgetTree, Canvas, TEXT("已携被动秘术（0 / 6）  ·  满6槽需卖出腾位"), 17, ColInk,
		FVector2D(LeftX + 20.0f, OccPanelY + 16.0f), FVector2D(LeftW - 40.0f, 30.0f), 3);

	const float OccCellW = 352.0f;
	const float OccCellH = 152.0f;
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const int32 Row = Index / 2;
		const int32 Col = Index % 2;
		const float CellX = LeftX + 20.0f + Col * (OccCellW + 16.0f);
		const float CellY = OccPanelY + 58.0f + Row * (OccCellH + 14.0f);

		FOccSlotWidgets& Cell = OccSlots[Index];
		Cell.Bg = AddPanelBg(WidgetTree, Canvas, ColPaper2, FVector2D(CellX, CellY), FVector2D(OccCellW, OccCellH), 2, 6.0f, ColRule, 1.0f);
		Cell.Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Cell.Icon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Place(Canvas, Cell.Icon, FVector2D(CellX + 12.0f, CellY + 14.0f), FVector2D(46.0f, 46.0f), 3);
		Cell.Name = AddLabel(WidgetTree, Canvas, TEXT("空秘术槽"), 16, ColInkDim, FVector2D(CellX + 68.0f, CellY + 14.0f), FVector2D(272.0f, 26.0f), 3);
		Cell.Desc = AddLabel(WidgetTree, Canvas, TEXT(""), 12, ColInkMid, FVector2D(CellX + 68.0f, CellY + 44.0f), FVector2D(272.0f, 54.0f), 3, ETextJustify::Left, true);
		Cell.BtnSell = AddButtonWithText(WidgetTree, Canvas, TEXT("卖出 (+1金)"), 13, ColSheet, ColSealSoft, ColSeal,
			FVector2D(CellX + 12.0f, CellY + 106.0f), FVector2D(OccCellW - 24.0f, 34.0f), 4, Cell.TxtSell, ColSeal, 1.0f);
	}

	//3. 右栏：本回合对手预览 + 五格玄宝商店 + 底部操作栏（X=836, W=1036）
	const float RightX = 836.0f;
	const float RightW = 1036.0f;

	//3a. 本回合对手预览
	AddPanelBg(WidgetTree, Canvas, ColSheet, FVector2D(RightX, 114.0f), FVector2D(RightW, 138.0f), 1, 8.0f, ColSeal, 2.0f);
	ImgOppIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgOppIcon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Place(Canvas, ImgOppIcon, FVector2D(RightX + 24.0f, 136.0f), FVector2D(92.0f, 92.0f), 3);
	TxtOppTitle = AddLabel(WidgetTree, Canvas, TEXT("本回合强敌：加载中..."), 22, ColSeal, FVector2D(RightX + 136.0f, 130.0f), FVector2D(876.0f, 34.0f), 3);
	TxtOppStats = AddLabel(WidgetTree, Canvas, TEXT(""), 16, ColInkMid, FVector2D(RightX + 136.0f, 174.0f), FVector2D(876.0f, 64.0f), 3, ETextJustify::Left, true);

	//3b. 五格玄宝商店货架（Y=268..838）
	const float ShopY = 268.0f;
	const float ShopH = 574.0f;
	AddPanelBg(WidgetTree, Canvas, ColSheet, FVector2D(RightX, ShopY), FVector2D(RightW, ShopH), 1, 8.0f, ColRule, 1.5f);
	TxtShopHeader = AddLabel(WidgetTree, Canvas, TEXT("玄宝商店 · 1阶货架  （买同名自动升星 Lv1→Lv2→Lv3，异名替换返还旧星级金币）"),
		17, ColInk, FVector2D(RightX + 20.0f, ShopY + 18.0f), FVector2D(RightW - 40.0f, 30.0f), 3);

	const float SlotW = 190.0f;
	const float SlotH = 492.0f;
	const float SlotGap = 11.0f;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const float SlotX = RightX + 20.0f + Index * (SlotW + SlotGap);
		const float SlotY = ShopY + 62.0f;

		UCanvasPanel* CardPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(Canvas, CardPanel, FVector2D(SlotX, SlotY), FVector2D(SlotW, SlotH), 2);

		FShopSlotWidgets& SlotCard = ShopSlots[Index];
		SlotCard.Root = CardPanel;
		SlotCard.Bg = AddPanelBg(WidgetTree, CardPanel, ColPaper, FVector2D(0.0f, 0.0f), FVector2D(SlotW, SlotH), 0, 8.0f, ColRule, 1.5f);
		SlotCard.KindTier = AddLabel(WidgetTree, CardPanel, TEXT("秘术 · 1阶"), 13, ColQinglu, FVector2D(10.0f, 12.0f), FVector2D(SlotW - 20.0f, 24.0f), 2, ETextJustify::Center);

		SlotCard.Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		SlotCard.Icon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Place(CardPanel, SlotCard.Icon, FVector2D((SlotW - 76.0f) * 0.5f, 44.0f), FVector2D(76.0f, 76.0f), 2);

		SlotCard.Name = AddLabel(WidgetTree, CardPanel, TEXT("商品"), 17, ColInk, FVector2D(10.0f, 130.0f), FVector2D(SlotW - 20.0f, 28.0f), 2, ETextJustify::Center);
		SlotCard.UpgradeBadge = AddLabel(WidgetTree, CardPanel, TEXT(""), 13, ColGoldText, FVector2D(10.0f, 160.0f), FVector2D(SlotW - 20.0f, 24.0f), 2, ETextJustify::Center);
		SlotCard.Desc = AddLabel(WidgetTree, CardPanel, TEXT(""), 13, ColInkMid, FVector2D(12.0f, 190.0f), FVector2D(SlotW - 24.0f, 174.0f), 2, ETextJustify::Left, true);

		SlotCard.BtnBuy = AddButtonWithText(WidgetTree, CardPanel, TEXT("购买 (3金)"), 15, ColQinglu, ColQingluHover, ColSheet,
			FVector2D(14.0f, 382.0f), FVector2D(SlotW - 28.0f, 44.0f), 4, SlotCard.TxtBuy);
		SlotCard.BtnFreeze = AddButtonWithText(WidgetTree, CardPanel, TEXT("冻结"), 14, ColSheet, ColFrozenBg, ColInkMid,
			FVector2D(14.0f, 434.0f), FVector2D(SlotW - 28.0f, 40.0f), 4, SlotCard.TxtFreeze, ColRule, 1.0f);
		SlotCard.SoldBadge = AddLabel(WidgetTree, CardPanel, TEXT("已售罄"), 22, ColInkDim, FVector2D(10.0f, 224.0f), FVector2D(SlotW - 20.0f, 40.0f), 5, ETextJustify::Center);
		SlotCard.SoldBadge->SetVisibility(ESlateVisibility::Collapsed);
	}

	//3c. 底部命令栏（Y=860..1036）
	AddPanelBg(WidgetTree, Canvas, ColPaper2, FVector2D(RightX, 860.0f), FVector2D(RightW, 176.0f), 1, 8.0f, ColRule, 1.5f);
	TxtToast = AddLabel(WidgetTree, Canvas, TEXT("备战阶段：挑选灵宠、招式、秘术与丹药，搭配完成后点击「锁定阵容 · 开战」"),
		16, ColInkMid, FVector2D(RightX + 24.0f, 880.0f), FVector2D(RightW - 48.0f, 34.0f), 3);

	BtnRoll = AddButtonWithText(WidgetTree, Canvas, TEXT("刷新商店 (免费)"), 20, ColGoldFill, ColPaper, ColGoldText,
		FVector2D(RightX + 24.0f, 936.0f), FVector2D(360.0f, 74.0f), 4, TxtRollBtn, ColGoldBorder, 2.0f);
	BtnEndTurn = AddButtonWithText(WidgetTree, Canvas, TEXT("锁定阵容 · 开战"), 24, ColSeal, ColSealHover, ColSheet,
		FVector2D(RightX + RightW - 424.0f, 936.0f), FVector2D(400.0f, 74.0f), 4, DummyTxt);

	//3d. 双人模式等待对手同步遮罩（仅WaitingOpponent显示）
	UCanvasPanel* WaitOverlay = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, WaitOverlay, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 45);
	PanelWaitingOverlay = WaitOverlay;
	AddPanelBg(WidgetTree, WaitOverlay, ColScrim, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);

	const float WaitX = (DesignWidth - 760.0f) * 0.5f;
	const float WaitY = (DesignHeight - 360.0f) * 0.5f;
	AddPanelBg(WidgetTree, WaitOverlay, ColSheet, FVector2D(WaitX, WaitY), FVector2D(760.0f, 360.0f), 2, 12.0f, ColQinglu, 3.0f);
	AddPanelBg(WidgetTree, WaitOverlay, ColQinglu, FVector2D(WaitX + 310.0f, WaitY + 32.0f), FVector2D(140.0f, 44.0f), 3, 6.0f);
	AddLabel(WidgetTree, WaitOverlay, TEXT("等待同步"), 20, ColSheet, FVector2D(WaitX + 310.0f, WaitY + 40.0f), FVector2D(140.0f, 30.0f), 4, ETextJustify::Center);
	TxtWaitingTitle = AddLabel(WidgetTree, WaitOverlay, TEXT("已锁定阵容，等待对手确认..."), 28, ColInk,
		FVector2D(WaitX + 40.0f, WaitY + 102.0f), FVector2D(680.0f, 42.0f), 3, ETextJustify::Center);
	TxtWaitingDetail = AddLabel(WidgetTree, WaitOverlay, TEXT("双方锁阵或倒计时结束后自动同步播放战报"), 18, ColInkMid,
		FVector2D(WaitX + 40.0f, WaitY + 162.0f), FVector2D(680.0f, 76.0f), 3, ETextJustify::Center, true);
	BtnWaitingRefresh = AddButtonWithText(WidgetTree, WaitOverlay, TEXT("刷新同步"), 18, ColQinglu, ColQingluHover, ColSheet,
		FVector2D(WaitX + 140.0f, WaitY + 262.0f), FVector2D(210.0f, 56.0f), 4, DummyTxt);
	BtnWaitingAbandon = AddButtonWithText(WidgetTree, WaitOverlay, TEXT("认输退出"), 18, ColSheet, ColSealSoft, ColSeal,
		FVector2D(WaitX + 410.0f, WaitY + 262.0f), FVector2D(210.0f, 56.0f), 4, DummyTxt, ColSeal, 1.5f);
	WaitOverlay->SetVisibility(ESlateVisibility::Collapsed);

	//4. 终局结算遮罩（仅Finished/Abandoned显示）
	UCanvasPanel* SettleOverlay = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, SettleOverlay, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 50);
	PanelSettlement = SettleOverlay;
	AddPanelBg(WidgetTree, SettleOverlay, ColScrim, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);

	const float ModalX = (DesignWidth - 780.0f) * 0.5f;
	const float ModalY = (DesignHeight - 460.0f) * 0.5f;
	AddPanelBg(WidgetTree, SettleOverlay, ColSheet, FVector2D(ModalX, ModalY), FVector2D(780.0f, 460.0f), 2, 12.0f, ColGoldBorder, 3.0f);
	AddPanelBg(WidgetTree, SettleOverlay, ColSeal, FVector2D(ModalX + 320.0f, ModalY + 40.0f), FVector2D(140.0f, 52.0f), 3, 6.0f);
	TxtSettleBadge = AddLabel(WidgetTree, SettleOverlay, TEXT("十胜通关"), 22, ColSheet, FVector2D(ModalX + 320.0f, ModalY + 50.0f), FVector2D(140.0f, 34.0f), 4, ETextJustify::Center);
	TxtSettleTitle = AddLabel(WidgetTree, SettleOverlay, TEXT("本局单机爬塔已结算"), 34, ColInk, FVector2D(ModalX + 40.0f, ModalY + 124.0f), FVector2D(700.0f, 50.0f), 3, ETextJustify::Center);
	TxtSettleDetail = AddLabel(WidgetTree, SettleOverlay, TEXT(""), 20, ColInkMid, FVector2D(ModalX + 40.0f, ModalY + 198.0f), FVector2D(700.0f, 96.0f), 3, ETextJustify::Center, true);
	BtnPlayAgain = AddButtonWithText(WidgetTree, SettleOverlay, TEXT("再来一局"), 20, ColSeal, ColSealHover, ColSheet,
		FVector2D(ModalX + 120.0f, ModalY + 340.0f), FVector2D(240.0f, 68.0f), 4, DummyTxt);
	BtnSettleBackLobby = AddButtonWithText(WidgetTree, SettleOverlay, TEXT("返回大厅"), 20, ColQinglu, ColQingluHover, ColSheet,
		FVector2D(ModalX + 420.0f, ModalY + 340.0f), FVector2D(240.0f, 68.0f), 4, DummyTxt);
	SettleOverlay->SetVisibility(ESlateVisibility::Collapsed);
}

//读取MatchSubsystem当前快照刷新全界面
void UCleanSoftTissueShopWidget::RefreshFromSubsystem()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		if (MatchSub->HasActiveMatch())
		{
			RefreshView(MatchSub->GetCurrentMatch(), MatchSub->GetCurrentBuild());
		}
	}
}

//按最新状态刷新顶栏，阵容，对手与商店货架
void UCleanSoftTissueShopWidget::RefreshView(const FCleanSoftTissueMatchModel& Match, const FCleanSoftTissueBuildModel& Build)
{
	using namespace CleanSoftTissueShopWidgetPrivate;
	const bool bIsDuoMatch = (Match.Mode == TEXT("duo"));
	const bool bIsRandomMatch = (Match.Mode == TEXT("match"));
	if (ImgModeBadgeBg)
	{
		const FLinearColor BadgeCol = bIsDuoMatch ? ColGoldBorder : (bIsRandomMatch ? ColQinglu : ColSeal);
		ImgModeBadgeBg->SetBrush(MakeBoxBrush(BadgeCol, 6.0f));
	}
	if (TxtModeBadge)
	{
		TxtModeBadge->SetText(FText::FromString(bIsDuoMatch ? TEXT("双人") : (bIsRandomMatch ? TEXT("匹配") : TEXT("爬塔"))));
	}
	if (TxtTurnTier)
	{
		TxtTurnTier->SetText(FText::FromString(FString::Printf(TEXT("第 %d 回合  |  商店 %d 阶"), Match.CurrentTurn, Build.ShopTier)));
	}
	if (TxtLives)
	{
		TxtLives->SetText(FText::FromString(FString::Printf(TEXT("道心 %d / %d"), Match.Lives, Match.MaxLives)));
	}
	if (TxtVictories)
	{
		if (bIsDuoMatch)
		{
			TxtVictories->SetText(FText::FromString(FString::Printf(TEXT("对手心 %d/%d | 胜 %d"),
				Match.OpponentLives, FMath::Max(1, Match.OpponentMaxLives), Match.Victories)));
		}
		else
		{
			TxtVictories->SetText(FText::FromString(FString::Printf(TEXT("胜场 %d / %d"), Match.Victories, Match.TargetVictories)));
		}
	}
	if (TxtGold)
	{
		TxtGold->SetText(FText::FromString(FString::Printf(TEXT("灵石 %d  |  免费刷新 %d"), Build.Gold, Build.FreeRolls)));
	}
	if (TxtCountdown && !bIsDuoMatch)
	{
		TxtCountdown->SetVisibility(ESlateVisibility::Collapsed);
	}

	//主角面板
	if (TxtHeroTitle)
	{
		TxtHeroTitle->SetText(FText::FromString(FString::Printf(TEXT("%s  |  已服丹药 %d 枚"),
			Build.HeroName.IsEmpty() ? TEXT("无名剑修") : *Build.HeroName, Build.PillsConsumed)));
	}
	if (TxtHeroStats)
	{
		TxtHeroStats->SetText(FText::FromString(FString::Printf(
			TEXT("攻击 %.0f (+%.0f)   |   防御 %.0f (+%.0f)\n气血 %.0f (+%.0f)   |   速度 %.0f (+%.0f)"),
			Build.HeroAttack, Build.BonusAttack,
			Build.HeroDefense, Build.BonusDefense,
			Build.HeroMaxHP, Build.BonusMaxHP,
			Build.HeroSpeed, Build.BonusSpeed)));
	}

	//灵宠槽
	if (Build.bHasPet)
	{
		ApplyItemIcon(ImgPetIcon, Build.Pet.IconPath, TEXT("ui_ico_home"));
		if (TxtPetName) TxtPetName->SetText(FText::FromString(FString::Printf(TEXT("%s %s (%d阶)"), *Build.Pet.DisplayName, *FormatStars(Build.Pet.Star), Build.Pet.ShopTier)));
		if (TxtPetDesc) TxtPetDesc->SetText(FText::FromString(FString::Printf(TEXT("攻+%.0f 防+%.0f 血+%.0f\n%s"),
			Build.Pet.BonusAttack, Build.Pet.BonusDefense, Build.Pet.BonusMaxHP, *Build.Pet.Description)));
		if (TxtSellPet) TxtSellPet->SetText(FText::FromString(FString::Printf(TEXT("卖出灵宠 (+%d金)"), Build.Pet.SellPrice)));
		if (BtnSellPet) BtnSellPet->SetVisibility(ESlateVisibility::Visible);
	}
	else
	{
		ApplyItemIcon(ImgPetIcon, FString(), TEXT("ui_ico_home"));
		if (TxtPetName) TxtPetName->SetText(FText::FromString(TEXT("未携灵宠")));
		if (TxtPetDesc) TxtPetDesc->SetText(FText::FromString(TEXT("在右侧商店购买灵宠上阵，同名自动升星")));
		if (BtnSellPet) BtnSellPet->SetVisibility(ESlateVisibility::Collapsed);
	}

	//主动招式槽
	if (Build.bHasActiveTrick)
	{
		ApplyItemIcon(ImgTrickIcon, Build.ActiveTrick.IconPath, TEXT("ui_ico_loadout"));
		if (TxtTrickName) TxtTrickName->SetText(FText::FromString(FString::Printf(TEXT("%s %s (%d阶)"), *Build.ActiveTrick.DisplayName, *FormatStars(Build.ActiveTrick.Star), Build.ActiveTrick.ShopTier)));
		if (TxtTrickDesc) TxtTrickDesc->SetText(FText::FromString(Build.ActiveTrick.Description));
		if (TxtSellTrick) TxtSellTrick->SetText(FText::FromString(FString::Printf(TEXT("卖出招式 (+%d金)"), Build.ActiveTrick.SellPrice)));
		if (BtnSellTrick) BtnSellTrick->SetVisibility(ESlateVisibility::Visible);
	}
	else
	{
		ApplyItemIcon(ImgTrickIcon, FString(), TEXT("ui_ico_loadout"));
		if (TxtTrickName) TxtTrickName->SetText(FText::FromString(TEXT("未配主动绝招")));
		if (TxtTrickDesc) TxtTrickDesc->SetText(FText::FromString(TEXT("购买主动招式后满怒自动释放，同名升星强化倍率")));
		if (BtnSellTrick) BtnSellTrick->SetVisibility(ESlateVisibility::Collapsed);
	}

	//6格秘术槽
	CachedOccTags.Reset();
	if (TxtOccHeader)
	{
		TxtOccHeader->SetText(FText::FromString(FString::Printf(TEXT("已携被动秘术（%d / %d）  ·  满槽需卖出腾位"),
			Build.Occultisms.Num(), Build.MaxOccultismSlots)));
	}
	for (int32 Index = 0; Index < 6; ++Index)
	{
		FOccSlotWidgets& Cell = OccSlots[Index];
		if (Index < Build.Occultisms.Num())
		{
			const FCleanSoftTissueOwnedItem& Occ = Build.Occultisms[Index];
			CachedOccTags.Add(Occ.ItemTag);
			if (Cell.Bg) Cell.Bg->SetBrush(MakeBoxBrush(ColSheet, 6.0f, ColQinglu, 1.5f));
			ApplyItemIcon(Cell.Icon, Occ.IconPath, TEXT("ui_ico_codex"));
			if (Cell.Icon) Cell.Icon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			if (Cell.Name)
			{
				Cell.Name->SetText(FText::FromString(FString::Printf(TEXT("%s %s"), *Occ.DisplayName, *FormatStars(Occ.Star))));
				Cell.Name->SetColorAndOpacity(FSlateColor(ColInk));
			}
			if (Cell.Desc) Cell.Desc->SetText(FText::FromString(Occ.Description));
			if (Cell.TxtSell) Cell.TxtSell->SetText(FText::FromString(FString::Printf(TEXT("卖出 (+%d金)"), Occ.SellPrice)));
			if (Cell.BtnSell) Cell.BtnSell->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			CachedOccTags.Add(FString());
			if (Cell.Bg) Cell.Bg->SetBrush(MakeBoxBrush(ColPaper2, 6.0f, ColRule, 1.0f));
			if (Cell.Icon) Cell.Icon->SetVisibility(ESlateVisibility::Hidden);
			if (Cell.Name)
			{
				Cell.Name->SetText(FText::FromString(FString::Printf(TEXT("空秘术槽 %d"), Index + 1)));
				Cell.Name->SetColorAndOpacity(FSlateColor(ColInkDim));
			}
			if (Cell.Desc) Cell.Desc->SetText(FText::FromString(TEXT("从右侧商店购入被动秘术")));
			if (Cell.BtnSell) Cell.BtnSell->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	//下回合对手情报
	if (Build.NextOpponent.bValid)
	{
		ApplyItemIcon(ImgOppIcon, Build.NextOpponent.IconPath, TEXT("ui_ico_battle"));
		if (bIsDuoMatch)
		{
			if (TxtOppTitle)
			{
				const FString RoomSuffix = Match.RoomCode.IsEmpty() ? FString() : FString::Printf(TEXT("  [房码 %s]"), *Match.RoomCode);
				TxtOppTitle->SetText(FText::FromString(FString::Printf(TEXT("双人1v1对手：%s%s"),
					*Build.NextOpponent.DisplayName, *RoomSuffix)));
			}
			if (TxtOppStats)
			{
				TxtOppStats->SetText(FText::FromString(FString::Printf(
					TEXT("%s\n状态：%s"),
					*Build.NextOpponent.PetName, *Build.NextOpponent.ActiveTrickName)));
			}
		}
		else if (Build.NextOpponent.bIsGhost)
		{
			if (TxtOppTitle)
			{
				const FString SourceStr = Build.NextOpponent.SourceLabel.IsEmpty() ? TEXT("幽灵池") : Build.NextOpponent.SourceLabel;
				TxtOppTitle->SetText(FText::FromString(FString::Printf(TEXT("第 %d 回合随机匹配：[%s] %s"),
					Match.CurrentTurn, *SourceStr, *Build.NextOpponent.DisplayName)));
			}
			if (TxtOppStats)
			{
				TxtOppStats->SetText(FText::FromString(FString::Printf(
					TEXT("匹配策略：%s   |   %s\n锁阵开战后即时抽取同回合接近胜场真人镜像，并将你的本回合阵容沉淀入池"),
					*Build.NextOpponent.PetName, *Build.NextOpponent.ActiveTrickName)));
			}
		}
		else
		{
			if (TxtOppTitle)
			{
				const FString BossTag = Build.NextOpponent.bIsBoss ? TEXT("[妖王关] ") : TEXT("[关卡] ");
				TxtOppTitle->SetText(FText::FromString(FString::Printf(TEXT("第 %d 关强敌：%s%s"),
					Match.CurrentTurn, *BossTag, *Build.NextOpponent.DisplayName)));
			}
			if (TxtOppStats)
			{
				const FString PetStr = Build.NextOpponent.PetName.IsEmpty() ? TEXT("无") : Build.NextOpponent.PetName;
				const FString TrickStr = Build.NextOpponent.ActiveTrickName.IsEmpty() ? TEXT("普攻") : Build.NextOpponent.ActiveTrickName;
				TxtOppStats->SetText(FText::FromString(FString::Printf(
					TEXT("攻 %.0f  |  防 %.0f  |  血 %.0f  |  速 %.0f\n敌宠：%s  |  绝技：%s  |  秘术 %d 门"),
					Build.NextOpponent.Attack, Build.NextOpponent.Defense, Build.NextOpponent.MaxHP, Build.NextOpponent.Speed,
					*PetStr, *TrickStr, Build.NextOpponent.OccultismCount)));
			}
		}
	}

	//5格商店货架
	if (TxtShopHeader)
	{
		TxtShopHeader->SetText(FText::FromString(FString::Printf(
			TEXT("玄宝商店 · %d 阶货架  （买同名自动升星 Lv1→Lv2→Lv3，星级倍率 100%%/150%%/220%%）"),
			Build.ShopTier)));
	}
	for (int32 Index = 0; Index < 5; ++Index)
	{
		FShopSlotWidgets& Card = ShopSlots[Index];
		if (Index >= Build.ShopSlots.Num())
		{
			if (Card.Root) Card.Root->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		if (Card.Root) Card.Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

		const FCleanSoftTissueShopSlot& ShopItem = Build.ShopSlots[Index];
		const bool bCanAfford = Build.Gold >= ShopItem.Price;
		const bool bAtMaxStar = ShopItem.CurrentStar >= 3;

		FLinearColor BgFill = ColPaper;
		FLinearColor BorderCol = ColRule;
		if (ShopItem.bSold)
		{
			BgFill = ColPaper2;
			BorderCol = ColRule;
		}
		else if (ShopItem.bFrozen)
		{
			BgFill = ColFrozenBg;
			BorderCol = ColFrozenBorder;
		}
		else if (ShopItem.bCanUpgrade)
		{
			BgFill = ColGoldFill;
			BorderCol = ColGoldBorder;
		}
		if (Card.Bg) Card.Bg->SetBrush(MakeBoxBrush(BgFill, 8.0f, BorderCol, (ShopItem.bFrozen || ShopItem.bCanUpgrade) ? 2.5f : 1.5f));

		if (Card.KindTier)
		{
			Card.KindTier->SetText(FText::FromString(FString::Printf(TEXT("%s · %d阶"), *ResolveKindLabel(ShopItem.ItemKind), ShopItem.ShopTier)));
		}
		ApplyItemIcon(Card.Icon, ShopItem.IconPath, FallbackIconForKind(ShopItem.ItemKind));
		if (Card.Name) Card.Name->SetText(FText::FromString(ShopItem.DisplayName));
		if (Card.Desc) Card.Desc->SetText(FText::FromString(ShopItem.Description));

		if (Card.UpgradeBadge)
		{
			if (ShopItem.bSold)
			{
				Card.UpgradeBadge->SetText(FText::GetEmpty());
			}
			else if (ShopItem.bCanUpgrade)
			{
				Card.UpgradeBadge->SetText(FText::FromString(FString::Printf(TEXT("可升至 %s !"), *FormatStars(ShopItem.CurrentStar + 1))));
				Card.UpgradeBadge->SetColorAndOpacity(FSlateColor(ColGoldText));
			}
			else if (bAtMaxStar)
			{
				Card.UpgradeBadge->SetText(FText::FromString(TEXT("已满三星 ★★★")));
				Card.UpgradeBadge->SetColorAndOpacity(FSlateColor(ColSeal));
			}
			else if (ShopItem.ItemKind == TEXT("pill"))
			{
				Card.UpgradeBadge->SetText(FText::FromString(TEXT("即服永久加成")));
				Card.UpgradeBadge->SetColorAndOpacity(FSlateColor(ColQinglu));
			}
			else
			{
				Card.UpgradeBadge->SetText(FText::GetEmpty());
			}
		}

		if (Card.SoldBadge) Card.SoldBadge->SetVisibility(ShopItem.bSold ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (Card.BtnBuy)
		{
			Card.BtnBuy->SetVisibility(ShopItem.bSold ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
			Card.BtnBuy->SetIsEnabled(!ShopItem.bSold && bCanAfford && !bAtMaxStar);
		}
		if (Card.TxtBuy)
		{
			if (ShopItem.bCanUpgrade)
			{
				Card.TxtBuy->SetText(FText::FromString(FString::Printf(TEXT("升星 (%d金)"), ShopItem.Price)));
			}
			else
			{
				Card.TxtBuy->SetText(FText::FromString(FString::Printf(TEXT("购买 (%d金)"), ShopItem.Price)));
			}
		}
		if (Card.BtnFreeze)
		{
			Card.BtnFreeze->SetVisibility(ShopItem.bSold ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
		}
		if (Card.TxtFreeze)
		{
			Card.TxtFreeze->SetText(FText::FromString(ShopItem.bFrozen ? TEXT("取消冻结") : TEXT("冻结留存")));
		}
	}

	//刷新按钮文案与禁用态
	const bool bCanRoll = (Build.FreeRolls > 0) || (Build.Gold >= Build.RollCost);
	if (BtnRoll) BtnRoll->SetIsEnabled(bCanRoll && Match.Phase == ECleanSoftTissueMatchPhase::Build);
	if (TxtRollBtn)
	{
		if (Build.FreeRolls > 0)
		{
			TxtRollBtn->SetText(FText::FromString(FString::Printf(TEXT("刷新商店 (免费 x%d)"), Build.FreeRolls)));
		}
		else
		{
			TxtRollBtn->SetText(FText::FromString(FString::Printf(TEXT("刷新商店 (%d金)"), Build.RollCost)));
		}
	}
	if (BtnEndTurn) BtnEndTurn->SetIsEnabled(Match.Phase == ECleanSoftTissueMatchPhase::Build);

	//双人模式等待同步遮罩
	const bool bShowWaiting = (Match.Phase == ECleanSoftTissueMatchPhase::WaitingOpponent);
	if (PanelWaitingOverlay)
	{
		PanelWaitingOverlay->SetVisibility(bShowWaiting ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (bShowWaiting)
	{
		if (TxtWaitingTitle)
		{
			const bool bWaitingWatch = (Match.OpponentState == TEXT("watch"));
			TxtWaitingTitle->SetText(FText::FromString(bWaitingWatch
				? TEXT("已结束观战，等待对手进入下一回合...")
				: TEXT("已锁定阵容，等待对手确认开战...")));
		}
	}

	//终局结算弹窗
	const bool bShowSettlement = (Match.Phase == ECleanSoftTissueMatchPhase::Finished || Match.Phase == ECleanSoftTissueMatchPhase::Abandoned);
	if (PanelSettlement)
	{
		PanelSettlement->SetVisibility(bShowSettlement ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (bShowSettlement)
	{
		const FString ModeTitle = bIsDuoMatch ? TEXT("双人1v1对战") : (bIsRandomMatch ? TEXT("随机匹配") : TEXT("单机爬塔"));
		if (Match.Outcome == TEXT("victory"))
		{
			if (TxtSettleBadge) TxtSettleBadge->SetText(FText::FromString(bIsDuoMatch ? TEXT("对决胜出") : TEXT("十胜通关")));
			if (TxtSettleTitle) TxtSettleTitle->SetText(FText::FromString(FString::Printf(TEXT("登顶青云 · %s大捷！"), *ModeTitle)));
		}
		else if (Match.Outcome == TEXT("abandoned"))
		{
			if (TxtSettleBadge) TxtSettleBadge->SetText(FText::FromString(TEXT("归隐收剑")));
			if (TxtSettleTitle) TxtSettleTitle->SetText(FText::FromString(FString::Printf(TEXT("已中途结束本局%s"), *ModeTitle)));
		}
		else
		{
			if (TxtSettleBadge) TxtSettleBadge->SetText(FText::FromString(TEXT("道心耗尽")));
			if (TxtSettleTitle) TxtSettleTitle->SetText(FText::FromString(FString::Printf(TEXT("止步山门 · %s整顿再战！"), *ModeTitle)));
		}
		if (TxtSettleDetail)
		{
			if (bIsDuoMatch)
			{
				TxtSettleDetail->SetText(FText::FromString(FString::Printf(
					TEXT("对手：%s   |   我方剩余道心 %d/%d   |   对手剩余道心 %d/%d\n历战回合：%d   |   胜 %d 负 %d   |   服丹：%d 枚"),
					Match.OpponentName.IsEmpty() ? TEXT("好友对手") : *Match.OpponentName,
					Match.Lives, Match.MaxLives, Match.OpponentLives, FMath::Max(1, Match.OpponentMaxLives),
					Match.CurrentTurn, Match.Victories, Match.Losses, Build.PillsConsumed)));
			}
			else
			{
				TxtSettleDetail->SetText(FText::FromString(FString::Printf(
					TEXT("最终胜场：%d / %d   |   剩余道心：%d / %d\n历战回合：%d   |   败场：%d   |   服丹：%d 枚"),
					Match.Victories, Match.TargetVictories, Match.Lives, Match.MaxLives,
					Match.CurrentTurn, Match.Losses, Build.PillsConsumed)));
			}
		}
	}
}

//更新底部状态提示
void UCleanSoftTissueShopWidget::SetToast(const FString& Message, bool bIsError)
{
	using namespace CleanSoftTissueShopWidgetPrivate;
	if (!TxtToast)
	{
		return;
	}
	TxtToast->SetText(FText::FromString(Message));
	TxtToast->SetColorAndOpacity(FSlateColor(bIsError ? ColSeal : ColQinglu));
}

//把星级转为星标文本
FString UCleanSoftTissueShopWidget::FormatStars(int32 Star)
{
	const int32 Clamped = FMath::Clamp(Star, 1, 3);
	FString Result;
	for (int32 Index = 0; Index < Clamped; ++Index)
	{
		Result += TEXT("★");
	}
	return Result;
}

//把品类代码转为中文标签
FString UCleanSoftTissueShopWidget::ResolveKindLabel(const FString& ItemKind)
{
	if (ItemKind == TEXT("pet")) return TEXT("灵宠");
	if (ItemKind == TEXT("trick")) return TEXT("绝招");
	if (ItemKind == TEXT("occultism")) return TEXT("秘术");
	if (ItemKind == TEXT("pill")) return TEXT("丹药");
	return ItemKind;
}
//*******************************************************************界面刷新*******************************************************************//


//*******************************************************************商店操作回调*******************************************************************//
void UCleanSoftTissueShopWidget::OnClickRoll()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		SetToast(TEXT("正在刷新商店货架..."));
		MatchSub->RollShop();
	}
}

void UCleanSoftTissueShopWidget::OnClickEndTurn()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		SetToast(TEXT("正在锁定阵容并向服务端请求权威战报..."));
		MatchSub->EndTurn();
	}
}

void UCleanSoftTissueShopWidget::OnClickAbandon()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		SetToast(TEXT("正在放弃本局..."));
		MatchSub->AbandonMatch();
	}
}

void UCleanSoftTissueShopWidget::OnClickRefreshSync()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		SetToast(TEXT("正在向服务端刷新同步最新对局状态..."));
		MatchSub->RefreshCurrentMatch();
	}
}

void UCleanSoftTissueShopWidget::OnClickBackLobby()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		const ECleanSoftTissueMatchPhase Phase = MatchSub->GetCurrentMatch().Phase;
		if (Phase == ECleanSoftTissueMatchPhase::Finished || Phase == ECleanSoftTissueMatchPhase::Abandoned)
		{
			MatchSub->ClearLocalMatchState();
		}
	}
	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
	{
		FString Err;
		ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Lobby")), false), Err);
	}
}

void UCleanSoftTissueShopWidget::OnClickPlayAgain()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		const FString ModeToStart = MatchSub->GetCurrentMatch().Mode.IsEmpty() ? TEXT("solo") : MatchSub->GetCurrentMatch().Mode;
		MatchSub->ClearLocalMatchState();
		if (ModeToStart == TEXT("duo"))
		{
			if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
			{
				FString Err;
				ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Lobby")), false), Err);
			}
			return;
		}
		SetToast(ModeToStart == TEXT("match") ? TEXT("正在开启新一局随机匹配...") : TEXT("正在开启新一局单机爬塔..."));
		MatchSub->StartMatch(ModeToStart);
	}
}

void UCleanSoftTissueShopWidget::OnClickSellPet()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		if (MatchSub->GetCurrentBuild().bHasPet)
		{
			SetToast(TEXT("正在卖出灵宠..."));
			MatchSub->SellOwnedItem(TEXT("pet"), MatchSub->GetCurrentBuild().Pet.ItemTag);
		}
	}
}

void UCleanSoftTissueShopWidget::OnClickSellTrick()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		if (MatchSub->GetCurrentBuild().bHasActiveTrick)
		{
			SetToast(TEXT("正在卖出主动招式..."));
			MatchSub->SellOwnedItem(TEXT("trick"), MatchSub->GetCurrentBuild().ActiveTrick.ItemTag);
		}
	}
}

void UCleanSoftTissueShopWidget::OnClickBuy0() { HandleBuySlot(0); }
void UCleanSoftTissueShopWidget::OnClickBuy1() { HandleBuySlot(1); }
void UCleanSoftTissueShopWidget::OnClickBuy2() { HandleBuySlot(2); }
void UCleanSoftTissueShopWidget::OnClickBuy3() { HandleBuySlot(3); }
void UCleanSoftTissueShopWidget::OnClickBuy4() { HandleBuySlot(4); }

void UCleanSoftTissueShopWidget::OnClickFreeze0() { HandleFreezeSlot(0); }
void UCleanSoftTissueShopWidget::OnClickFreeze1() { HandleFreezeSlot(1); }
void UCleanSoftTissueShopWidget::OnClickFreeze2() { HandleFreezeSlot(2); }
void UCleanSoftTissueShopWidget::OnClickFreeze3() { HandleFreezeSlot(3); }
void UCleanSoftTissueShopWidget::OnClickFreeze4() { HandleFreezeSlot(4); }

void UCleanSoftTissueShopWidget::OnClickSellOcc0() { HandleSellOccultism(0); }
void UCleanSoftTissueShopWidget::OnClickSellOcc1() { HandleSellOccultism(1); }
void UCleanSoftTissueShopWidget::OnClickSellOcc2() { HandleSellOccultism(2); }
void UCleanSoftTissueShopWidget::OnClickSellOcc3() { HandleSellOccultism(3); }
void UCleanSoftTissueShopWidget::OnClickSellOcc4() { HandleSellOccultism(4); }
void UCleanSoftTissueShopWidget::OnClickSellOcc5() { HandleSellOccultism(5); }

//统一购买商店槽位
void UCleanSoftTissueShopWidget::HandleBuySlot(int32 SlotIndex)
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		SetToast(TEXT("正在购买商品..."));
		MatchSub->BuyShopSlot(SlotIndex);
	}
}

//统一冻结商店槽位
void UCleanSoftTissueShopWidget::HandleFreezeSlot(int32 SlotIndex)
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->ToggleFreezeSlot(SlotIndex);
	}
}

//统一卖出秘术
void UCleanSoftTissueShopWidget::HandleSellOccultism(int32 OccIndex)
{
	if (!CachedOccTags.IsValidIndex(OccIndex) || CachedOccTags[OccIndex].IsEmpty())
	{
		return;
	}
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		SetToast(TEXT("正在卖出秘术..."));
		MatchSub->SellOwnedItem(TEXT("occultism"), CachedOccTags[OccIndex]);
	}
}
//*******************************************************************商店操作回调*******************************************************************//


//*******************************************************************子系统回调*******************************************************************//
//响应最新对局与商店状态
void UCleanSoftTissueShopWidget::HandleMatchStateUpdated(const FCleanSoftTissueMatchModel& MatchModel, const FCleanSoftTissueBuildModel& BuildModel)
{
	RefreshView(MatchModel, BuildModel);
	if (MatchModel.Phase == ECleanSoftTissueMatchPhase::Build)
	{
		SetToast(FString::Printf(TEXT("已同步至第 %d 回合商店（剩余灵石 %d）"), MatchModel.CurrentTurn, BuildModel.Gold));
	}
}

//响应业务请求失败
void UCleanSoftTissueShopWidget::HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage)
{
	SetToast(FString::Printf(TEXT("操作失败：%s"), *ErrorMessage), true);
}
//*******************************************************************子系统回调*******************************************************************//
