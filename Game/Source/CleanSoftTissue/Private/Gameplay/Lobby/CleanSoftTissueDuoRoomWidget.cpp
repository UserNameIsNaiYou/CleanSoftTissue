#include "Gameplay/Lobby/CleanSoftTissueDuoRoomWidget.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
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
#include "Gameplay/Lobby/CleanSoftTissueScenarioLobby.h"
#include "Gameplay/Match/CleanSoftTissueMatchSubsystem.h"
#include "HAL/PlatformApplicationMisc.h"
#include "InputCoreTypes.h"
#include "Styling/SlateTypes.h"

namespace CleanSoftTissueDuoRoomPrivate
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

	bool IsValidRoomCodeFormat(const FString& Code)
	{
		if (Code.Len() != 4)
		{
			return false;
		}
		for (TCHAR Ch : Code)
		{
			if (!FChar::IsAlnum(Ch))
			{
				return false;
			}
		}
		return true;
	}
}

//*******************************************************************生命周期*******************************************************************//
//构建双人房模态控件树
TSharedRef<SWidget> UCleanSoftTissueDuoRoomWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildWidgetTree();
	}
	return Super::RebuildWidget();
}

//绑定按钮回调与房间委托
void UCleanSoftTissueDuoRoomWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);

	if (BtnScrimDismiss) { BtnScrimDismiss->OnClicked.RemoveAll(this); BtnScrimDismiss->OnClicked.AddDynamic(this, &UCleanSoftTissueDuoRoomWidget::OnClickClose); }
	if (BtnClose) { BtnClose->OnClicked.RemoveAll(this); BtnClose->OnClicked.AddDynamic(this, &UCleanSoftTissueDuoRoomWidget::OnClickClose); }
	if (BtnCreateDuoRoom) { BtnCreateDuoRoom->OnClicked.RemoveAll(this); BtnCreateDuoRoom->OnClicked.AddDynamic(this, &UCleanSoftTissueDuoRoomWidget::OnClickCreateRoom); }
	if (BtnJoinDuoRoom) { BtnJoinDuoRoom->OnClicked.RemoveAll(this); BtnJoinDuoRoom->OnClicked.AddDynamic(this, &UCleanSoftTissueDuoRoomWidget::OnClickJoinRoom); }
	if (BtnCopyDuoRoomCode) { BtnCopyDuoRoomCode->OnClicked.RemoveAll(this); BtnCopyDuoRoomCode->OnClicked.AddDynamic(this, &UCleanSoftTissueDuoRoomWidget::OnClickCopyRoomCode); }
	if (BtnStartDuoMatch) { BtnStartDuoMatch->OnClicked.RemoveAll(this); BtnStartDuoMatch->OnClicked.AddDynamic(this, &UCleanSoftTissueDuoRoomWidget::OnClickStartDuoMatch); }
	if (BtnLeaveDuoRoom) { BtnLeaveDuoRoom->OnClicked.RemoveAll(this); BtnLeaveDuoRoom->OnClicked.AddDynamic(this, &UCleanSoftTissueDuoRoomWidget::OnClickLeaveRoom); }

	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		MatchSub->OnRoomUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
		MatchSub->OnRoomUpdated.AddDynamic(this, &UCleanSoftTissueDuoRoomWidget::HandleRoomUpdated);
		MatchSub->OnMatchRequestFailed.AddDynamic(this, &UCleanSoftTissueDuoRoomWidget::HandleMatchRequestFailed);
	}

	RefreshRoomView();
	SetKeyboardFocus();
}

//解绑全部委托与按钮回调
void UCleanSoftTissueDuoRoomWidget::NativeDestruct()
{
	UButton* Buttons[] = {
		BtnScrimDismiss, BtnClose, BtnCreateDuoRoom, BtnJoinDuoRoom,
		BtnCopyDuoRoomCode, BtnStartDuoMatch, BtnLeaveDuoRoom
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
		MatchSub->OnRoomUpdated.RemoveAll(this);
		MatchSub->OnMatchRequestFailed.RemoveAll(this);
	}
	Super::NativeDestruct();
}

