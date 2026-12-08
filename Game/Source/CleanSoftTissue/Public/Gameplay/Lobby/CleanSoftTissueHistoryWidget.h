#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/Match/CleanSoftTissueMatchTypes.h"
#include "CleanSoftTissueHistoryWidget.generated.h"

class UButton;
class UImage;
class UPanelWidget;
class UTextBlock;

//独立战绩统计与历史战报分页回放模态界面
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueHistoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	//外部刷新接口
	void ResetSelectionAndRefresh(bool bFetchFromServer); //重置选中与页码，按需向服务端拉取战报
	void RefreshHistoryView(); //按当前缓存刷新统计横幅与左右双栏列表
	//外部刷新接口

protected:

	//生命周期
	virtual TSharedRef<SWidget> RebuildWidget() override; //构建战报历史双栏模态控件树
	virtual void NativeConstruct() override; //绑定按钮回调与历史更新委托
	virtual void NativeDestruct() override; //解绑全部委托与按钮回调
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override; //响应Esc键关闭弹窗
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

	//界面构建与刷新
	void BuildWidgetTree(); //构建2560x1440遮罩与2133x1184双栏弹窗
	void RefreshStatsBanner(); //刷新顶部随机匹配战绩统计横幅
	void HandleSelectHistoryMatch(int32 RowIndex); //选中指定历史对局并展开其战报列表
	void HandleReplayHistoryBattle(int32 RowIndex); //按当前页下标发起历史战报重播
	//界面构建与刷新

	//按钮回调
	UFUNCTION() void OnClickClose(); //关闭历史战报弹窗
	UFUNCTION() void OnClickRefresh(); //主动向服务端刷新历史战报
	UFUNCTION() void OnClickPrevPage(); //右侧战报翻上一页
	UFUNCTION() void OnClickNextPage(); //右侧战报翻下一页
	UFUNCTION() void OnClickSelectMatch0(); //选中历史对局0
	UFUNCTION() void OnClickSelectMatch1(); //选中历史对局1
	UFUNCTION() void OnClickSelectMatch2(); //选中历史对局2
	UFUNCTION() void OnClickSelectMatch3(); //选中历史对局3
	UFUNCTION() void OnClickSelectMatch4(); //选中历史对局4
	UFUNCTION() void OnClickSelectMatch5(); //选中历史对局5
	UFUNCTION() void OnClickReplayBattle0(); //重播当前页战报0
	UFUNCTION() void OnClickReplayBattle1(); //重播当前页战报1
	UFUNCTION() void OnClickReplayBattle2(); //重播当前页战报2
	UFUNCTION() void OnClickReplayBattle3(); //重播当前页战报3
	UFUNCTION() void OnClickReplayBattle4(); //重播当前页战报4
	UFUNCTION() void OnClickReplayBattle5(); //重播当前页战报5
	UFUNCTION() void OnClickReplayBattle6(); //重播当前页战报6
	UFUNCTION() void OnClickReplayBattle7(); //重播当前页战报7
	//按钮回调

	//子系统回调
	UFUNCTION() void HandleMatchHistoryUpdated(const FCleanSoftTissuePlayerStats& Stats, const TArray<FCleanSoftTissueMatchHistoryItem>& HistoryMatches); //响应服务端历史与统计刷新
	UFUNCTION() void HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage); //拉取失败时提示状态
	//子系统回调

	//控件引用
	UPROPERTY() TObjectPtr<UButton> BtnScrimDismiss = nullptr; //遮罩防穿透按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtHistoryStatsBanner = nullptr; //顶部随机匹配战绩统计横幅
	UPROPERTY() TObjectPtr<UTextBlock> TxtHistoryEmpty = nullptr; //空历史占位文案
	UPROPERTY() TObjectPtr<UTextBlock> TxtHistoryBattlesHeader = nullptr; //右侧战报列表标题
	UPROPERTY() TObjectPtr<UTextBlock> TxtHistoryPageInfo = nullptr; //右侧战报页码文本
	UPROPERTY() TObjectPtr<UButton> BtnRefreshHistory = nullptr; //刷新战报按钮
	UPROPERTY() TObjectPtr<UButton> BtnCloseHistory = nullptr; //关闭弹窗按钮
	UPROPERTY() TObjectPtr<UButton> BtnHistoryPrevPage = nullptr; //上一页按钮
	UPROPERTY() TObjectPtr<UButton> BtnHistoryNextPage = nullptr; //下一页按钮
	FHistoryMatchRowWidgets HistoryMatchRows[6]; //左侧最多6条近期对局
	FHistoryBattleRowWidgets HistoryBattleRows[8]; //右侧每页8条战报记录
	//控件引用

	//运行时状态
	TArray<FString> DisplayedBattleIds; //当前页战报编号列表
	int32 SelectedHistoryMatchIndex = 0; //当前选中的历史对局下标
	int32 HistoryBattlePage = 0; //当前右侧战报页码
	//运行时状态
};
