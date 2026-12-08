#include "Gameplay/Match/CleanSoftTissueShopWidget.h"

#include "Base/Support/Library/CleanSoftTissueCommonLibrary.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioSubsystem.h"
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
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"
#include "GameplayTagContainer.h"

namespace CleanSoftTissueShopWidgetPrivate
{
	using namespace CleanSoftTissueUIStyle;

	constexpr float DesignWidth = CanvasWidth;
	constexpr float DesignHeight = CanvasHeight;
	constexpr float TopRowY = 45.0f;
	constexpr float TopRowHeight = 88.0f;
	constexpr float TopPillHeight = 64.0f;
	constexpr float KindBarHeight = 5.0f;
	constexpr float SettleBadgeHeight = 69.0f;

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
			ImageWidget->SetColorAndOpacity(CardSub);
		}
	}

	UCanvasPanelSlot* Place(UCanvasPanel* CanvasPanel, UWidget* Child, FVector2D Pos, FVector2D Size, int32 ZOrder = 1)
	{
		UCanvasPanelSlot* Slot = CanvasPanel->AddChildToCanvas(Child);
		if (Slot)
		{
			Slot->SetPosition(Pos);
			Slot->SetSize(Size);
			Slot->SetZOrder(ZOrder);
		}
		return Slot;
	}

	UImage* AddBrushImage(UWidgetTree* Tree, UCanvasPanel* CanvasPanel, const FSlateBrush& Brush, FVector2D Pos, FVector2D Size, int32 ZOrder)
	{
		UImage* Image = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		Image->SetBrush(Brush);
		Image->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Place(CanvasPanel, Image, Pos, Size, ZOrder);
		return Image;
	}

	UTextBlock* AddLabel(UWidgetTree* Tree, UCanvasPanel* CanvasPanel, const FString& Text, int32 FontSize, const FLinearColor& Color,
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
		Place(CanvasPanel, Txt, Pos, Size, ZOrder);
		return Txt;
	}

	template <typename TextPtrType>
	UButton* AddPillButton(UWidgetTree* Tree, UCanvasPanel* CanvasPanel, const FString& Label, int32 FontSize,
		const FLinearColor& NormalFill, const FLinearColor& HoverFill, const FLinearColor& PressedFill,
		const FLinearColor& TextColor, FVector2D Pos, FVector2D Size, int32 ZOrder, TextPtrType& OutText,
		const FLinearColor& OutlineColor = Transparent, float OutlineWidth = 0.0f)
	{
		UButton* PillButton = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle Style = PillButton->GetStyle();
		Style.Normal = MakePillBrush(NormalFill, Size.Y, OutlineColor, OutlineWidth);
		Style.Hovered = MakePillBrush(HoverFill, Size.Y, OutlineColor, OutlineWidth);
		Style.Pressed = MakePillBrush(PressedFill, Size.Y, OutlineColor, OutlineWidth);
		Style.Disabled = MakePillBrush(InkDim, Size.Y, Line, HairlineWidth);
		PillButton->SetStyle(Style);

		UTextBlock* LabelWidget = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		LabelWidget->SetText(FText::FromString(Label));
		FSlateFontInfo FontInfo = LabelWidget->GetFont();
		FontInfo.Size = FontSize;
		LabelWidget->SetFont(FontInfo);
		LabelWidget->SetColorAndOpacity(FSlateColor(TextColor));
		LabelWidget->SetJustification(ETextJustify::Center);
		LabelWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		PillButton->AddChild(LabelWidget);
		if (UButtonSlot* BtnSlot = Cast<UButtonSlot>(LabelWidget->Slot))
		{
			BtnSlot->SetHorizontalAlignment(HAlign_Center);
			BtnSlot->SetVerticalAlignment(VAlign_Center);
		}
		OutText = LabelWidget;
		Place(CanvasPanel, PillButton, Pos, Size, ZOrder);
		return PillButton;
	}

	FString FallbackIconForKind(const FString& ItemKind)
	{
		if (ItemKind == TEXT("pet")) return TEXT("ui_ico_home");
		if (ItemKind == TEXT("trick")) return TEXT("ui_ico_loadout");
		if (ItemKind == TEXT("occultism")) return TEXT("ui_ico_codex");
		return TEXT("ui_ico_battle");
	}

	FLinearColor ResolveKindBarColor(const FString& ItemKind)
	{
		if (ItemKind == TEXT("pet")) return Green;
		if (ItemKind == TEXT("trick")) return Gold;
		if (ItemKind == TEXT("occultism")) return Vermilion;
		if (ItemKind == TEXT("pill")) return InkMid;
		return Line;
	}

	bool IsFlatStatTag(const FString& StatTag)
	{
		return StatTag == TEXT("Battle.Stat.Attack")
			|| StatTag == TEXT("Battle.Stat.Defense")
			|| StatTag == TEXT("Battle.Stat.MaxHP")
			|| StatTag == TEXT("Battle.Stat.Speed");
	}

	FString ResolveStatLabel(const FString& StatTag)
	{
		if (StatTag == TEXT("Battle.Stat.Attack")) return TEXT("攻击");
		if (StatTag == TEXT("Battle.Stat.Defense")) return TEXT("防御");
		if (StatTag == TEXT("Battle.Stat.MaxHP")) return TEXT("气血");
		if (StatTag == TEXT("Battle.Stat.Speed")) return TEXT("速度");
		if (StatTag == TEXT("Battle.Stat.Crit")) return TEXT("暴击");
		if (StatTag == TEXT("Battle.Stat.Combo")) return TEXT("连击");
		if (StatTag == TEXT("Battle.Stat.Dodge")) return TEXT("闪避");
		if (StatTag == TEXT("Battle.Stat.Counter")) return TEXT("反击");
		if (StatTag == TEXT("Battle.Stat.Stun")) return TEXT("击晕");
		if (StatTag == TEXT("Battle.Stat.LifeSteal")) return TEXT("吸血");
		if (StatTag == TEXT("Battle.Stat.AntiCrit")) return TEXT("抗暴");
		if (StatTag == TEXT("Battle.Stat.AntiCombo")) return TEXT("抗连击");
		if (StatTag == TEXT("Battle.Stat.AntiDodge")) return TEXT("抗闪避");
		if (StatTag == TEXT("Battle.Stat.AntiCounter")) return TEXT("抗反击");
		if (StatTag == TEXT("Battle.Stat.AntiStun")) return TEXT("抗击晕");
		if (StatTag == TEXT("Battle.Stat.AntiLifeSteal")) return TEXT("抗吸血");
		if (StatTag == TEXT("Battle.Stat.CritDamageBonus")) return TEXT("爆伤");
		if (StatTag == TEXT("Battle.Stat.CritDamageReduction")) return TEXT("爆抗");
		if (StatTag == TEXT("Battle.Stat.FinalDamageBonus")) return TEXT("最终增伤");
		if (StatTag == TEXT("Battle.Stat.FinalDamageReduction")) return TEXT("最终减伤");
		if (StatTag == TEXT("Battle.Stat.PetDamageBonus")) return TEXT("灵宠增伤");
		if (StatTag == TEXT("Battle.Stat.PetDamageReduction")) return TEXT("灵宠减伤");
		if (StatTag == TEXT("Battle.Stat.HealBonus")) return TEXT("治疗加成");
		return StatTag;
	}

	FString FormatBpsPercent(double ValueBps, bool bShowPlus)
	{
		const double Percent = ValueBps / 100.0;
		const TCHAR* Sign = (bShowPlus && Percent > 0.0) ? TEXT("+") : TEXT("");
		if (FMath::Abs(Percent - FMath::RoundToDouble(Percent)) < 0.05)
		{
			return FString::Printf(TEXT("%s%.0f%%"), Sign, Percent);
		}
		return FString::Printf(TEXT("%s%.1f%%"), Sign, Percent);
	}

	FString FormatStatAmount(const FString& StatTag, double Value, bool bShowPlus)
	{
		if (IsFlatStatTag(StatTag))
		{
			const TCHAR* Sign = (bShowPlus && Value > 0.0) ? TEXT("+") : TEXT("");
			return FString::Printf(TEXT("%s%.0f"), Sign, Value);
		}
		return FormatBpsPercent(Value, bShowPlus);
	}

	//仅格式化服务端下发的DerivedPreview数据，不在客户端重算任何派生公式
	FString FormatDerivedPreviewText(const FCleanSoftTissueBuildModel& Build)
	{
		if (!Build.DaoBody.bValid && Build.DaoBodyTag.IsEmpty())
		{
			return TEXT("实时派生：尚未择定道体，择定后将显示服务端下发的实时属性派生");
		}

		TArray<FString> Parts;
		if (Build.DerivedPreview.bValid)
		{
			for (const FCleanSoftTissueDerivedStatEntry& Entry : Build.DerivedPreview.Entries)
			{
				const FString Label = Entry.Label.IsEmpty() ? ResolveStatLabel(Entry.StatTag) : Entry.Label;
				if (Entry.bHasOverride)
				{
					Parts.Add(FString::Printf(TEXT("%s 锁定%s"), *Label, *FormatStatAmount(Entry.StatTag, Entry.OverrideValue, false)));
					continue;
				}
				TArray<FString> Deltas;
				if (!FMath::IsNearlyZero(Entry.FlatBonus))
				{
					Deltas.Add(FormatStatAmount(Entry.StatTag, Entry.FlatBonus, true));
				}
				if (!FMath::IsNearlyZero(Entry.PercentBps))
				{
					Deltas.Add(FormatBpsPercent(Entry.PercentBps, true));
				}
				const FString DeltaText = FString::Join(Deltas, TEXT("/"));
				Parts.Add(FString::Printf(TEXT("%s %s（终值%s）"),
					*Label, *DeltaText, *FormatStatAmount(Entry.StatTag, Entry.FinalValue, false)));
			}

			const FCleanSoftTissueDerivedMeta& Meta = Build.DerivedPreview.Meta;
			if (Meta.RoundShieldDefensePct > 0.0)
			{
				Parts.Add(FString::Printf(TEXT("回合盾 防御×%.0f%%"), Meta.RoundShieldDefensePct * 100.0));
			}
			if (!FMath::IsNearlyZero(Meta.DotDamageBps))
			{
				Parts.Add(FString::Printf(TEXT("持续伤 %s"), *FormatBpsPercent(Meta.DotDamageBps, true)));
			}
			if (Meta.BigHitEnergyGain > 0.0)
			{
				Parts.Add(FString::Printf(TEXT("重伤回能 +%.0f"), Meta.BigHitEnergyGain));
			}
			if (Meta.CounterDefenseDamageBps > 0.0)
			{
				Parts.Add(FString::Printf(TEXT("反击真伤 防御×%.0f%%"), Meta.CounterDefenseDamageBps / 100.0));
			}
			if (Meta.bForbidSummon)
			{
				Parts.Add(TEXT("禁战内召唤"));
			}
			if (Meta.MaxUnitsOverride > 0)
			{
				Parts.Add(FString::Printf(TEXT("单位上限 %d"), Meta.MaxUnitsOverride));
			}
		}

		if (Parts.Num() == 0)
		{
			if (!Build.DaoBody.DerivedSummary.IsEmpty())
			{
				return FString::Printf(TEXT("实时派生：%s"), *Build.DaoBody.DerivedSummary);
			}
			return TEXT("实时派生：当前无生效派生条目");
		}
		return FString::Printf(TEXT("实时派生：%s"), *FString::Join(Parts, TEXT("  ·  ")));
	}

	FString FormatTempModifiersText(const TMap<FString, double>& TempModifiers)
	{
		if (TempModifiers.Num() == 0)
		{
			return TEXT("下场临场反制：无（购买临场反制符仅对下场战斗生效）");
		}
		TArray<FString> Keys;
		TempModifiers.GetKeys(Keys);
		Keys.Sort();

		TArray<FString> Parts;
		for (const FString& Key : Keys)
		{
			const double Value = TempModifiers.FindRef(Key);
			if (FMath::IsNearlyZero(Value))
			{
				continue;
			}
			Parts.Add(FString::Printf(TEXT("%s %s"), *ResolveStatLabel(Key), *FormatStatAmount(Key, Value, true)));
		}
		if (Parts.Num() == 0)
		{
			return TEXT("下场临场反制：无（购买临场反制符仅对下场战斗生效）");
		}
		return FString::Printf(TEXT("下场反制生效：%s"), *FString::Join(Parts, TEXT("  ·  ")));
	}

	UTextBlock* CreateVerticalText(UWidgetTree* Tree, UVerticalBox* Box, int32 FontSize, const FLinearColor& Color, float BottomPadding)
	{
		UTextBlock* Txt = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo FontInfo = Txt->GetFont();
		FontInfo.Size = FontSize;
		Txt->SetFont(FontInfo);
		Txt->SetColorAndOpacity(FSlateColor(Color));
		Txt->SetAutoWrapText(true);
		Txt->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Txt))
		{
			BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BottomPadding));
		}
		return Txt;
	}
}

