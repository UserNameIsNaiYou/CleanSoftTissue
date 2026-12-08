#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/Match/CleanSoftTissueMatchTypes.h"
#include "CleanSoftTissueDuoRoomWidget.generated.h"

class UButton;
class UEditableTextBox;
class UPanelWidget;
class UTextBlock;

//独立双人好友1v1论剑房模态界面：承接建房、输码入座与等待室视图
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueDuoRoomWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	//外部刷新接口
	void RefreshRoomView(); //按当前双人房状态刷新建房进房与等待室视图
	void SetStatusMessage(const FString& Message, bool bIsError = false); //更新模态底部状态提示
	//外部刷新接口

protected:

	//生命周期
	virtual TSharedRef<SWidget> RebuildWidget() override; //构建双人房模态控件树
	virtual void NativeConstruct() override; //绑定按钮回调与房间委托
	virtual void NativeDestruct() override; //解绑全部委托与按钮回调
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override; //响应Esc键关闭弹窗
	//生命周期

private:

	//界面构建
	void BuildWidgetTree(); //构建2560x1440遮罩与1440x880双人房卡片
	//界面构建

	//按钮回调
	UFUNCTION() void OnClickClose(); //关闭双人房弹窗（后台房间与WS保持存活）
	UFUNCTION() void OnClickCreateRoom(); //创建4位房间码好友双人房
	UFUNCTION() void OnClickJoinRoom(); //校验并按输入房间码加入好友房
	UFUNCTION() void OnClickCopyRoomCode(); //复制当前4位房间码至剪贴板
	UFUNCTION() void OnClickStartDuoMatch(); //房主正式开始双人对局
	UFUNCTION() void OnClickLeaveRoom(); //离开当前等待中的双人房间
	//按钮回调

	//子系统回调
	UFUNCTION() void HandleRoomUpdated(const FCleanSoftTissueRoomInfo& RoomInfo); //响应双人房成员变化与状态推进
	UFUNCTION() void HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage); //响应房间请求失败提示
	//子系统回调

	//控件引用
	UPROPERTY() TObjectPtr<UButton> BtnScrimDismiss = nullptr; //遮罩防穿透按钮
	UPROPERTY() TObjectPtr<UButton> BtnClose = nullptr; //右上关闭按钮
	UPROPERTY() TObjectPtr<UPanelWidget> PanelDuoEntry = nullptr; //建房与输码进房视图
	UPROPERTY() TObjectPtr<UPanelWidget> PanelDuoWaiting = nullptr; //等待室视图
	UPROPERTY() TObjectPtr<UEditableTextBox> InputDuoRoomCode = nullptr; //4位房间码输入框
	UPROPERTY() TObjectPtr<UTextBlock> TxtEntryStatus = nullptr; //建房进房页本地提示文本
	UPROPERTY() TObjectPtr<UTextBlock> TxtDuoRoomCode = nullptr; //等待室大号房间码文本
	UPROPERTY() TObjectPtr<UTextBlock> TxtDuoHostName = nullptr; //房主席位昵称
	UPROPERTY() TObjectPtr<UTextBlock> TxtDuoGuestName = nullptr; //客方席位昵称
	UPROPERTY() TObjectPtr<UTextBlock> TxtDuoRoomStatus = nullptr; //等待室状态提示
	UPROPERTY() TObjectPtr<UButton> BtnCreateDuoRoom = nullptr; //创建房间按钮
	UPROPERTY() TObjectPtr<UButton> BtnJoinDuoRoom = nullptr; //加入房间按钮
	UPROPERTY() TObjectPtr<UButton> BtnCopyDuoRoomCode = nullptr; //复制房码按钮
	UPROPERTY() TObjectPtr<UButton> BtnStartDuoMatch = nullptr; //开始双人对决按钮
	UPROPERTY() TObjectPtr<UButton> BtnLeaveDuoRoom = nullptr; //离开房间按钮
	//控件引用
};
