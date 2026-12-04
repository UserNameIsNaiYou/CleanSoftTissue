#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/Match/CleanSoftTissueMatchTypes.h"
#include "CleanSoftTissueLobbyWidget.generated.h"

class UButton;
class UEditableTextBox;
class UPanelWidget;
class UTextBlock;

//轻联网主大厅原生界面：展示游客鉴权，未完成对局恢复与四大玩法入口
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueLobbyWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	//生命周期
	virtual TSharedRef<SWidget> RebuildWidget() override; //按宋院宣卷视觉规范构建大厅控件树
	virtual void NativeConstruct() override; //绑定子系统事件与按钮回调并刷新显示
	virtual void NativeDestruct() override; //解绑子系统事件
	//生命周期

private:

	//界面刷新
	void BuildWidgetTree(); //构建1920x1080自适应缩放画布与全部控件
	void RefreshView(); //按当前登录态与活跃对局刷新界面显示
	void SetToastMessage(const FString& Message, bool bIsError = false); //更新底部状态提示
	//界面刷新

	//按钮回调
	UFUNCTION() void OnClickRename(); //提交昵称修改
	UFUNCTION() void OnClickReconnect(); //重新执行游客登录
	UFUNCTION() void OnClickResumeMatch(); //继续未完成对局
	UFUNCTION() void OnClickAbandonActive(); //放弃未完成旧局
	UFUNCTION() void OnClickStartSolo(); //开启单机游玩爬塔
	UFUNCTION() void OnClickRandomMatch(); //随机匹配占位提示（M3开放）
	UFUNCTION() void OnClickDuoMatch(); //双人对战占位提示（M4开放）
	UFUNCTION() void OnClickBattleTest(); //进入演武测试配装台
	//按钮回调

	//子系统回调
	UFUNCTION() void HandleAuthUpdated(bool bSuccess, const FString& ErrorMessage); //响应登录与改名结果
	UFUNCTION() void HandleMatchStateUpdated(const FCleanSoftTissueMatchModel& MatchModel, const FCleanSoftTissueBuildModel& BuildModel); //开局或恢复成功后切入Scenario.Match
	UFUNCTION() void HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage); //提示请求失败原因
	//子系统回调

	//控件引用
	UPROPERTY() TObjectPtr<UTextBlock> TxtServerStatus = nullptr; //服务端连接状态
	UPROPERTY() TObjectPtr<UTextBlock> TxtUserId = nullptr; //玩家编号
	UPROPERTY() TObjectPtr<UEditableTextBox> InputDisplayName = nullptr; //昵称输入框
	UPROPERTY() TObjectPtr<UButton> BtnRename = nullptr; //改名按钮
	UPROPERTY() TObjectPtr<UButton> BtnReconnect = nullptr; //重连按钮
	UPROPERTY() TObjectPtr<UPanelWidget> PanelResumeBanner = nullptr; //未完成对局恢复横幅
	UPROPERTY() TObjectPtr<UTextBlock> TxtResumeInfo = nullptr; //恢复横幅文案
	UPROPERTY() TObjectPtr<UButton> BtnResumeMatch = nullptr; //继续对局按钮
	UPROPERTY() TObjectPtr<UButton> BtnAbandonActive = nullptr; //放弃旧局按钮
	UPROPERTY() TObjectPtr<UButton> BtnStartSolo = nullptr; //单机游玩按钮
	UPROPERTY() TObjectPtr<UButton> BtnRandomMatch = nullptr; //随机匹配按钮
	UPROPERTY() TObjectPtr<UButton> BtnDuoMatch = nullptr; //双人对战按钮
	UPROPERTY() TObjectPtr<UButton> BtnBattleTest = nullptr; //演武测试按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtToast = nullptr; //底部提示文本
	//控件引用

	//运行时状态
	bool bButtonsBound = false; //防止重复绑定按钮委托
	bool bPendingAbandonForNewSolo = false; //点击放弃旧局后的状态标记
	//运行时状态
};

//演武测试页右上角轻浮返回大厅按钮
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueReturnLobbyOverlay : public UUserWidget
{
	GENERATED_BODY()

protected:

	//生命周期
	virtual TSharedRef<SWidget> RebuildWidget() override; //构建右上角返回大厅按钮
	virtual void NativeConstruct() override; //绑定点击切回Scenario.Lobby
	//生命周期

private:

	//交互回调
	UFUNCTION() void OnClickReturnLobby(); //切换回主大厅玩法
	//交互回调

	//控件引用
	UPROPERTY() TObjectPtr<UButton> BtnReturnLobby = nullptr; //返回大厅按钮
	bool bBound = false; //防重绑定标记
	//控件引用
};
