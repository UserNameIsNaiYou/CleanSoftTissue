#include "Gameplay/Lobby/CleanSoftTissueLobbyWidget.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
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
#include "Engine/Texture2D.h"
#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"
#include "GameplayTagContainer.h"

namespace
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
		if (BtnReconnect) BtnReconnect->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickReconnect);
		if (BtnResumeMatch) BtnResumeMatch->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickResumeMatch);
		if (BtnAbandonActive) BtnAbandonActive->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickAbandonActive);
		if (BtnStartSolo) BtnStartSolo->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickStartSolo);
		if (BtnRandomMatch) BtnRandomMatch->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickRandomMatch);
		if (BtnDuoMatch) BtnDuoMatch->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickDuoMatch);
		if (BtnBattleTest) BtnBattleTest->OnClicked.AddDynamic(this, &UCleanSoftTissueLobbyWidget::OnClickBattleTest);
	}

	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnAuthUpdated.RemoveAll(this);
		MatchSub->OnMatchStateUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);

		MatchSub->OnAuthUpdated.AddDynamic(this, &UCleanSoftTissueLobbyWidget::HandleAuthUpdated);
		MatchSub->OnMatchStateUpdated.AddDynamic(this, &UCleanSoftTissueLobbyWidget::HandleMatchStateUpdated);
		MatchSub->OnMatchRequestFailed.AddDynamic(this, &UCleanSoftTissueLobbyWidget::HandleMatchRequestFailed);
	}

	RefreshView();
}

//解绑子系统事件
void UCleanSoftTissueLobbyWidget::NativeDestruct()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnAuthUpdated.RemoveAll(this);
		MatchSub->OnMatchStateUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
	}
	Super::NativeDestruct();
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************界面刷新*******************************************************************//
//构建1920x1080自适应缩放画布与全部控件
void UCleanSoftTissueLobbyWidget::BuildWidgetTree()
{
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

	//右上角联机与昵称栏
	TxtServerStatus = AddLabel(WidgetTree, Canvas, TEXT("连接服务端中..."), 15, ColQinglu, FVector2D(940.0f, 24.0f), FVector2D(280.0f, 28.0f), 3, ETextJustify::Right);
	TxtUserId = AddLabel(WidgetTree, Canvas, TEXT("游客身份未就绪"), 13, ColInkDim, FVector2D(940.0f, 58.0f), FVector2D(280.0f, 26.0f), 3, ETextJustify::Right);

	InputDisplayName = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	InputDisplayName->SetHintText(FText::FromString(TEXT("输入道号昵称")));
	Place(Canvas, InputDisplayName, FVector2D(1244.0f, 32.0f), FVector2D(260.0f, 50.0f), 4);

	BtnRename = AddStyledButton(WidgetTree, Canvas, TEXT("改名"), 16, ColQinglu, ColQingluHover, ColSheet,
		FVector2D(1520.0f, 32.0f), FVector2D(112.0f, 50.0f), 4);
	BtnReconnect = AddStyledButton(WidgetTree, Canvas, TEXT("重连登录"), 16, ColPaper2, ColQingluFill, ColInk,
		FVector2D(1648.0f, 32.0f), FVector2D(196.0f, 50.0f), 4, ColQinglu, 1.5f);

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
			TEXT("5心10胜异步真人镜像对抗，同回合/同胜场抽样匹配，自动归档历史战报与积分。\n（将于 M3 阶段开放）"),
			TEXT("M3 敬请期待"),
			ColInkDim, ColMuted, ColMuted, ColInkDim, false
		},
		{
			TEXT("双人"),
			TEXT("双人对战"),
			TEXT("房间码好友实时 1v1 同桌"),
			TEXT("创建4位房间码邀请好友对决，6心决胜，每回合60秒倒计时+3秒宽限，支持断线重连。\n（将于 M4 阶段开放）"),
			TEXT("M4 敬请期待"),
			ColInkDim, ColMuted, ColMuted, ColInkDim, false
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
}

//按当前登录态与活跃对局刷新界面显示
void UCleanSoftTissueLobbyWidget::RefreshView()
{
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
			TxtServerStatus->SetText(FText::FromString(TEXT("已连接服务端 (127.0.0.1:18080)")));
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
}

//更新底部状态提示
void UCleanSoftTissueLobbyWidget::SetToastMessage(const FString& Message, bool bIsError)
{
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

//随机匹配占位提示（M3开放）
void UCleanSoftTissueLobbyWidget::OnClickRandomMatch()
{
	SetToastMessage(TEXT("随机匹配（异步真人幽灵池）将于 M3 阶段开放，当前请游玩单机爬塔或演武测试"));
}

//双人对战占位提示（M4开放）
void UCleanSoftTissueLobbyWidget::OnClickDuoMatch()
{
	SetToastMessage(TEXT("双人对战（房间码好友实时1v1）将于 M4 阶段开放，当前请游玩单机爬塔或演武测试"));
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
//*******************************************************************按钮回调*******************************************************************//


//*******************************************************************子系统回调*******************************************************************//
//响应登录与改名结果
void UCleanSoftTissueLobbyWidget::HandleAuthUpdated(bool bSuccess, const FString& ErrorMessage)
{
	RefreshView();
	if (bSuccess)
	{
		SetToastMessage(TEXT("游客登录成功！点击「开始单机游玩」开启5心10胜爬塔，或进入「演武测试」自由配装。"));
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
			SetToastMessage(TEXT("旧对局已放弃，现在可以点击「开始单机游玩」开启新局。"));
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
//*******************************************************************子系统回调*******************************************************************//


//*******************************************************************返回大厅浮标*******************************************************************//
//构建右上角返回大厅按钮
TSharedRef<SWidget> UCleanSoftTissueReturnLobbyOverlay::RebuildWidget()
{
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
