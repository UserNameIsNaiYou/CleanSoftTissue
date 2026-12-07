#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/Match/CleanSoftTissueMatchTypes.h"
#include "CleanSoftTissueLobbyWidget.generated.h"

class UButton;
class UEditableTextBox;
class UImage;
class UPanelWidget;
class UTextBlock;

//轻联网主大厅原生界面：展示游客鉴权，未完成对局恢复，战绩历史回放与四大玩法入口
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueLobbyWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	//生命周期
	virtual TSharedRef<SWidget> RebuildWidget() override; //按青岚Bento视觉规范构建大厅控件树
	virtual void NativeConstruct() override; //绑定子系统事件与按钮回调并刷新显示
	virtual void NativeDestruct() override; //解绑子系统事件
	//生命周期

private:

	//历史对局单行控件组
	struct FHistoryMatchRowWidgets
	{
		UPanelWidget* Root = nullptr;
		UImage* Bg = nullptr;
		UTextBlock* Title = nullptr;
		UTextBlock* Detail = nullptr;
		UButton* BtnSelect = nullptr;
	};

	//历史战报单行控件组
	struct FHistoryBattleRowWidgets
	{
		UPanelWidget* Root = nullptr;
		UImage* Bg = nullptr;
		UTextBlock* Title = nullptr;
		UTextBlock* Detail = nullptr;
		UButton* BtnReplay = nullptr;
	};

	//界面刷新
	void BuildWidgetTree(); //构建2560x1440自适应缩放画布与全部控件
	void RefreshView(); //按当前登录态与活跃对局刷新界面显示
	void RefreshStatsDisplay(); //刷新顶栏与历史弹窗中的战绩统计
	void RefreshHistoryModal(); //按当前历史对局缓存刷新弹窗内容
	void RefreshDuoRoomModal(); //按当前双人房状态刷新建房进房与等待视图
	void SetToastMessage(const FString& Message, bool bIsError = false); //更新底部状态提示
	//界面刷新

	//界面导航
	void ShowMainMenu(); //切回大厅主菜单屏
	void ShowModeSelect(int32 ModeIndex); //切到模式选择屏并定位指定模式
	void RefreshModeSelectCards(); //按当前定位模式刷新三张模式详情卡底板
	bool PassModeEntryGate(bool bIsDuoMode); //校验登录与未完成对局并给出提示
	//界面导航

	//按钮回调
	UFUNCTION() void OnClickRename(); //提交昵称修改
	UFUNCTION() void OnClickReconnect(); //重新执行游客登录
	UFUNCTION() void OnClickOpenHistory(); //打开战绩与历史战报弹窗
	UFUNCTION() void OnClickCloseHistory(); //关闭历史战报弹窗
	UFUNCTION() void OnClickRefreshHistory(); //刷新历史战报与战绩统计
	UFUNCTION() void OnClickHistoryPrevPage(); //历史战报翻上一页
	UFUNCTION() void OnClickHistoryNextPage(); //历史战报翻下一页
	UFUNCTION() void OnClickResumeMatch(); //继续未完成对局
	UFUNCTION() void OnClickAbandonActive(); //放弃未完成旧局
	UFUNCTION() void OnClickStartSolo(); //通过门禁后切到模式选择屏单机卡
	UFUNCTION() void OnClickRandomMatch(); //通过门禁后切到模式选择屏随机匹配卡
	UFUNCTION() void OnClickDuoMatch(); //通过门禁后切到模式选择屏双人对战卡
	UFUNCTION() void OnClickConfirmSoloMode(); //模式选择屏开启单机游玩爬塔
	UFUNCTION() void OnClickConfirmMatchMode(); //模式选择屏开启随机匹配
	UFUNCTION() void OnClickConfirmDuoMode(); //模式选择屏打开双人对战好友房间弹窗
	UFUNCTION() void OnClickReturnMainMenu(); //模式选择屏返回大厅主菜单
	UFUNCTION() void OnClickCloseDuoModal(); //关闭双人房间弹窗
	UFUNCTION() void OnClickCreateDuoRoom(); //创建4位房间码好友双人房
	UFUNCTION() void OnClickJoinDuoRoom(); //按输入房间码加入好友双人房
	UFUNCTION() void OnClickCopyDuoRoomCode(); //复制当前4位房间码至剪贴板
	UFUNCTION() void OnClickStartDuoMatch(); //由房主正式开始双人对局
	UFUNCTION() void OnClickLeaveDuoRoom(); //退出当前等待中的双人房间
	UFUNCTION() void OnClickBattleTest(); //进入演武测试配装台
	UFUNCTION() void OnClickSelectHistoryMatch0(); //选中历史对局0
	UFUNCTION() void OnClickSelectHistoryMatch1(); //选中历史对局1
	UFUNCTION() void OnClickSelectHistoryMatch2(); //选中历史对局2
	UFUNCTION() void OnClickSelectHistoryMatch3(); //选中历史对局3
	UFUNCTION() void OnClickSelectHistoryMatch4(); //选中历史对局4
	UFUNCTION() void OnClickSelectHistoryMatch5(); //选中历史对局5
	UFUNCTION() void OnClickReplayHistoryBattle0(); //重播当前页战报0
	UFUNCTION() void OnClickReplayHistoryBattle1(); //重播当前页战报1
	UFUNCTION() void OnClickReplayHistoryBattle2(); //重播当前页战报2
	UFUNCTION() void OnClickReplayHistoryBattle3(); //重播当前页战报3
	UFUNCTION() void OnClickReplayHistoryBattle4(); //重播当前页战报4
	UFUNCTION() void OnClickReplayHistoryBattle5(); //重播当前页战报5
	UFUNCTION() void OnClickReplayHistoryBattle6(); //重播当前页战报6
	UFUNCTION() void OnClickReplayHistoryBattle7(); //重播当前页战报7
	void HandleSelectHistoryMatch(int32 RowIndex); //选中指定历史对局并展开其战报列表
	void HandleReplayHistoryBattle(int32 RowIndex); //按当前页下标发起历史战报重播
	//按钮回调

	//子系统回调
	UFUNCTION() void HandleAuthUpdated(bool bSuccess, const FString& ErrorMessage); //响应登录与改名结果
	UFUNCTION() void HandleMatchStateUpdated(const FCleanSoftTissueMatchModel& MatchModel, const FCleanSoftTissueBuildModel& BuildModel); //开局或恢复成功后切入Scenario.Match
	UFUNCTION() void HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage); //提示请求失败原因
	UFUNCTION() void HandleMatchHistoryUpdated(const FCleanSoftTissuePlayerStats& Stats, const TArray<FCleanSoftTissueMatchHistoryItem>& HistoryMatches); //刷新历史对局与战绩统计
	UFUNCTION() void HandleRoomUpdated(const FCleanSoftTissueRoomInfo& RoomInfo); //响应双人房成员变化与开局通知
	UFUNCTION() void HandleWebSocketStateChanged(bool bConnected); //刷新顶栏WebSocket连接指示
	//子系统回调

	//控件引用
	UPROPERTY() TObjectPtr<UPanelWidget> PanelMainMenu = nullptr; //大厅主菜单屏
	UPROPERTY() TObjectPtr<UTextBlock> TxtServerStatus = nullptr; //服务端连接状态
	UPROPERTY() TObjectPtr<UTextBlock> TxtUserId = nullptr; //玩家编号
	UPROPERTY() TObjectPtr<UTextBlock> TxtPlayerStats = nullptr; //顶栏随机匹配战绩摘要
	UPROPERTY() TObjectPtr<UEditableTextBox> InputDisplayName = nullptr; //昵称输入框
	UPROPERTY() TObjectPtr<UButton> BtnRename = nullptr; //改名按钮
	UPROPERTY() TObjectPtr<UButton> BtnOpenHistory = nullptr; //战报历史入口按钮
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

	//历史战报弹窗控件
	UPROPERTY() TObjectPtr<UPanelWidget> PanelHistoryModal = nullptr; //历史战报模态层
	UPROPERTY() TObjectPtr<UTextBlock> TxtHistoryStatsBanner = nullptr; //弹窗顶部统计横幅
	UPROPERTY() TObjectPtr<UTextBlock> TxtHistoryEmpty = nullptr; //空历史占位文案
	UPROPERTY() TObjectPtr<UTextBlock> TxtHistoryBattlesHeader = nullptr; //右侧战报列表标题
	UPROPERTY() TObjectPtr<UTextBlock> TxtHistoryPageInfo = nullptr; //右侧战报翻页文案
	UPROPERTY() TObjectPtr<UButton> BtnRefreshHistory = nullptr; //刷新历史按钮
	UPROPERTY() TObjectPtr<UButton> BtnCloseHistory = nullptr; //关闭历史弹窗按钮
	UPROPERTY() TObjectPtr<UButton> BtnHistoryPrevPage = nullptr; //战报上一页按钮
	UPROPERTY() TObjectPtr<UButton> BtnHistoryNextPage = nullptr; //战报下一页按钮
	FHistoryMatchRowWidgets HistoryMatchRows[6]; //左侧最多6条近期对局
	FHistoryBattleRowWidgets HistoryBattleRows[8]; //右侧每页8条战报记录
	//历史战报弹窗控件

	//双人房间弹窗控件
	UPROPERTY() TObjectPtr<UPanelWidget> PanelDuoRoomModal = nullptr; //双人好友房间模态层
	UPROPERTY() TObjectPtr<UPanelWidget> PanelDuoEntry = nullptr; //建房与输码进房视图
	UPROPERTY() TObjectPtr<UPanelWidget> PanelDuoWaiting = nullptr; //房间等待视图
	UPROPERTY() TObjectPtr<UEditableTextBox> InputDuoRoomCode = nullptr; //4位房间码输入框
	UPROPERTY() TObjectPtr<UTextBlock> TxtDuoRoomCode = nullptr; //等待室大号房间码文本
	UPROPERTY() TObjectPtr<UTextBlock> TxtDuoHostName = nullptr; //房主席位昵称
	UPROPERTY() TObjectPtr<UTextBlock> TxtDuoGuestName = nullptr; //客方席位昵称
	UPROPERTY() TObjectPtr<UTextBlock> TxtDuoRoomStatus = nullptr; //房间状态提示
	UPROPERTY() TObjectPtr<UButton> BtnCloseDuoModal = nullptr; //关闭双人房弹窗按钮
	UPROPERTY() TObjectPtr<UButton> BtnCreateDuoRoom = nullptr; //创建双人房按钮
	UPROPERTY() TObjectPtr<UButton> BtnJoinDuoRoom = nullptr; //加入双人房按钮
	UPROPERTY() TObjectPtr<UButton> BtnCopyDuoRoomCode = nullptr; //复制房间码按钮
	UPROPERTY() TObjectPtr<UButton> BtnStartDuoMatch = nullptr; //房主开始对局按钮
	UPROPERTY() TObjectPtr<UButton> BtnLeaveDuoRoom = nullptr; //离开双人房按钮
	//双人房间弹窗控件

	//模式选择界面控件
	UPROPERTY() TObjectPtr<UPanelWidget> PanelModeSelect = nullptr; //模式选择屏
	UPROPERTY() TObjectPtr<UImage> ImgModeCardSolo = nullptr; //单机游玩模式详情卡底板
	UPROPERTY() TObjectPtr<UImage> ImgModeCardMatch = nullptr; //随机匹配模式详情卡底板
	UPROPERTY() TObjectPtr<UImage> ImgModeCardDuo = nullptr; //双人对战模式详情卡底板
	UPROPERTY() TObjectPtr<UButton> BtnConfirmSoloMode = nullptr; //开始单机游玩按钮
	UPROPERTY() TObjectPtr<UButton> BtnConfirmMatchMode = nullptr; //开始随机匹配按钮
	UPROPERTY() TObjectPtr<UButton> BtnConfirmDuoMode = nullptr; //进入双人房间按钮
	UPROPERTY() TObjectPtr<UButton> BtnReturnMainMenu = nullptr; //返回主菜单按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtModeToast = nullptr; //模式选择屏状态提示文本
	//模式选择界面控件

	//运行时状态
	TArray<FString> DisplayedBattleIds; //当前右侧页展示的战报编号映射
	int32 SelectedHistoryMatchIndex = 0; //当前选中的历史对局下标
	int32 HistoryBattlePage = 0; //当前右侧战报页码
	int32 FocusedModeIndex = 0; //模式选择屏当前定位的模式下标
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
