#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/Match/CleanSoftTissueMatchTypes.h"
#include "CleanSoftTissueModeHubWidget.generated.h"

class UButton;
class UEditableTextBox;
class UPanelWidget;
class UTextBlock;

//独立玩法选择界面：承接四大玩法一键直达入口、账号联机状态、断线续局横幅与双人/战报入口
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueModeHubWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	//外部刷新接口
	void RefreshView(); //按当前登录态与活跃对局刷新界面显示
	void SetToastMessage(const FString& Message, bool bIsError = false); //更新底部状态提示条
	//外部刷新接口

protected:

	//生命周期
	virtual TSharedRef<SWidget> RebuildWidget() override; //按青岚Bento规范构建玩法选择控件树
	virtual void NativeConstruct() override; //绑定按钮回调与子系统委托
	virtual void NativeDestruct() override; //解绑全部子系统委托与按钮回调
	//生命周期

private:

	//界面构建与门禁
	void BuildWidgetTree(); //构建2560x1440自适应缩放画布与全部控件
	bool PassModeEntryGate(bool bIsDuoMode); //校验联机登录与未完成旧局门禁并输出提示
	//界面构建与门禁

	//按钮回调
	UFUNCTION() void OnClickReturnTitle(); //返回纯标题大厅
	UFUNCTION() void OnClickRename(); //提交道号修改
	UFUNCTION() void OnClickOpenHistory(); //打开独立战报历史界面
	UFUNCTION() void OnClickReconnect(); //手动触发重连与游客登录
	UFUNCTION() void OnClickResumeMatch(); //继续未完成对局
	UFUNCTION() void OnClickAbandonActive(); //通过大厅场景协调放弃未完成旧局
	UFUNCTION() void OnClickStartSolo(); //一键开启单机爬塔对局
	UFUNCTION() void OnClickStartRandomMatch(); //一键开启随机匹配对局
	UFUNCTION() void OnClickEnterDuoRoom(); //打开独立双人好友房间界面
	UFUNCTION() void OnClickEnterBattleTest(); //离线直达演武测试沙盒
	//按钮回调

	//子系统回调
	UFUNCTION() void HandleAuthUpdated(bool bSuccess, const FString& ErrorMessage); //响应登录与改名结果
	UFUNCTION() void HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage); //提示请求失败原因
	UFUNCTION() void HandleRoomUpdated(const FCleanSoftTissueRoomInfo& RoomInfo); //响应双人房状态变更提示
	UFUNCTION() void HandleWebSocketStateChanged(bool bConnected); //刷新顶栏WebSocket连接指示
	//子系统回调

	//顶栏控件
	UPROPERTY() TObjectPtr<UButton> BtnReturnTitle = nullptr; //返回标题按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtServerStatus = nullptr; //服务端连接状态
	UPROPERTY() TObjectPtr<UTextBlock> TxtUserId = nullptr; //道号与玩家编号
	UPROPERTY() TObjectPtr<UEditableTextBox> InputDisplayName = nullptr; //道号输入框
	UPROPERTY() TObjectPtr<UButton> BtnRename = nullptr; //改名按钮
	UPROPERTY() TObjectPtr<UButton> BtnOpenHistory = nullptr; //战报历史入口按钮
	UPROPERTY() TObjectPtr<UButton> BtnReconnect = nullptr; //重连登录按钮
	//顶栏控件

	//续局横幅控件
	UPROPERTY() TObjectPtr<UPanelWidget> PanelResumeBanner = nullptr; //未完成对局恢复横幅
	UPROPERTY() TObjectPtr<UTextBlock> TxtResumeInfo = nullptr; //恢复横幅提示文本
	UPROPERTY() TObjectPtr<UButton> BtnResumeMatch = nullptr; //继续对局按钮
	UPROPERTY() TObjectPtr<UButton> BtnAbandonActive = nullptr; //放弃旧局按钮
	//续局横幅控件

	//玩法直达与底栏控件
	UPROPERTY() TObjectPtr<UButton> BtnStartSolo = nullptr; //单机游玩直达按钮
	UPROPERTY() TObjectPtr<UButton> BtnStartRandomMatch = nullptr; //随机匹配直达按钮
	UPROPERTY() TObjectPtr<UButton> BtnEnterDuoRoom = nullptr; //双人对战直达按钮
	UPROPERTY() TObjectPtr<UButton> BtnEnterBattleTest = nullptr; //演武测试直达按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtToast = nullptr; //底部状态提示文本
	//玩法直达与底栏控件
};