//*******************************************************************生命周期*******************************************************************//
//按青岚Bento视觉规范构建商店与阵容控件树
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

		if (ChoiceCards[0].BtnSelect) ChoiceCards[0].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickChoice0);
		if (ChoiceCards[1].BtnSelect) ChoiceCards[1].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickChoice1);
		if (ChoiceCards[2].BtnSelect) ChoiceCards[2].BtnSelect->OnClicked.AddDynamic(this, &UCleanSoftTissueShopWidget::OnClickChoice2);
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
				TxtCountdown->SetColorAndOpacity(FSlateColor(Vermilion));
			}
			else
			{
				TxtCountdown->SetText(FText::FromString(FString::Printf(TEXT("倒计时 %d 秒"), CeilSec)));
				TxtCountdown->SetColorAndOpacity(FSlateColor(CeilSec <= 10 ? Vermilion : Green));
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
//构建2560x1440自适应缩放画布与商店布局
void UCleanSoftTissueShopWidget::BuildWidgetTree()
{
	using namespace CleanSoftTissueShopWidgetPrivate;
	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = RootCanvas;

	UImage* FullBg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FullBg->SetBrush(MakeRoundedBrush(CleanSoftTissueUIStyle::CanvasColor));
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

	UCanvasPanel* DesignCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	SizeBox->AddChild(DesignCanvas);

	UTextBlock* UnusedLabel = nullptr;

	//1. 顶部资源栏
	const float TopPillY = TopRowY + (TopRowHeight - TopPillHeight) * 0.5f;
	const float TopTextY = TopRowY + 28.0f;

	ImgModeBadgeBg = AddBrushImage(WidgetTree, DesignCanvas, MakePillBrush(Green, TopPillHeight),
		FVector2D(SafeMargin, TopPillY), FVector2D(124.0f, TopPillHeight), 2);
	TxtModeBadge = AddLabel(WidgetTree, DesignCanvas, TEXT("爬塔"), FontSizeTitle, Card,
		FVector2D(SafeMargin, TopPillY + 15.0f), FVector2D(124.0f, 34.0f), 3, ETextJustify::Center);

	AddBrushImage(WidgetTree, DesignCanvas, MakeSubCardBrush(), FVector2D(193.0f, TopRowY), FVector2D(420.0f, TopRowHeight), 1);
	TxtTurnTier = AddLabel(WidgetTree, DesignCanvas, TEXT("第 1 回合  |  商店 1 阶"), FontSizeTitle, Ink,
		FVector2D(217.0f, TopTextY), FVector2D(372.0f, 36.0f), 3);

	AddBrushImage(WidgetTree, DesignCanvas, MakeSubCardBrush(), FVector2D(629.0f, TopRowY), FVector2D(270.0f, TopRowHeight), 1);
	TxtLives = AddLabel(WidgetTree, DesignCanvas, TEXT("道心 5 / 5"), FontSizeTitle, Vermilion,
		FVector2D(653.0f, TopTextY), FVector2D(222.0f, 36.0f), 3);

	AddBrushImage(WidgetTree, DesignCanvas, MakeSubCardBrush(), FVector2D(915.0f, TopRowY), FVector2D(360.0f, TopRowHeight), 1);
	TxtVictories = AddLabel(WidgetTree, DesignCanvas, TEXT("胜场 0 / 10"), FontSizeTitle, Green,
		FVector2D(939.0f, TopTextY), FVector2D(312.0f, 36.0f), 3);

	AddBrushImage(WidgetTree, DesignCanvas, MakeSubCardBrush(), FVector2D(1291.0f, TopRowY), FVector2D(500.0f, TopRowHeight), 1);
	TxtGold = AddLabel(WidgetTree, DesignCanvas, TEXT("灵石 10  |  免费刷新 1"), FontSizeTitle, GoldText,
		FVector2D(1315.0f, TopTextY), FVector2D(452.0f, 36.0f), 3);

	TxtCountdown = AddLabel(WidgetTree, DesignCanvas, TEXT("倒计时 60 秒"), FontSizeTitle, Green,
		FVector2D(1807.0f, TopTextY), FVector2D(270.0f, 36.0f), 3, ETextJustify::Right);
	TxtCountdown->SetVisibility(ESlateVisibility::Collapsed);

	BtnAbandon = AddPillButton(WidgetTree, DesignCanvas, TEXT("放弃本局"), FontSizeBody, Card, VermilionLight, VermilionLight, Vermilion,
		FVector2D(2093.0f, TopPillY), FVector2D(200.0f, TopPillHeight), 4, UnusedLabel, Vermilion, HairlineWidth);
	BtnBackLobby = AddPillButton(WidgetTree, DesignCanvas, TEXT("返回大厅"), FontSizeBody, Card, GreenLight, GreenLight, Ink,
		FVector2D(2309.0f, TopPillY), FVector2D(198.0f, TopPillHeight), 4, UnusedLabel, LineStrong, HairlineWidth);

	//2. 左栏：我方道体与阵容
	const float LeftX = 64.0f;
	const float LeftW = 1013.0f;
	const float MainY = 152.0f;

	//2a. 道体与实时派生预览面板
	AddBrushImage(WidgetTree, DesignCanvas, MakeCardBrush(), FVector2D(LeftX, MainY), FVector2D(LeftW, 316.0f), 1);
	AddLabel(WidgetTree, DesignCanvas, TEXT("我方道体 · 实时派生预览"), FontSizeCaption, InkDim,
		FVector2D(LeftX + 32.0f, MainY + 14.0f), FVector2D(360.0f, 22.0f), 3);
	TxtDaoBodyBadge = AddLabel(WidgetTree, DesignCanvas, TEXT("道体：待择定"), FontSizeBody, Green,
		FVector2D(LeftX + 396.0f, MainY + 12.0f), FVector2D(LeftW - 428.0f, 26.0f), 3, ETextJustify::Right);
	TxtHeroTitle = AddLabel(WidgetTree, DesignCanvas, TEXT("无名剑修  |  已服丹药 0 枚"), FontSizeTitle, Ink,
		FVector2D(LeftX + 32.0f, MainY + 40.0f), FVector2D(LeftW - 64.0f, 30.0f), 3);
	TxtHeroStats = AddLabel(WidgetTree, DesignCanvas, TEXT("攻 2400  |  防 860  |  血 12000  |  速 320"), FontSizeBody, Green,
		FVector2D(LeftX + 32.0f, MainY + 74.0f), FVector2D(LeftW - 64.0f, 28.0f), 3, ETextJustify::Left, false);
	TxtCoreSixStats = AddLabel(WidgetTree, DesignCanvas, TEXT("暴击 0%  |  连击 0%  |  闪避 0%  |  反击 0%  |  击晕 0%  |  吸血 0%"),
		FontSizeCaption, InkMid, FVector2D(LeftX + 32.0f, MainY + 106.0f), FVector2D(LeftW - 64.0f, 44.0f), 3, ETextJustify::Left, true);

	ImgDerivedBoxBg = AddBrushImage(WidgetTree, DesignCanvas, MakeRoundedBrush(GreenLight, SubRadius, GreenLine, HairlineWidth),
		FVector2D(LeftX + 24.0f, MainY + 154.0f), FVector2D(LeftW - 48.0f, 96.0f), 2);
	TxtDerivedPreview = AddLabel(WidgetTree, DesignCanvas, TEXT("实时派生：尚未择定道体"), FontSizeCaption, Ink,
		FVector2D(LeftX + 38.0f, MainY + 162.0f), FVector2D(LeftW - 76.0f, 80.0f), 3, ETextJustify::Left, true);

	ImgTempModifiersBg = AddBrushImage(WidgetTree, DesignCanvas, MakeSubCardBrush(),
		FVector2D(LeftX + 24.0f, MainY + 258.0f), FVector2D(LeftW - 48.0f, 44.0f), 2);
	TxtTempModifiers = AddLabel(WidgetTree, DesignCanvas, TEXT("下场临场反制：无（购买临场反制符仅对下场战斗生效）"), FontSizeCaption, InkDim,
		FVector2D(LeftX + 38.0f, MainY + 268.0f), FVector2D(LeftW - 76.0f, 26.0f), 3, ETextJustify::Left, false);

	//2b. 灵宠槽与主动招式槽并排
	const float TrioY = 484.0f;
	const float HalfW = 498.0f;
	const float TrioH = 232.0f;
	const float TrickX = LeftX + HalfW + 17.0f;

	//灵宠卡
	AddBrushImage(WidgetTree, DesignCanvas, MakeCardBrush(), FVector2D(LeftX, TrioY), FVector2D(HalfW, TrioH), 1);
	AddLabel(WidgetTree, DesignCanvas, TEXT("伴生灵宠（1槽）"), FontSizeCaption, InkDim,
		FVector2D(LeftX + 24.0f, TrioY + 14.0f), FVector2D(300.0f, 22.0f), 3);
	AddBrushImage(WidgetTree, DesignCanvas, MakeSubCardBrush(), FVector2D(LeftX + 24.0f, TrioY + 42.0f), FVector2D(80.0f, 80.0f), 2);
	ImgPetIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgPetIcon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Place(DesignCanvas, ImgPetIcon, FVector2D(LeftX + 30.0f, TrioY + 48.0f), FVector2D(68.0f, 68.0f), 3);
	TxtPetName = AddLabel(WidgetTree, DesignCanvas, TEXT("空槽位"), FontSizeTitle, Ink,
		FVector2D(LeftX + 120.0f, TrioY + 42.0f), FVector2D(HalfW - 144.0f, 30.0f), 3);
	TxtPetDesc = AddLabel(WidgetTree, DesignCanvas, TEXT("在右侧商店购买灵宠上阵"), FontSizeCaption, InkMid,
		FVector2D(LeftX + 120.0f, TrioY + 76.0f), FVector2D(HalfW - 144.0f, 84.0f), 3, ETextJustify::Left, true);
	BtnSellPet = AddPillButton(WidgetTree, DesignCanvas, TEXT("卖出 (+1金)"), FontSizeBody, Card, GreenLight, GreenLight, InkMid,
		FVector2D(LeftX + 24.0f, TrioY + 170.0f), FVector2D(HalfW - 48.0f, 44.0f), 4, TxtSellPet, LineStrong, HairlineWidth);

	//主动招式卡
	AddBrushImage(WidgetTree, DesignCanvas, MakeCardBrush(), FVector2D(TrickX, TrioY), FVector2D(HalfW, TrioH), 1);
	AddLabel(WidgetTree, DesignCanvas, TEXT("主动绝招（1槽）"), FontSizeCaption, InkDim,
		FVector2D(TrickX + 24.0f, TrioY + 14.0f), FVector2D(300.0f, 22.0f), 3);
	AddBrushImage(WidgetTree, DesignCanvas, MakeSubCardBrush(), FVector2D(TrickX + 24.0f, TrioY + 42.0f), FVector2D(80.0f, 80.0f), 2);
	ImgTrickIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgTrickIcon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Place(DesignCanvas, ImgTrickIcon, FVector2D(TrickX + 30.0f, TrioY + 48.0f), FVector2D(68.0f, 68.0f), 3);
	TxtTrickName = AddLabel(WidgetTree, DesignCanvas, TEXT("空槽位"), FontSizeTitle, Ink,
		FVector2D(TrickX + 120.0f, TrioY + 42.0f), FVector2D(HalfW - 144.0f, 30.0f), 3);
	TxtTrickDesc = AddLabel(WidgetTree, DesignCanvas, TEXT("在右侧商店购买主动招式"), FontSizeCaption, InkMid,
		FVector2D(TrickX + 120.0f, TrioY + 76.0f), FVector2D(HalfW - 144.0f, 84.0f), 3, ETextJustify::Left, true);
	BtnSellTrick = AddPillButton(WidgetTree, DesignCanvas, TEXT("卖出 (+1金)"), FontSizeBody, Card, GreenLight, GreenLight, InkMid,
		FVector2D(TrickX + 24.0f, TrioY + 170.0f), FVector2D(HalfW - 48.0f, 44.0f), 4, TxtSellTrick, LineStrong, HairlineWidth);

	//2c. 秘术6槽位区
	const float OccPanelY = 732.0f;
	const float OccPanelH = 655.0f;
	AddBrushImage(WidgetTree, DesignCanvas, MakeCardBrush(), FVector2D(LeftX, OccPanelY), FVector2D(LeftW, OccPanelH), 1);
	TxtOccHeader = AddLabel(WidgetTree, DesignCanvas, TEXT("已携被动秘术（0 / 6）  ·  满6槽需卖出腾位"), FontSizeTitle, Ink,
		FVector2D(LeftX + 20.0f, OccPanelY + 18.0f), FVector2D(LeftW - 40.0f, 34.0f), 3);

	const float OccCellW = 478.0f;
	const float OccCellH = 180.0f;
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const int32 Row = Index / 2;
		const int32 Column = Index % 2;
		const float CellX = LeftX + 20.0f + Column * (OccCellW + 17.0f);
		const float CellY = OccPanelY + 64.0f + Row * (OccCellH + 14.0f);

		FOccSlotWidgets& Cell = OccSlots[Index];
		Cell.Bg = AddBrushImage(WidgetTree, DesignCanvas, MakeSubCardBrush(), FVector2D(CellX, CellY), FVector2D(OccCellW, OccCellH), 2);
		AddBrushImage(WidgetTree, DesignCanvas, MakeSubCardBrush(), FVector2D(CellX + 14.0f, CellY + 14.0f), FVector2D(60.0f, 60.0f), 2);
		Cell.Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Cell.Icon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Place(DesignCanvas, Cell.Icon, FVector2D(CellX + 19.0f, CellY + 19.0f), FVector2D(50.0f, 50.0f), 3);
		Cell.Name = AddLabel(WidgetTree, DesignCanvas, TEXT("空秘术槽"), FontSizeBody, InkDim,
			FVector2D(CellX + 88.0f, CellY + 14.0f), FVector2D(OccCellW - 104.0f, 28.0f), 3);
		Cell.Desc = AddLabel(WidgetTree, DesignCanvas, TEXT(""), FontSizeCaption, InkMid,
			FVector2D(CellX + 88.0f, CellY + 46.0f), FVector2D(OccCellW - 104.0f, 76.0f), 3, ETextJustify::Left, true);
		Cell.BtnSell = AddPillButton(WidgetTree, DesignCanvas, TEXT("卖出 (+1金)"), FontSizeBody, Card, GreenLight, GreenLight, InkMid,
			FVector2D(CellX + 14.0f, CellY + 130.0f), FVector2D(OccCellW - 28.0f, 38.0f), 4, Cell.TxtSell, LineStrong, HairlineWidth);
	}

	//3. 右栏：本回合对手预览 + 五格玄宝商店 + 底部操作栏
	const float RightX = 1115.0f;
	const float RightW = 1381.0f;

	//3a. 本回合对手预览
	AddBrushImage(WidgetTree, DesignCanvas, MakeCardBrush(), FVector2D(RightX, MainY), FVector2D(RightW, 184.0f), 1);
	AddLabel(WidgetTree, DesignCanvas, TEXT("本回合对手"), FontSizeCaption, InkDim,
		FVector2D(RightX + 26.0f, MainY + 22.0f), FVector2D(300.0f, 24.0f), 3);
	AddBrushImage(WidgetTree, DesignCanvas, MakeSubCardBrush(), FVector2D(RightX + 26.0f, MainY + 50.0f), FVector2D(112.0f, 112.0f), 2);
	ImgOppIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ImgOppIcon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Place(DesignCanvas, ImgOppIcon, FVector2D(RightX + 34.0f, MainY + 58.0f), FVector2D(96.0f, 96.0f), 3);
	TxtOppTitle = AddLabel(WidgetTree, DesignCanvas, TEXT("本回合强敌：加载中..."), FontSizeTitle, Ink,
		FVector2D(RightX + 154.0f, MainY + 54.0f), FVector2D(RightW - 180.0f, 36.0f), 3);
	TxtOppStats = AddLabel(WidgetTree, DesignCanvas, TEXT(""), FontSizeBody, InkMid,
		FVector2D(RightX + 154.0f, MainY + 98.0f), FVector2D(RightW - 180.0f, 72.0f), 3, ETextJustify::Left, true);

	//3b. 五格玄宝商店货架
	const float ShopY = 352.0f;
	const float ShopH = 779.0f;
	AddBrushImage(WidgetTree, DesignCanvas, MakeCardBrush(), FVector2D(RightX, ShopY), FVector2D(RightW, ShopH), 1);
	TxtShopHeader = AddLabel(WidgetTree, DesignCanvas, TEXT("玄宝商店 · 1阶货架  （买同名自动升星 Lv1→Lv2→Lv3，异名替换返还旧星级金币）"),
		FontSizeTitle, Ink, FVector2D(RightX + 26.0f, ShopY + 24.0f), FVector2D(RightW - 52.0f, 36.0f), 3);

	const float SlotW = 253.0f;
	const float SlotH = 672.0f;
	const float SlotGap = 16.0f;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const float SlotX = RightX + 26.0f + Index * (SlotW + SlotGap);
		const float SlotY = ShopY + 83.0f;

		UCanvasPanel* SlotCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(DesignCanvas, SlotCanvas, FVector2D(SlotX, SlotY), FVector2D(SlotW, SlotH), 2);

		FShopSlotWidgets& SlotCard = ShopSlots[Index];
		SlotCard.Root = SlotCanvas;
		SlotCard.Bg = AddBrushImage(WidgetTree, SlotCanvas, MakeRoundedBrush(Card, CardRadius, Line, HairlineWidth),
			FVector2D(0.0f, 0.0f), FVector2D(SlotW, SlotH), 0);
		SlotCard.KindBar = AddBrushImage(WidgetTree, SlotCanvas, MakePillBrush(Line, KindBarHeight),
			FVector2D(CardRadius, 0.0f), FVector2D(SlotW - CardRadius * 2.0f, KindBarHeight), 1);
		AddBrushImage(WidgetTree, SlotCanvas, MakePillBrush(CardSub, 34.0f, Line, HairlineWidth),
			FVector2D(24.0f, 20.0f), FVector2D(SlotW - 48.0f, 34.0f), 1);
		SlotCard.KindTier = AddLabel(WidgetTree, SlotCanvas, TEXT("秘术 · 1阶"), FontSizeCaption, InkMid,
			FVector2D(24.0f, 24.0f), FVector2D(SlotW - 48.0f, 26.0f), 2, ETextJustify::Center);

		AddBrushImage(WidgetTree, SlotCanvas, MakeSubCardBrush(), FVector2D(74.0f, 64.0f), FVector2D(104.0f, 104.0f), 1);
		SlotCard.Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		SlotCard.Icon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Place(SlotCanvas, SlotCard.Icon, FVector2D(82.0f, 72.0f), FVector2D(88.0f, 88.0f), 2);

		SlotCard.Name = AddLabel(WidgetTree, SlotCanvas, TEXT("商品"), FontSizeTitle, Ink,
			FVector2D(16.0f, 184.0f), FVector2D(SlotW - 32.0f, 36.0f), 2, ETextJustify::Center);
		SlotCard.UpgradeBadgeBg = AddBrushImage(WidgetTree, SlotCanvas, MakePillBrush(GoldLight, 32.0f, Gold, HairlineWidth),
			FVector2D(36.0f, 226.0f), FVector2D(SlotW - 72.0f, 32.0f), 1);
		SlotCard.UpgradeBadgeBg->SetVisibility(ESlateVisibility::Collapsed);
		SlotCard.UpgradeBadge = AddLabel(WidgetTree, SlotCanvas, TEXT(""), FontSizeCaption, GoldText,
			FVector2D(16.0f, 230.0f), FVector2D(SlotW - 32.0f, 26.0f), 2, ETextJustify::Center);
		SlotCard.Desc = AddLabel(WidgetTree, SlotCanvas, TEXT(""), FontSizeCaption, InkMid,
			FVector2D(20.0f, 272.0f), FVector2D(SlotW - 40.0f, 250.0f), 2, ETextJustify::Left, true);

		SlotCard.PillModBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		SlotCard.PillModBox->SetVisibility(ESlateVisibility::Collapsed);
		Place(SlotCanvas, SlotCard.PillModBox, FVector2D(20.0f, 266.0f), FVector2D(SlotW - 40.0f, 260.0f), 2);
		SlotCard.PillPositiveMods = CreateVerticalText(WidgetTree, SlotCard.PillModBox, FontSizeCaption, Green, 8.0f);
		SlotCard.PillNegativeMods = CreateVerticalText(WidgetTree, SlotCard.PillModBox, FontSizeCaption, Vermilion, 8.0f);
		SlotCard.PillMetaNote = CreateVerticalText(WidgetTree, SlotCard.PillModBox, FontSizeCaption, GoldText, 0.0f);

		SlotCard.BtnBuy = AddPillButton(WidgetTree, SlotCanvas, TEXT("购买 (3金)"), FontSizeBody, Green, GreenHover, GreenPress, Card,
			FVector2D(20.0f, 536.0f), FVector2D(SlotW - 40.0f, 56.0f), 4, SlotCard.TxtBuy);
		SlotCard.BtnFreeze = AddPillButton(WidgetTree, SlotCanvas, TEXT("冻结"), FontSizeBody, Card, GreenLight, GreenLight, InkMid,
			FVector2D(20.0f, 604.0f), FVector2D(SlotW - 40.0f, 44.0f), 4, SlotCard.TxtFreeze, LineStrong, HairlineWidth);
		SlotCard.SoldBadge = AddLabel(WidgetTree, SlotCanvas, TEXT("已售罄"), FontSizeTitle, InkDim,
			FVector2D(16.0f, 300.0f), FVector2D(SlotW - 32.0f, 40.0f), 5, ETextJustify::Center);
		SlotCard.SoldBadge->SetVisibility(ESlateVisibility::Collapsed);
	}

	//3c. 底部命令栏
	const float CommandY = 1147.0f;
	const float CommandH = 240.0f;
	AddBrushImage(WidgetTree, DesignCanvas, MakeCardBrush(), FVector2D(RightX, CommandY), FVector2D(RightW, CommandH), 1);
	TxtToast = AddLabel(WidgetTree, DesignCanvas, TEXT("备战阶段：挑选灵宠、招式、秘术与丹药，搭配完成后点击「锁定阵容 · 开战」"),
		FontSizeBody, InkMid, FVector2D(RightX + 32.0f, CommandY + 32.0f), FVector2D(RightW - 64.0f, 48.0f), 3);

	BtnRoll = AddPillButton(WidgetTree, DesignCanvas, TEXT("刷新商店 (免费)"), FontSizeTitle, Green, GreenHover, GreenPress, Card,
		FVector2D(RightX + 32.0f, CommandY + 120.0f), FVector2D(480.0f, 96.0f), 4, TxtRollBtn);
	BtnEndTurn = AddPillButton(WidgetTree, DesignCanvas, TEXT("锁定阵容 · 开战"), FontSizeHero, Vermilion, VermilionHover, Vermilion, Card,
		FVector2D(RightX + RightW - 565.0f, CommandY + 120.0f), FVector2D(533.0f, 96.0f), 4, UnusedLabel);

	//3d-0. 开局道体三选一浮层（PendingChoice非空时展示，居中遮罩）
	UCanvasPanel* ChoiceOverlay = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(DesignCanvas, ChoiceOverlay, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 40);
	PanelChoiceOverlay = ChoiceOverlay;
	UImage* ChoiceScrim = AddBrushImage(WidgetTree, ChoiceOverlay, MakeRoundedBrush(Scrim),
		FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);
	ChoiceScrim->SetVisibility(ESlateVisibility::Visible);

	const float ChoiceModalW = 1920.0f;
	const float ChoiceModalH = 880.0f;
	const float ChoiceModalX = (DesignWidth - ChoiceModalW) * 0.5f;
	const float ChoiceModalY = (DesignHeight - ChoiceModalH) * 0.5f;
	AddBrushImage(WidgetTree, ChoiceOverlay, MakeCardBrush(), FVector2D(ChoiceModalX, ChoiceModalY), FVector2D(ChoiceModalW, ChoiceModalH), 2);
	AddBrushImage(WidgetTree, ChoiceOverlay, MakePillBrush(Green, 48.0f),
		FVector2D(ChoiceModalX + (ChoiceModalW - 210.0f) * 0.5f, ChoiceModalY + 34.0f), FVector2D(210.0f, 48.0f), 3);
	AddLabel(WidgetTree, ChoiceOverlay, TEXT("开局抉择"), FontSizeTitle, Card,
		FVector2D(ChoiceModalX + (ChoiceModalW - 210.0f) * 0.5f, ChoiceModalY + 44.0f), FVector2D(210.0f, 30.0f), 4, ETextJustify::Center);
	TxtChoiceTitle = AddLabel(WidgetTree, ChoiceOverlay, TEXT("择定开局道体（3选1）"), FontSizeHero, Ink,
		FVector2D(ChoiceModalX + 60.0f, ChoiceModalY + 96.0f), FVector2D(ChoiceModalW - 120.0f, 44.0f), 3, ETextJustify::Center);
	TxtChoiceSubtitle = AddLabel(WidgetTree, ChoiceOverlay, TEXT("择定道体将决定本局核心属性派生与代价约束，点击对应卡片立即生效"),
		FontSizeBody, InkMid, FVector2D(ChoiceModalX + 60.0f, ChoiceModalY + 146.0f), FVector2D(ChoiceModalW - 120.0f, 32.0f), 3, ETextJustify::Center);

	const float ChoiceCardW = 580.0f;
	const float ChoiceCardH = 620.0f;
	const float ChoiceCardGap = 36.0f;
	const float ChoiceStartX = ChoiceModalX + (ChoiceModalW - (ChoiceCardW * 3.0f + ChoiceCardGap * 2.0f)) * 0.5f;
	const float ChoiceCardY = ChoiceModalY + 206.0f;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const float CardX = ChoiceStartX + Index * (ChoiceCardW + ChoiceCardGap);
		UCanvasPanel* CardCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Place(ChoiceOverlay, CardCanvas, FVector2D(CardX, ChoiceCardY), FVector2D(ChoiceCardW, ChoiceCardH), 3);

		FDaoBodyChoiceCardWidgets& CardWidget = ChoiceCards[Index];
		CardWidget.Root = CardCanvas;
		AddBrushImage(WidgetTree, CardCanvas, MakeSubCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(ChoiceCardW, ChoiceCardH), 0);
		AddBrushImage(WidgetTree, CardCanvas, MakePillBrush(Green, 6.0f),
			FVector2D(SubRadius, 0.0f), FVector2D(ChoiceCardW - SubRadius * 2.0f, 6.0f), 1);

		CardWidget.Name = AddLabel(WidgetTree, CardCanvas, TEXT("道体名称"), FontSizeHero, Ink,
			FVector2D(24.0f, 28.0f), FVector2D(ChoiceCardW - 48.0f, 44.0f), 2, ETextJustify::Center);

		AddBrushImage(WidgetTree, CardCanvas, MakeRoundedBrush(GreenLight, SubRadius, GreenLine, HairlineWidth),
			FVector2D(24.0f, 90.0f), FVector2D(ChoiceCardW - 48.0f, 232.0f), 1);
		AddLabel(WidgetTree, CardCanvas, TEXT("正向派生收益"), FontSizeCaption, Green,
			FVector2D(42.0f, 106.0f), FVector2D(ChoiceCardW - 84.0f, 24.0f), 2);
		CardWidget.DerivedSummary = AddLabel(WidgetTree, CardCanvas, TEXT(""), FontSizeBody, Ink,
			FVector2D(42.0f, 136.0f), FVector2D(ChoiceCardW - 84.0f, 174.0f), 2, ETextJustify::Left, true);

		AddBrushImage(WidgetTree, CardCanvas, MakeRoundedBrush(VermilionLight, SubRadius, Vermilion, HairlineWidth),
			FVector2D(24.0f, 340.0f), FVector2D(ChoiceCardW - 48.0f, 166.0f), 1);
		AddLabel(WidgetTree, CardCanvas, TEXT("负向代价约束"), FontSizeCaption, Vermilion,
			FVector2D(42.0f, 356.0f), FVector2D(ChoiceCardW - 84.0f, 24.0f), 2);
		CardWidget.PenaltySummary = AddLabel(WidgetTree, CardCanvas, TEXT(""), FontSizeBody, Vermilion,
			FVector2D(42.0f, 386.0f), FVector2D(ChoiceCardW - 84.0f, 108.0f), 2, ETextJustify::Left, true);

		CardWidget.BtnSelect = AddPillButton(WidgetTree, CardCanvas, TEXT("择定此道体"), FontSizeTitle, Green, GreenHover, GreenPress, Card,
			FVector2D(40.0f, 528.0f), FVector2D(ChoiceCardW - 80.0f, 68.0f), 4, CardWidget.TxtSelect);
	}
	ChoiceOverlay->SetVisibility(ESlateVisibility::Collapsed);

	//3d. 双人模式等待对手同步遮罩（仅WaitingOpponent显示）
	UCanvasPanel* WaitOverlay = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(DesignCanvas, WaitOverlay, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 45);
	PanelWaitingOverlay = WaitOverlay;
	AddBrushImage(WidgetTree, WaitOverlay, MakeRoundedBrush(Scrim), FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);

	const float WaitW = 1013.0f;
	const float WaitH = 480.0f;
	const float WaitX = (DesignWidth - WaitW) * 0.5f;
	const float WaitY = (DesignHeight - WaitH) * 0.5f;
	AddBrushImage(WidgetTree, WaitOverlay, MakeCardBrush(), FVector2D(WaitX, WaitY), FVector2D(WaitW, WaitH), 2);
	AddBrushImage(WidgetTree, WaitOverlay, MakePillBrush(Green, 58.0f), FVector2D(WaitX + 413.0f, WaitY + 43.0f), FVector2D(187.0f, 58.0f), 3);
	AddLabel(WidgetTree, WaitOverlay, TEXT("等待同步"), FontSizeTitle, Card,
		FVector2D(WaitX + 413.0f, WaitY + 55.0f), FVector2D(187.0f, 36.0f), 4, ETextJustify::Center);
	TxtWaitingTitle = AddLabel(WidgetTree, WaitOverlay, TEXT("已锁定阵容，等待对手确认..."), FontSizeHero, Ink,
		FVector2D(WaitX + 53.0f, WaitY + 136.0f), FVector2D(WaitW - 106.0f, 48.0f), 3, ETextJustify::Center);
	TxtWaitingDetail = AddLabel(WidgetTree, WaitOverlay, TEXT("双方锁阵或倒计时结束后自动同步播放战报"), FontSizeBody, InkMid,
		FVector2D(WaitX + 53.0f, WaitY + 216.0f), FVector2D(WaitW - 106.0f, 101.0f), 3, ETextJustify::Center, true);
	BtnWaitingRefresh = AddPillButton(WidgetTree, WaitOverlay, TEXT("刷新同步"), FontSizeTitle, Green, GreenHover, GreenPress, Card,
		FVector2D(WaitX + 187.0f, WaitY + 349.0f), FVector2D(280.0f, 75.0f), 4, UnusedLabel);
	BtnWaitingAbandon = AddPillButton(WidgetTree, WaitOverlay, TEXT("认输退出"), FontSizeTitle, Card, VermilionLight, VermilionLight, Vermilion,
		FVector2D(WaitX + 547.0f, WaitY + 349.0f), FVector2D(280.0f, 75.0f), 4, UnusedLabel, Vermilion, HairlineWidth);
	WaitOverlay->SetVisibility(ESlateVisibility::Collapsed);

	//4. 终局结算遮罩（仅Finished/Abandoned显示）
	UCanvasPanel* SettleOverlay = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(DesignCanvas, SettleOverlay, FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 50);
	PanelSettlement = SettleOverlay;
	AddBrushImage(WidgetTree, SettleOverlay, MakeRoundedBrush(Scrim), FVector2D(0.0f, 0.0f), FVector2D(DesignWidth, DesignHeight), 0);

	const float ModalW = 1040.0f;
	const float ModalH = 613.0f;
	const float ModalX = (DesignWidth - ModalW) * 0.5f;
	const float ModalY = (DesignHeight - ModalH) * 0.5f;
	AddBrushImage(WidgetTree, SettleOverlay, MakeCardBrush(), FVector2D(ModalX, ModalY), FVector2D(ModalW, ModalH), 2);
	ImgSettleBadgeBg = AddBrushImage(WidgetTree, SettleOverlay, MakePillBrush(Green, SettleBadgeHeight),
		FVector2D(ModalX + (ModalW - 187.0f) * 0.5f, ModalY + 53.0f), FVector2D(187.0f, SettleBadgeHeight), 3);
	TxtSettleBadge = AddLabel(WidgetTree, SettleOverlay, TEXT("十胜通关"), FontSizeTitle, Card,
		FVector2D(ModalX + (ModalW - 187.0f) * 0.5f, ModalY + 70.0f), FVector2D(187.0f, 36.0f), 4, ETextJustify::Center);
	TxtSettleTitle = AddLabel(WidgetTree, SettleOverlay, TEXT("本局单机爬塔已结算"), FontSizeDisplay, Ink,
		FVector2D(ModalX + 53.0f, ModalY + 165.0f), FVector2D(ModalW - 106.0f, 64.0f), 3, ETextJustify::Center);
	TxtSettleDetail = AddLabel(WidgetTree, SettleOverlay, TEXT(""), FontSizeBody, InkMid,
		FVector2D(ModalX + 53.0f, ModalY + 264.0f), FVector2D(ModalW - 106.0f, 128.0f), 3, ETextJustify::Center, true);
	BtnPlayAgain = AddPillButton(WidgetTree, SettleOverlay, TEXT("再来一局"), FontSizeTitle, Green, GreenHover, GreenPress, Card,
		FVector2D(ModalX + 160.0f, ModalY + 453.0f), FVector2D(320.0f, 91.0f), 4, UnusedLabel);
	BtnSettleBackLobby = AddPillButton(WidgetTree, SettleOverlay, TEXT("返回大厅"), FontSizeTitle, Card, GreenLight, GreenLight, Ink,
		FVector2D(ModalX + 560.0f, ModalY + 453.0f), FVector2D(320.0f, 91.0f), 4, UnusedLabel, LineStrong, HairlineWidth);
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
		const FLinearColor BadgeCol = bIsDuoMatch ? Ink : Green;
		ImgModeBadgeBg->SetBrush(MakePillBrush(BadgeCol, TopPillHeight));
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
		FString GoldTextStr = FString::Printf(TEXT("灵石 %d  |  免费刷新 %d"), Build.Gold, Build.FreeRolls);
		if (Build.ExtraGoldPerTurn > 0)
		{
			GoldTextStr += FString::Printf(TEXT("  (+%d/回)"), Build.ExtraGoldPerTurn);
		}
		if (Build.PendingNextTurnGold > 0)
		{
			GoldTextStr += FString::Printf(TEXT("  (下回+%d)"), Build.PendingNextTurnGold);
		}
		TxtGold->SetText(FText::FromString(GoldTextStr));
	}
	if (TxtCountdown && !bIsDuoMatch)
	{
		TxtCountdown->SetVisibility(ESlateVisibility::Collapsed);
	}

	//主角道体与实时派生面板（仅展示服务端下发数值）
	if (TxtDaoBodyBadge)
	{
		if (Build.DaoBody.bValid && !Build.DaoBody.DisplayName.IsEmpty())
		{
			TxtDaoBodyBadge->SetText(FText::FromString(FString::Printf(TEXT("已选道体：%s"), *Build.DaoBody.DisplayName)));
			TxtDaoBodyBadge->SetColorAndOpacity(FSlateColor(Green));
		}
		else if (!Build.DaoBodyTag.IsEmpty())
		{
			TxtDaoBodyBadge->SetText(FText::FromString(FString::Printf(TEXT("已选道体：%s"), *Build.DaoBodyTag)));
			TxtDaoBodyBadge->SetColorAndOpacity(FSlateColor(Green));
		}
		else
		{
			TxtDaoBodyBadge->SetText(FText::FromString(TEXT("道体：待择定")));
			TxtDaoBodyBadge->SetColorAndOpacity(FSlateColor(GoldText));
		}
	}
	if (TxtHeroTitle)
	{
		FString TitleStr = FString::Printf(TEXT("%s  |  已服丹药 %d 枚"),
			Build.HeroName.IsEmpty() ? TEXT("无名剑修") : *Build.HeroName, Build.PillsConsumed);
		if (Build.ExtraGoldPerTurn > 0)
		{
			TitleStr += FString::Printf(TEXT("  |  经济丹 +%d金/回"), Build.ExtraGoldPerTurn);
		}
		TxtHeroTitle->SetText(FText::FromString(TitleStr));
	}
	if (TxtHeroStats)
	{
		TxtHeroStats->SetText(FText::FromString(FString::Printf(
			TEXT("攻击 %.0f (%+.0f)   |   防御 %.0f (%+.0f)   |   气血 %.0f (%+.0f)   |   速度 %.0f (%+.0f)"),
			Build.HeroAttack, Build.BonusAttack,
			Build.HeroDefense, Build.BonusDefense,
			Build.HeroMaxHP, Build.BonusMaxHP,
			Build.HeroSpeed, Build.BonusSpeed)));
	}
	if (TxtCoreSixStats)
	{
		const FCleanSoftTissueStatPanel& Panel = Build.Stats;
		FString Line1 = FString::Printf(
			TEXT("暴击 %s  |  连击 %s  |  闪避 %s  |  反击 %s  |  击晕 %s  |  吸血 %s"),
			*FormatBpsPercent(Panel.Crit, false),
			*FormatBpsPercent(Panel.Combo, false),
			*FormatBpsPercent(Panel.Dodge, false),
			*FormatBpsPercent(Panel.Counter, false),
			*FormatBpsPercent(Panel.Stun, false),
			*FormatBpsPercent(Panel.LifeSteal, false));

		TArray<FString> ExtraParts;
		if (!FMath::IsNearlyZero(Panel.CritDamageBonus)) ExtraParts.Add(FString::Printf(TEXT("爆伤%s"), *FormatBpsPercent(Panel.CritDamageBonus, true)));
		if (!FMath::IsNearlyZero(Panel.FinalBonus)) ExtraParts.Add(FString::Printf(TEXT("终增%s"), *FormatBpsPercent(Panel.FinalBonus, true)));
		if (!FMath::IsNearlyZero(Panel.FinalReduction)) ExtraParts.Add(FString::Printf(TEXT("终减%s"), *FormatBpsPercent(Panel.FinalReduction, true)));
		if (!FMath::IsNearlyZero(Panel.PetDamageBonus)) ExtraParts.Add(FString::Printf(TEXT("宠增%s"), *FormatBpsPercent(Panel.PetDamageBonus, true)));
		if (!FMath::IsNearlyZero(Panel.HealBonus)) ExtraParts.Add(FString::Printf(TEXT("治疗%s"), *FormatBpsPercent(Panel.HealBonus, true)));
		if (!FMath::IsNearlyZero(Panel.AntiCrit)) ExtraParts.Add(FString::Printf(TEXT("抗暴%s"), *FormatBpsPercent(Panel.AntiCrit, false)));
		if (!FMath::IsNearlyZero(Panel.AntiDodge)) ExtraParts.Add(FString::Printf(TEXT("抗闪%s"), *FormatBpsPercent(Panel.AntiDodge, false)));
		if (!FMath::IsNearlyZero(Panel.AntiStun)) ExtraParts.Add(FString::Printf(TEXT("抗晕%s"), *FormatBpsPercent(Panel.AntiStun, false)));
		if (!FMath::IsNearlyZero(Panel.CritDamageReduction)) ExtraParts.Add(FString::Printf(TEXT("爆抗%s"), *FormatBpsPercent(Panel.CritDamageReduction, false)));

		if (ExtraParts.Num() > 0)
		{
			Line1 += TEXT("\n") + FString::Join(ExtraParts, TEXT("  ·  "));
		}
		TxtCoreSixStats->SetText(FText::FromString(Line1));
	}
	if (TxtDerivedPreview)
	{
		TxtDerivedPreview->SetText(FText::FromString(FormatDerivedPreviewText(Build)));
	}
	if (ImgDerivedBoxBg)
	{
		ImgDerivedBoxBg->SetBrush(Build.DaoBody.bValid
			? MakeRoundedBrush(GreenLight, SubRadius, GreenLine, HairlineWidth)
			: MakeSubCardBrush());
	}
	const bool bHasTempModifiers = Build.TempModifiers.Num() > 0;
	if (ImgTempModifiersBg)
	{
		ImgTempModifiersBg->SetBrush(bHasTempModifiers
			? MakeRoundedBrush(VermilionLight, SubRadius, Vermilion, HairlineWidth)
			: MakeSubCardBrush());
	}
	if (TxtTempModifiers)
	{
		TxtTempModifiers->SetText(FText::FromString(FormatTempModifiersText(Build.TempModifiers)));
		TxtTempModifiers->SetColorAndOpacity(FSlateColor(bHasTempModifiers ? Vermilion : InkDim));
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
			if (Cell.Bg) Cell.Bg->SetBrush(MakeRoundedBrush(Card, SubRadius, Green, EmphasisWidth));
			ApplyItemIcon(Cell.Icon, Occ.IconPath, TEXT("ui_ico_codex"));
			if (Cell.Icon) Cell.Icon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			if (Cell.Name)
			{
				Cell.Name->SetText(FText::FromString(FString::Printf(TEXT("%s %s"), *Occ.DisplayName, *FormatStars(Occ.Star))));
				Cell.Name->SetColorAndOpacity(FSlateColor(Ink));
			}
			if (Cell.Desc) Cell.Desc->SetText(FText::FromString(Occ.Description));
			if (Cell.TxtSell) Cell.TxtSell->SetText(FText::FromString(FString::Printf(TEXT("卖出 (+%d金)"), Occ.SellPrice)));
			if (Cell.BtnSell) Cell.BtnSell->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			CachedOccTags.Add(FString());
			if (Cell.Bg) Cell.Bg->SetBrush(MakeSubCardBrush());
			if (Cell.Icon) Cell.Icon->SetVisibility(ESlateVisibility::Hidden);
			if (Cell.Name)
			{
				Cell.Name->SetText(FText::FromString(FString::Printf(TEXT("空秘术槽 %d"), Index + 1)));
				Cell.Name->SetColorAndOpacity(FSlateColor(InkDim));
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
		FShopSlotWidgets& SlotCard = ShopSlots[Index];
		if (Index >= Build.ShopSlots.Num())
		{
			if (SlotCard.Root) SlotCard.Root->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		if (SlotCard.Root) SlotCard.Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

		const FCleanSoftTissueShopSlot& ShopItem = Build.ShopSlots[Index];
		const bool bIsPill = (ShopItem.ItemKind == TEXT("pill"));
		const bool bIsCounterPill = bIsPill && ShopItem.bIsNextBattleOnly;
		const bool bIsEconomyPill = bIsPill && (ShopItem.GoldPerTurn > 0 || ShopItem.MaxStacks > 0);
		const bool bPillAtMaxStacks = bIsPill && ShopItem.MaxStacks > 0 && ShopItem.CurrentStacks >= ShopItem.MaxStacks;
		const bool bCanAfford = Build.Gold >= ShopItem.Price;
		const bool bAtMaxStar = ShopItem.CurrentStar >= 3;

		FSlateBrush SlotBrush = MakeRoundedBrush(Card, CardRadius, Line, HairlineWidth);
		if (ShopItem.bSold)
		{
			SlotBrush = MakeRoundedBrush(CardSub, CardRadius, Line, HairlineWidth);
		}
		else if (ShopItem.bFrozen)
		{
			SlotBrush = MakeRoundedBrush(GreenLight, CardRadius, Green, EmphasisWidth);
		}
		else if (ShopItem.bCanUpgrade)
		{
			SlotBrush = MakeGoldCardBrush();
		}
		else if (bIsCounterPill)
		{
			SlotBrush = MakeRoundedBrush(Card, CardRadius, Vermilion, EmphasisWidth);
		}
		else if (bIsEconomyPill)
		{
			SlotBrush = MakeRoundedBrush(Card, CardRadius, Gold, EmphasisWidth);
		}
		if (SlotCard.Bg) SlotCard.Bg->SetBrush(SlotBrush);

		FLinearColor KindColor = ResolveKindBarColor(ShopItem.ItemKind);
		if (bIsCounterPill)
		{
			KindColor = Vermilion;
		}
		else if (bIsEconomyPill)
		{
			KindColor = Gold;
		}
		else if (bIsPill && ShopItem.TagCategory == TEXT("Dual"))
		{
			KindColor = Green;
		}
		if (SlotCard.KindBar) SlotCard.KindBar->SetBrush(MakePillBrush(KindColor, KindBarHeight));

		if (SlotCard.KindTier)
		{
			FString KindTitle = ResolveKindLabel(ShopItem.ItemKind);
			if (bIsCounterPill)
			{
				KindTitle = TEXT("临场反制");
			}
			else if (bIsEconomyPill)
			{
				KindTitle = TEXT("经济丹");
			}
			else if (bIsPill && ShopItem.TagCategory == TEXT("Dual"))
			{
				KindTitle = TEXT("双面丹");
			}
			SlotCard.KindTier->SetText(FText::FromString(FString::Printf(TEXT("%s · %d阶"), *KindTitle, ShopItem.ShopTier)));
		}
		ApplyItemIcon(SlotCard.Icon, ShopItem.IconPath, FallbackIconForKind(ShopItem.ItemKind));
		if (SlotCard.Name) SlotCard.Name->SetText(FText::FromString(ShopItem.DisplayName));

		//丹药卡采用松绿正向/朱砂负向词条着色，其余品类沿用描述文本
		if (bIsPill && !ShopItem.bSold && SlotCard.PillModBox)
		{
			TArray<FString> PositiveLines;
			TArray<FString> NegativeLines;
			if (ShopItem.Modifiers.Num() > 0)
			{
				for (const FCleanSoftTissueStatModifier& Mod : ShopItem.Modifiers)
				{
					if (FMath::IsNearlyZero(Mod.Value))
					{
						continue;
					}
					const FString ModifierLine = FString::Printf(TEXT("%s %s"),
						*ResolveStatLabel(Mod.StatTag), *FormatStatAmount(Mod.StatTag, Mod.Value, true));
					if (Mod.Value > 0.0)
					{
						PositiveLines.Add(ModifierLine);
					}
					else
					{
						NegativeLines.Add(ModifierLine);
					}
				}
			}
			else if (!ShopItem.StatTag.IsEmpty() && !FMath::IsNearlyZero(ShopItem.AddFlatValue))
			{
				const FString ModifierLine = FString::Printf(TEXT("%s %s"),
					*ResolveStatLabel(ShopItem.StatTag), *FormatStatAmount(ShopItem.StatTag, ShopItem.AddFlatValue, true));
				if (ShopItem.AddFlatValue > 0.0)
				{
					PositiveLines.Add(ModifierLine);
				}
				else
				{
					NegativeLines.Add(ModifierLine);
				}
			}
			if (ShopItem.GoldPerTurn > 0)
			{
				PositiveLines.Add(FString::Printf(TEXT("每回合 +%d 灵石"), ShopItem.GoldPerTurn));
			}

			if (SlotCard.Desc) SlotCard.Desc->SetVisibility(ESlateVisibility::Collapsed);
			SlotCard.PillModBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

			if (SlotCard.PillPositiveMods)
			{
				if (PositiveLines.Num() > 0)
				{
					SlotCard.PillPositiveMods->SetText(FText::FromString(TEXT("增益：\n") + FString::Join(PositiveLines, TEXT("\n"))));
					SlotCard.PillPositiveMods->SetColorAndOpacity(FSlateColor(Green));
					SlotCard.PillPositiveMods->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
				}
				else
				{
					SlotCard.PillPositiveMods->SetVisibility(ESlateVisibility::Collapsed);
				}
			}
			if (SlotCard.PillNegativeMods)
			{
				if (NegativeLines.Num() > 0)
				{
					SlotCard.PillNegativeMods->SetText(FText::FromString(TEXT("代价：\n") + FString::Join(NegativeLines, TEXT("\n"))));
					SlotCard.PillNegativeMods->SetColorAndOpacity(FSlateColor(Vermilion));
					SlotCard.PillNegativeMods->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
				}
				else
				{
					SlotCard.PillNegativeMods->SetVisibility(ESlateVisibility::Collapsed);
				}
			}
			if (SlotCard.PillMetaNote)
			{
				FString MetaText;
				FLinearColor MetaColor = GoldText;
				if (bIsCounterPill)
				{
					MetaText = TEXT("仅下场战斗生效，战后清空");
					MetaColor = Vermilion;
				}
				else if (ShopItem.MaxStacks > 0)
				{
					MetaText = bPillAtMaxStacks
						? FString::Printf(TEXT("经济丹已满层（%d/%d）"), ShopItem.CurrentStacks, ShopItem.MaxStacks)
						: FString::Printf(TEXT("经济丹叠层：%d / %d"), ShopItem.CurrentStacks, ShopItem.MaxStacks);
					MetaColor = bPillAtMaxStacks ? Vermilion : GoldText;
				}
				if (!MetaText.IsEmpty())
				{
					SlotCard.PillMetaNote->SetText(FText::FromString(MetaText));
					SlotCard.PillMetaNote->SetColorAndOpacity(FSlateColor(MetaColor));
					SlotCard.PillMetaNote->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
				}
				else
				{
					SlotCard.PillMetaNote->SetVisibility(ESlateVisibility::Collapsed);
				}
			}
		}
		else
		{
			if (SlotCard.PillModBox) SlotCard.PillModBox->SetVisibility(ESlateVisibility::Collapsed);
			if (SlotCard.Desc)
			{
				SlotCard.Desc->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
				SlotCard.Desc->SetText(FText::FromString(ShopItem.Description));
			}
		}

		if (SlotCard.UpgradeBadgeBg)
		{
			if (ShopItem.bSold)
			{
				SlotCard.UpgradeBadgeBg->SetVisibility(ESlateVisibility::Collapsed);
			}
			else if (ShopItem.bCanUpgrade)
			{
				SlotCard.UpgradeBadgeBg->SetBrush(MakePillBrush(GoldLight, 32.0f, Gold, HairlineWidth));
				SlotCard.UpgradeBadgeBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			}
			else if (bIsCounterPill)
			{
				SlotCard.UpgradeBadgeBg->SetBrush(MakePillBrush(VermilionLight, 32.0f, Vermilion, HairlineWidth));
				SlotCard.UpgradeBadgeBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			}
			else if (bIsEconomyPill)
			{
				SlotCard.UpgradeBadgeBg->SetBrush(MakePillBrush(GoldLight, 32.0f, Gold, HairlineWidth));
				SlotCard.UpgradeBadgeBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			}
			else if (bIsPill)
			{
				SlotCard.UpgradeBadgeBg->SetBrush(MakePillBrush(GreenLight, 32.0f, GreenLine, HairlineWidth));
				SlotCard.UpgradeBadgeBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			}
			else
			{
				SlotCard.UpgradeBadgeBg->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		if (SlotCard.UpgradeBadge)
		{
			if (ShopItem.bSold)
			{
				SlotCard.UpgradeBadge->SetText(FText::GetEmpty());
			}
			else if (ShopItem.bCanUpgrade)
			{
				SlotCard.UpgradeBadge->SetText(FText::FromString(FString::Printf(TEXT("可升至 %s !"), *FormatStars(ShopItem.CurrentStar + 1))));
				SlotCard.UpgradeBadge->SetColorAndOpacity(FSlateColor(GoldText));
			}
			else if (bAtMaxStar)
			{
				SlotCard.UpgradeBadge->SetText(FText::FromString(TEXT("已满三星 ★★★")));
				SlotCard.UpgradeBadge->SetColorAndOpacity(FSlateColor(GoldText));
			}
			else if (bIsCounterPill)
			{
				SlotCard.UpgradeBadge->SetText(FText::FromString(TEXT("临场反制 · 仅下场")));
				SlotCard.UpgradeBadge->SetColorAndOpacity(FSlateColor(Vermilion));
			}
			else if (bIsEconomyPill)
			{
				if (ShopItem.MaxStacks > 0)
				{
					SlotCard.UpgradeBadge->SetText(FText::FromString(FString::Printf(TEXT("经济丹 (%d/%d)"), ShopItem.CurrentStacks, ShopItem.MaxStacks)));
				}
				else
				{
					SlotCard.UpgradeBadge->SetText(FText::FromString(FString::Printf(TEXT("经济丹 (+%d金/回)"), ShopItem.GoldPerTurn)));
				}
				SlotCard.UpgradeBadge->SetColorAndOpacity(FSlateColor(bPillAtMaxStacks ? Vermilion : GoldText));
			}
			else if (bIsPill && ShopItem.TagCategory == TEXT("Dual"))
			{
				SlotCard.UpgradeBadge->SetText(FText::FromString(TEXT("双面丹 · 永驻盈亏")));
				SlotCard.UpgradeBadge->SetColorAndOpacity(FSlateColor(Green));
			}
			else if (bIsPill)
			{
				SlotCard.UpgradeBadge->SetText(FText::FromString(TEXT("即服永久加成")));
				SlotCard.UpgradeBadge->SetColorAndOpacity(FSlateColor(Green));
			}
			else
			{
				SlotCard.UpgradeBadge->SetText(FText::GetEmpty());
			}
		}

		if (SlotCard.SoldBadge) SlotCard.SoldBadge->SetVisibility(ShopItem.bSold ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (SlotCard.BtnBuy)
		{
			SlotCard.BtnBuy->SetVisibility(ShopItem.bSold ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
			SlotCard.BtnBuy->SetIsEnabled(!ShopItem.bSold && bCanAfford && !bAtMaxStar && !bPillAtMaxStacks);
		}
		if (SlotCard.TxtBuy)
		{
			if (bPillAtMaxStacks)
			{
				SlotCard.TxtBuy->SetText(FText::FromString(TEXT("已达上限")));
			}
			else if (ShopItem.bCanUpgrade)
			{
				SlotCard.TxtBuy->SetText(FText::FromString(FString::Printf(TEXT("升星 (%d金)"), ShopItem.Price)));
			}
			else
			{
				SlotCard.TxtBuy->SetText(FText::FromString(FString::Printf(TEXT("购买 (%d金)"), ShopItem.Price)));
			}
		}
		if (SlotCard.BtnFreeze)
		{
			SlotCard.BtnFreeze->SetVisibility(ShopItem.bSold ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
		}
		if (SlotCard.TxtFreeze)
		{
			SlotCard.TxtFreeze->SetText(FText::FromString(ShopItem.bFrozen ? TEXT("取消冻结") : TEXT("冻结留存")));
		}
	}

	//开局道体三选一浮层（断线重连后收到非空PendingChoice自动恢复展示，择定后自动隐藏）
	const bool bShowChoice = (Match.Phase == ECleanSoftTissueMatchPhase::Build)
		&& Build.PendingChoice.bValid
		&& Build.PendingChoice.Options.Num() > 0;
	CachedChoiceId = bShowChoice ? Build.PendingChoice.ChoiceId : FString();
	CachedChoiceOptionTags.Reset();
	if (PanelChoiceOverlay)
	{
		PanelChoiceOverlay->SetVisibility(bShowChoice ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (bShowChoice)
	{
		if (TxtChoiceTitle)
		{
			const FString TitleStr = Build.PendingChoice.Title.IsEmpty() ? TEXT("择定开局道体（3选1）") : Build.PendingChoice.Title;
			TxtChoiceTitle->SetText(FText::FromString(TitleStr));
		}
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FDaoBodyChoiceCardWidgets& CardWidget = ChoiceCards[Index];
			if (Index < Build.PendingChoice.Options.Num())
			{
				const FCleanSoftTissueChoiceOption& Option = Build.PendingChoice.Options[Index];
				CachedChoiceOptionTags.Add(Option.Tag);
				if (CardWidget.Root) CardWidget.Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
				if (CardWidget.Name)
				{
					CardWidget.Name->SetText(FText::FromString(Option.DisplayName.IsEmpty() ? Option.Tag : Option.DisplayName));
				}
				if (CardWidget.DerivedSummary)
				{
					const FString DerivedStr = Option.DerivedSummary.IsEmpty() ? Option.Description : Option.DerivedSummary;
					CardWidget.DerivedSummary->SetText(FText::FromString(DerivedStr));
				}
				if (CardWidget.PenaltySummary)
				{
					const FString PenaltyStr = Option.PenaltySummary.IsEmpty() ? TEXT("无额外代价") : Option.PenaltySummary;
					CardWidget.PenaltySummary->SetText(FText::FromString(PenaltyStr));
				}
				if (CardWidget.BtnSelect) CardWidget.BtnSelect->SetIsEnabled(true);
			}
			else
			{
				CachedChoiceOptionTags.Add(FString());
				if (CardWidget.Root) CardWidget.Root->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}

	//刷新按钮文案与禁用态
	const bool bCanRoll = (Build.FreeRolls > 0) || (Build.Gold >= Build.RollCost);
	if (BtnRoll) BtnRoll->SetIsEnabled(!bShowChoice && bCanRoll && Match.Phase == ECleanSoftTissueMatchPhase::Build);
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
	if (BtnEndTurn) BtnEndTurn->SetIsEnabled(!bShowChoice && Match.Phase == ECleanSoftTissueMatchPhase::Build);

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
		if (ImgSettleBadgeBg)
		{
			ImgSettleBadgeBg->SetBrush(MakePillBrush(Match.Outcome == TEXT("victory") ? Green : Vermilion, SettleBadgeHeight));
		}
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
	TxtToast->SetColorAndOpacity(FSlateColor(bIsError ? Vermilion : Green));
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

void UCleanSoftTissueShopWidget::OnClickChoice0() { HandleChooseOption(0); }
void UCleanSoftTissueShopWidget::OnClickChoice1() { HandleChooseOption(1); }
void UCleanSoftTissueShopWidget::OnClickChoice2() { HandleChooseOption(2); }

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

//统一提交通用多选一事件
void UCleanSoftTissueShopWidget::HandleChooseOption(int32 OptionIndex)
{
	if (!CachedChoiceOptionTags.IsValidIndex(OptionIndex) || CachedChoiceOptionTags[OptionIndex].IsEmpty())
	{
		return;
	}
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		if (MatchSub->IsRequestInFlight())
		{
			return;
		}
		for (int32 Index = 0; Index < 3; ++Index)
		{
			if (ChoiceCards[Index].BtnSelect)
			{
				ChoiceCards[Index].BtnSelect->SetIsEnabled(false);
			}
		}
		SetToast(TEXT("正在向服务端确认所选道体..."));
		MatchSub->ChooseOption(CachedChoiceId, CachedChoiceOptionTags[OptionIndex]);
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
	if (ActionName == TEXT("ChooseOption"))
	{
		for (int32 Index = 0; Index < 3; ++Index)
		{
			if (ChoiceCards[Index].BtnSelect)
			{
				ChoiceCards[Index].BtnSelect->SetIsEnabled(true);
			}
		}
	}
	SetToast(FString::Printf(TEXT("操作失败：%s"), *ErrorMessage), true);
}
//*******************************************************************子系统回调*******************************************************************//