//响应Esc键关闭弹窗
FReply UCleanSoftTissueDuoRoomWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		OnClickClose();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************界面构建*******************************************************************//
//构建2560x1440遮罩与1440x880双人房卡片
void UCleanSoftTissueDuoRoomWidget::BuildWidgetTree()
{
	using namespace CleanSoftTissueDuoRoomPrivate;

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

	const float DuoX = 560.0f;
	const float DuoY = 280.0f;
	const float DuoW = 1440.0f;
	const float DuoH = 880.0f;

	//卡片底层（Visible阻断遮罩误关）
	UImage* CardSurface = AddSurface(WidgetTree, Canvas, UiStyle::MakeCardBrush(), FVector2D(DuoX, DuoY), FVector2D(DuoW, DuoH), 1);
	CardSurface->SetVisibility(ESlateVisibility::Visible);

	AddLabel(WidgetTree, Canvas, TEXT("双人好友 1v1 论剑房"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(DuoX + 48.0f, DuoY + 34.0f), FVector2D(900.0f, 48.0f), 3);
	BtnClose = AddPillButton(WidgetTree, Canvas, TEXT("关闭"), UiStyle::FontSizeBody,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(DuoX + DuoW - 48.0f - 140.0f, DuoY + 28.0f), FVector2D(140.0f, 56.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);
	AddHairline(WidgetTree, Canvas, FVector2D(DuoX + 48.0f, DuoY + 108.0f), FVector2D(DuoW - 96.0f, UiStyle::HairlineWidth), 3);

	//视图A：建房与输码进房
	UCanvasPanel* EntryPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, EntryPanel, FVector2D(DuoX + 48.0f, DuoY + 128.0f), FVector2D(DuoW - 96.0f, DuoH - 160.0f), 3);
	PanelDuoEntry = EntryPanel;

	//左侧：创建房间
	AddSurface(WidgetTree, EntryPanel, UiStyle::MakeSubCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(645.0f, 620.0f), 0);
	AddLabel(WidgetTree, EntryPanel, TEXT("创建新房间"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(36.0f, 40.0f), FVector2D(573.0f, 44.0f), 2);
	AddLabel(WidgetTree, EntryPanel, TEXT("生成 4 位房间码邀请好友入座，房主开局后双方同步进入备战。"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(36.0f, 116.0f), FVector2D(573.0f, 160.0f), 2, ETextJustify::Left, true);
	BtnCreateDuoRoom = AddPillButton(WidgetTree, EntryPanel, TEXT("创建房间"), UiStyle::FontSizeTitle,
		UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress, UiStyle::Card,
		FVector2D(36.0f, 496.0f), FVector2D(573.0f, 84.0f), 4);

	//右侧：输入房码加入
	AddSurface(WidgetTree, EntryPanel, UiStyle::MakeSubCardBrush(), FVector2D(699.0f, 0.0f), FVector2D(645.0f, 620.0f), 0);
	AddLabel(WidgetTree, EntryPanel, TEXT("输入房间码加入"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(735.0f, 40.0f), FVector2D(573.0f, 44.0f), 2);
	AddLabel(WidgetTree, EntryPanel, TEXT("输入好友报出的 4 位字母数字房间码即可入座等待，房主点击开战后自动同步进局。"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(735.0f, 116.0f), FVector2D(573.0f, 120.0f), 2, ETextJustify::Left, true);
	InputDuoRoomCode = AddPillInput(WidgetTree, EntryPanel, TEXT("输入 4 位房间码（如 K7M9）"),
		FVector2D(735.0f, 290.0f), FVector2D(573.0f, 76.0f), 4);
	BtnJoinDuoRoom = AddPillButton(WidgetTree, EntryPanel, TEXT("加入好友房间"), UiStyle::FontSizeTitle,
		UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress, UiStyle::Card,
		FVector2D(735.0f, 496.0f), FVector2D(573.0f, 84.0f), 4);

	TxtEntryStatus = AddCenteredLabel(WidgetTree, EntryPanel, TEXT("请选择创建房间或输入好友房间码加入。"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(0.0f, 644.0f), FVector2D(1344.0f, 52.0f), 2);

	//视图B：等待室
	UCanvasPanel* WaitPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Place(Canvas, WaitPanel, FVector2D(DuoX + 48.0f, DuoY + 128.0f), FVector2D(DuoW - 96.0f, DuoH - 160.0f), 3);
	PanelDuoWaiting = WaitPanel;

	AddSurface(WidgetTree, WaitPanel, UiStyle::MakeGreenCardBrush(), FVector2D(0.0f, 0.0f), FVector2D(1344.0f, 144.0f), 0);
	TxtDuoRoomCode = AddCenteredLabel(WidgetTree, WaitPanel, TEXT("房间码：----"), UiStyle::FontSizeDisplay, UiStyle::Green,
		FVector2D(43.0f, 0.0f), FVector2D(920.0f, 144.0f), 2, ETextJustify::Left);
	BtnCopyDuoRoomCode = AddPillButton(WidgetTree, WaitPanel, TEXT("复制房码"), UiStyle::FontSizeBody,
		UiStyle::Card, UiStyle::GreenLight, UiStyle::GreenLine, UiStyle::Ink,
		FVector2D(1088.0f, 38.0f), FVector2D(213.0f, 68.0f), 4,
		UiStyle::LineStrong, UiStyle::HairlineWidth, UiStyle::Green);

	//双人席位卡
	AddSurface(WidgetTree, WaitPanel, UiStyle::MakeSubCardBrush(), FVector2D(0.0f, 176.0f), FVector2D(645.0f, 240.0f), 0);
	AddLabel(WidgetTree, WaitPanel, TEXT("席位一 · 房主"), UiStyle::FontSizeCaption, UiStyle::Green,
		FVector2D(36.0f, 206.0f), FVector2D(573.0f, 36.0f), 2);
	TxtDuoHostName = AddLabel(WidgetTree, WaitPanel, TEXT("--"), UiStyle::FontSizeHero, UiStyle::Ink,
		FVector2D(36.0f, 256.0f), FVector2D(573.0f, 56.0f), 2);

	AddSurface(WidgetTree, WaitPanel, UiStyle::MakeSubCardBrush(), FVector2D(699.0f, 176.0f), FVector2D(645.0f, 240.0f), 0);
	AddLabel(WidgetTree, WaitPanel, TEXT("席位二 · 挑战者"), UiStyle::FontSizeCaption, UiStyle::InkMid,
		FVector2D(735.0f, 206.0f), FVector2D(573.0f, 36.0f), 2);
	TxtDuoGuestName = AddLabel(WidgetTree, WaitPanel, TEXT("等待好友输入房间码加入..."), UiStyle::FontSizeHero, UiStyle::InkDim,
		FVector2D(735.0f, 256.0f), FVector2D(573.0f, 56.0f), 2);

	TxtDuoRoomStatus = AddCenteredLabel(WidgetTree, WaitPanel, TEXT("把 4 位房间码发给好友，好友加入后即可开战"),
		UiStyle::FontSizeBody, UiStyle::InkMid, FVector2D(0.0f, 456.0f), FVector2D(1344.0f, 60.0f), 2);

	BtnStartDuoMatch = AddPillButton(WidgetTree, WaitPanel, TEXT("开始双人对决"), UiStyle::FontSizeTitle,
		UiStyle::Green, UiStyle::GreenHover, UiStyle::GreenPress, UiStyle::Card,
		FVector2D(240.0f, 566.0f), FVector2D(400.0f, 88.0f), 4);
	BtnLeaveDuoRoom = AddPillButton(WidgetTree, WaitPanel, TEXT("离开房间"), UiStyle::FontSizeTitle,
		UiStyle::Card, UiStyle::VermilionLight, UiStyle::VermilionLight, UiStyle::Vermilion,
		FVector2D(704.0f, 566.0f), FVector2D(400.0f, 88.0f), 4,
		UiStyle::Vermilion, UiStyle::HairlineWidth, UiStyle::VermilionHover);

	WaitPanel->SetVisibility(ESlateVisibility::Collapsed);
}
//*******************************************************************界面构建*******************************************************************//


//*******************************************************************外部刷新接口*******************************************************************//
//按当前双人房状态刷新建房进房与等待室视图
void UCleanSoftTissueDuoRoomWidget::RefreshRoomView()
{
	using namespace CleanSoftTissueDuoRoomPrivate;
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
		TxtDuoRoomCode->SetText(FText::FromString(FString::Printf(TEXT("房间码：%s"), *Room.RoomCode)));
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
		TxtDuoRoomStatus->SetColorAndOpacity(FSlateColor(UiStyle::InkMid));
		if (Room.bIsHost)
		{
			TxtDuoRoomStatus->SetText(FText::FromString(Room.bCanStart
				? TEXT("好友已就位！点击「开始双人对决」，双方立即同步进入备战")
				: TEXT("请把上方 4 位房间码告知好友，等待好友入座")));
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

//更新模态底部状态提示
void UCleanSoftTissueDuoRoomWidget::SetStatusMessage(const FString& Message, bool bIsError)
{
	using namespace CleanSoftTissueDuoRoomPrivate;
	const FSlateColor Color(bIsError ? UiStyle::Vermilion : UiStyle::Green);
	if (TxtEntryStatus)
	{
		TxtEntryStatus->SetText(FText::FromString(Message));
		TxtEntryStatus->SetColorAndOpacity(Color);
	}
	if (TxtDuoRoomStatus)
	{
		TxtDuoRoomStatus->SetText(FText::FromString(Message));
		TxtDuoRoomStatus->SetColorAndOpacity(Color);
	}
}
//*******************************************************************外部刷新接口*******************************************************************//


//*******************************************************************按钮回调*******************************************************************//
//关闭双人房弹窗（后台房间与WS保持存活）
void UCleanSoftTissueDuoRoomWidget::OnClickClose()
{
	if (ACleanSoftTissueScenarioLobby* ScenarioLobby = ACleanSoftTissueScenarioLobby::GetActive(this))
	{
		ScenarioLobby->CloseDuoRoom();
	}
}

//创建4位房间码好友双人房
void UCleanSoftTissueDuoRoomWidget::OnClickCreateRoom()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		SetStatusMessage(TEXT("请求处理中，请稍候"), true);
		return;
	}
	SetStatusMessage(TEXT("正在创建 4 位房间码双人房..."));
	MatchSub->CreateDuoRoom(6, 60);
}

//校验并按输入房间码加入好友房
void UCleanSoftTissueDuoRoomWidget::OnClickJoinRoom()
{
	using namespace CleanSoftTissueDuoRoomPrivate;
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub || !InputDuoRoomCode)
	{
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		SetStatusMessage(TEXT("请求处理中，请稍候"), true);
		return;
	}
	const FString Code = InputDuoRoomCode->GetText().ToString().TrimStartAndEnd().ToUpper();
	if (Code.IsEmpty())
	{
		SetStatusMessage(TEXT("请先输入 4 位房间码"), true);
		return;
	}
	if (!IsValidRoomCodeFormat(Code))
	{
		SetStatusMessage(TEXT("房间码格式须为 4 位字母或数字"), true);
		return;
	}
	SetStatusMessage(FString::Printf(TEXT("正在加入房间 %s..."), *Code));
	MatchSub->JoinDuoRoom(Code);
}

//复制当前4位房间码至剪贴板
void UCleanSoftTissueDuoRoomWidget::OnClickCopyRoomCode()
{
	if (UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this))
	{
		const FString Code = MatchSub->GetCurrentRoom().RoomCode;
		if (!Code.IsEmpty())
		{
			FPlatformApplicationMisc::ClipboardCopy(*Code);
			SetStatusMessage(FString::Printf(TEXT("已复制房间码 %s 至剪贴板！"), *Code));
		}
	}
}

//房主正式开始双人对局
void UCleanSoftTissueDuoRoomWidget::OnClickStartDuoMatch()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		SetStatusMessage(TEXT("请求处理中，请稍候"), true);
		return;
	}
	SetStatusMessage(TEXT("正在同步双方开启双人 1v1 对局..."));
	MatchSub->StartDuoRoom();
}

//离开当前等待中的双人房间
void UCleanSoftTissueDuoRoomWidget::OnClickLeaveRoom()
{
	UCleanSoftTissueMatchSubsystem* MatchSub = UCleanSoftTissueMatchSubsystem::Get(this);
	if (!MatchSub)
	{
		return;
	}
	if (MatchSub->IsRequestInFlight())
	{
		SetStatusMessage(TEXT("请求处理中，请稍候"), true);
		return;
	}
	SetStatusMessage(TEXT("正在退出双人房间..."));
	MatchSub->LeaveDuoRoom();
}
//*******************************************************************按钮回调*******************************************************************//


//*******************************************************************子系统回调*******************************************************************//
//响应双人房成员变化与状态推进
void UCleanSoftTissueDuoRoomWidget::HandleRoomUpdated(const FCleanSoftTissueRoomInfo& RoomInfo)
{
	if (RoomInfo.Status == TEXT("in_match"))
	{
		OnClickClose();
		return;
	}
	RefreshRoomView();
	if (RoomInfo.Status == TEXT("closed"))
	{
		SetStatusMessage(TEXT("双人房间已关闭或房主已离开"));
	}
}

//响应房间请求失败提示
void UCleanSoftTissueDuoRoomWidget::HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage)
{
	RefreshRoomView();
	SetStatusMessage(FString::Printf(TEXT("%s 失败：%s"), *ActionName, *ErrorMessage), true);
}
//*******************************************************************子系统回调*******************************************************************//
