#include "Base/Support/UI/CleanSoftTissueReturnLobbyOverlay.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioSubsystem.h"
#include "Base/Support/UI/CleanSoftTissueUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "GameplayTagContainer.h"
#include "Styling/SlateTypes.h"

//*******************************************************************生命周期*******************************************************************//
//构建右上角返回玩法按钮
TSharedRef<SWidget> UCleanSoftTissueReturnLobbyOverlay::RebuildWidget()
{
	namespace UiStyle = CleanSoftTissueUIStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Root;

		BtnReturnModeHub = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle ButtonStyle = BtnReturnModeHub->GetStyle();
		ButtonStyle.Normal = UiStyle::MakePillBrush(UiStyle::Card, 44.0f, UiStyle::Green, UiStyle::EmphasisWidth);
		ButtonStyle.Hovered = UiStyle::MakePillBrush(UiStyle::GreenLight, 44.0f, UiStyle::Green, UiStyle::EmphasisWidth);
		ButtonStyle.Pressed = UiStyle::MakePillBrush(UiStyle::GreenLine, 44.0f, UiStyle::Green, UiStyle::EmphasisWidth);
		ButtonStyle.NormalPadding = FMargin(0.0f);
		ButtonStyle.PressedPadding = FMargin(0.0f);
		BtnReturnModeHub->SetStyle(ButtonStyle);

		UTextBlock* Txt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Txt->SetText(FText::FromString(TEXT("← 返回玩法")));
		FSlateFontInfo FontInfo = Txt->GetFont();
		FontInfo.Size = UiStyle::FontSizeBody;
		Txt->SetFont(FontInfo);
		Txt->SetColorAndOpacity(FSlateColor(UiStyle::Green));
		Txt->SetJustification(ETextJustify::Center);
		Txt->SetVisibility(ESlateVisibility::HitTestInvisible);
		BtnReturnModeHub->AddChild(Txt);
		if (UButtonSlot* BtnSlot = Cast<UButtonSlot>(Txt->Slot))
		{
			BtnSlot->SetHorizontalAlignment(HAlign_Center);
			BtnSlot->SetVerticalAlignment(VAlign_Center);
		}

		if (UCanvasPanelSlot* ReturnSlot = Root->AddChildToCanvas(BtnReturnModeHub))
		{
			ReturnSlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
			ReturnSlot->SetAlignment(FVector2D(1.0f, 0.0f));
			ReturnSlot->SetPosition(FVector2D(-54.0f, 24.0f));
			ReturnSlot->SetSize(FVector2D(168.0f, 44.0f));
			ReturnSlot->SetZOrder(50);
		}
	}
	return Super::RebuildWidget();
}

//绑定点击切回Scenario.Lobby
void UCleanSoftTissueReturnLobbyOverlay::NativeConstruct()
{
	Super::NativeConstruct();
	if (BtnReturnModeHub)
	{
		BtnReturnModeHub->OnClicked.RemoveAll(this);
		BtnReturnModeHub->OnClicked.AddDynamic(this, &UCleanSoftTissueReturnLobbyOverlay::OnClickReturnModeHub);
	}
}

//解绑按钮回调
void UCleanSoftTissueReturnLobbyOverlay::NativeDestruct()
{
	if (BtnReturnModeHub)
	{
		BtnReturnModeHub->OnClicked.RemoveAll(this);
	}
	Super::NativeDestruct();
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************交互回调*******************************************************************//
//切换回大厅玩法选择界面
void UCleanSoftTissueReturnLobbyOverlay::OnClickReturnModeHub()
{
	if (UCleanSoftTissueScenarioSubsystem* ScenarioSub = UCleanSoftTissueScenarioSubsystem::GetScenarioSubsystem(this))
	{
		FString SwitchError;
		if (!ScenarioSub->SwitchScenario(FGameplayTag::RequestGameplayTag(FName(TEXT("Scenario.Lobby")), false), SwitchError))
		{
			print(UI, Warning, TEXT("UCleanSoftTissueReturnLobbyOverlay::OnClickReturnModeHub switch failed err=%s"), *SwitchError);
		}
	}
}
//*******************************************************************交互回调*******************************************************************//
