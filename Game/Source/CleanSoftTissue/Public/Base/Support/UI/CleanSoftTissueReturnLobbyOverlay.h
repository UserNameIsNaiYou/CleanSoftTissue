#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CleanSoftTissueReturnLobbyOverlay.generated.h"

class UButton;

//演武测试页右上角轻浮返回玩法按钮
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueReturnLobbyOverlay : public UUserWidget
{
	GENERATED_BODY()

protected:

	//生命周期
	virtual TSharedRef<SWidget> RebuildWidget() override; //构建右上角返回玩法按钮
	virtual void NativeConstruct() override; //绑定点击切回Scenario.Lobby
	virtual void NativeDestruct() override; //解绑按钮回调
	//生命周期

private:

	//交互回调
	UFUNCTION() void OnClickReturnModeHub(); //切换回大厅玩法选择界面
	//交互回调

	//控件引用
	UPROPERTY() TObjectPtr<UButton> BtnReturnModeHub = nullptr; //返回玩法按钮
	//控件引用
};
