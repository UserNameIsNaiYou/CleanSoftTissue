#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/Match/CleanSoftTissueMatchTypes.h"
#include "CleanSoftTissueShopWidget.generated.h"

class UButton;
class UImage;
class UPanelWidget;
class UTextBlock;
class UVerticalBox;

//商店构筑与单机对局结算原生界面
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueShopWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	//生命周期
	virtual TSharedRef<SWidget> RebuildWidget() override; //按青岚Bento视觉规范构建商店与阵容控件树
	virtual void NativeConstruct() override; //绑定子系统事件与按钮回调并刷新界面
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override; //双人模式实时刷新倒计时与等待提示
	virtual void NativeDestruct() override; //解绑子系统事件
	//生命周期

private:

	//商店槽位控件组
	struct FShopSlotWidgets
	{
		UPanelWidget* Root = nullptr;
		UImage* Bg = nullptr;
		UImage* KindBar = nullptr;
		UImage* Icon = nullptr;
		UTextBlock* KindTier = nullptr;
		UTextBlock* Name = nullptr;
		UImage* UpgradeBadgeBg = nullptr;
		UTextBlock* UpgradeBadge = nullptr;
		UTextBlock* Desc = nullptr;
		UVerticalBox* PillModBox = nullptr;
		UTextBlock* PillPositiveMods = nullptr;
		UTextBlock* PillNegativeMods = nullptr;
		UTextBlock* PillMetaNote = nullptr;
		UButton* BtnBuy = nullptr;
		UTextBlock* TxtBuy = nullptr;
		UButton* BtnFreeze = nullptr;
		UTextBlock* TxtFreeze = nullptr;
		UTextBlock* SoldBadge = nullptr;
	};

	//开局道体三选一卡片控件组
	struct FDaoBodyChoiceCardWidgets
	{
		UPanelWidget* Root = nullptr;
		UTextBlock* Name = nullptr;
		UTextBlock* DerivedSummary = nullptr;
		UTextBlock* PenaltySummary = nullptr;
		UButton* BtnSelect = nullptr;
		UTextBlock* TxtSelect = nullptr;
	};

	//秘术槽位控件组
	struct FOccSlotWidgets
	{
		UImage* Bg = nullptr;
		UImage* Icon = nullptr;
		UTextBlock* Name = nullptr;
		UTextBlock* Desc = nullptr;
		UButton* BtnSell = nullptr;
		UTextBlock* TxtSell = nullptr;
	};

	//界面刷新
	void BuildWidgetTree(); //构建2560x1440自适应缩放画布与商店布局
	void RefreshFromSubsystem(); //读取MatchSubsystem当前快照刷新全界面
	void RefreshView(const FCleanSoftTissueMatchModel& Match, const FCleanSoftTissueBuildModel& Build); //按最新状态刷新顶栏，阵容，对手与商店货架
	void SetToast(const FString& Message, bool bIsError = false); //更新底部状态提示
	static FString FormatStars(int32 Star); //把星级转为星标文本
	static FString ResolveKindLabel(const FString& ItemKind); //把品类代码转为中文标签
	//界面刷新

	//商店操作回调
	UFUNCTION() void OnClickRoll(); //刷新商店
	UFUNCTION() void OnClickEndTurn(); //锁定阵容并开战
	UFUNCTION() void OnClickAbandon(); //放弃本局
	UFUNCTION() void OnClickRefreshSync(); //手动刷新对局同步状态
	UFUNCTION() void OnClickBackLobby(); //返回大厅
	UFUNCTION() void OnClickPlayAgain(); //结算后再开一局单机爬塔
	UFUNCTION() void OnClickSellPet(); //卖出灵宠
	UFUNCTION() void OnClickSellTrick(); //卖出主动招式
	UFUNCTION() void OnClickBuy0(); //购买槽位0
	UFUNCTION() void OnClickBuy1(); //购买槽位1
	UFUNCTION() void OnClickBuy2(); //购买槽位2
	UFUNCTION() void OnClickBuy3(); //购买槽位3
	UFUNCTION() void OnClickBuy4(); //购买槽位4
	UFUNCTION() void OnClickFreeze0(); //冻结槽位0
	UFUNCTION() void OnClickFreeze1(); //冻结槽位1
	UFUNCTION() void OnClickFreeze2(); //冻结槽位2
	UFUNCTION() void OnClickFreeze3(); //冻结槽位3
	UFUNCTION() void OnClickFreeze4(); //冻结槽位4
	UFUNCTION() void OnClickSellOcc0(); //卖出秘术0
	UFUNCTION() void OnClickSellOcc1(); //卖出秘术1
	UFUNCTION() void OnClickSellOcc2(); //卖出秘术2
	UFUNCTION() void OnClickSellOcc3(); //卖出秘术3
	UFUNCTION() void OnClickSellOcc4(); //卖出秘术4
	UFUNCTION() void OnClickSellOcc5(); //卖出秘术5
	UFUNCTION() void OnClickChoice0(); //择定候选项0
	UFUNCTION() void OnClickChoice1(); //择定候选项1
	UFUNCTION() void OnClickChoice2(); //择定候选项2
	void HandleBuySlot(int32 SlotIndex); //统一购买商店槽位
	void HandleFreezeSlot(int32 SlotIndex); //统一冻结商店槽位
	void HandleSellOccultism(int32 OccIndex); //统一卖出秘术
	void HandleChooseOption(int32 OptionIndex); //统一提交通用多选一事件
	//商店操作回调

	//子系统回调
	UFUNCTION() void HandleMatchStateUpdated(const FCleanSoftTissueMatchModel& MatchModel, const FCleanSoftTissueBuildModel& BuildModel); //响应最新对局与商店状态
	UFUNCTION() void HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage); //响应业务请求失败
	//子系统回调

	//顶栏控件
	UPROPERTY() TObjectPtr<UImage> ImgModeBadgeBg = nullptr; //玩法印章底板
	UPROPERTY() TObjectPtr<UTextBlock> TxtModeBadge = nullptr; //玩法印章文字
	UPROPERTY() TObjectPtr<UTextBlock> TxtTurnTier = nullptr; //回合与商店等级
	UPROPERTY() TObjectPtr<UTextBlock> TxtLives = nullptr; //剩余心数
	UPROPERTY() TObjectPtr<UTextBlock> TxtVictories = nullptr; //胜场进度
	UPROPERTY() TObjectPtr<UTextBlock> TxtGold = nullptr; //当前金币与免费刷新
	UPROPERTY() TObjectPtr<UTextBlock> TxtCountdown = nullptr; //双人模式实时倒计时
	UPROPERTY() TObjectPtr<UButton> BtnAbandon = nullptr; //放弃本局按钮
	UPROPERTY() TObjectPtr<UButton> BtnBackLobby = nullptr; //返回大厅按钮
	//顶栏控件

	//我方阵容控件
	UPROPERTY() TObjectPtr<UTextBlock> TxtDaoBodyBadge = nullptr; //当前已选道体标识
	UPROPERTY() TObjectPtr<UTextBlock> TxtHeroTitle = nullptr; //主角名称与丹药数
	UPROPERTY() TObjectPtr<UTextBlock> TxtHeroStats = nullptr; //主角四维与加成
	UPROPERTY() TObjectPtr<UTextBlock> TxtCoreSixStats = nullptr; //核心六维与关键属性面板
	UPROPERTY() TObjectPtr<UImage> ImgDerivedBoxBg = nullptr; //实时派生预览底板
	UPROPERTY() TObjectPtr<UTextBlock> TxtDerivedPreview = nullptr; //服务端实时派生数值预览
	UPROPERTY() TObjectPtr<UImage> ImgTempModifiersBg = nullptr; //下场临场反制提示底板
	UPROPERTY() TObjectPtr<UTextBlock> TxtTempModifiers = nullptr; //下场临场反制提示文案
	UPROPERTY() TObjectPtr<UImage> ImgPetIcon = nullptr; //灵宠头像
	UPROPERTY() TObjectPtr<UTextBlock> TxtPetName = nullptr; //灵宠名称与星级
	UPROPERTY() TObjectPtr<UTextBlock> TxtPetDesc = nullptr; //灵宠说明
	UPROPERTY() TObjectPtr<UButton> BtnSellPet = nullptr; //卖出灵宠按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtSellPet = nullptr; //卖出灵宠文案
	UPROPERTY() TObjectPtr<UImage> ImgTrickIcon = nullptr; //招式图标
	UPROPERTY() TObjectPtr<UTextBlock> TxtTrickName = nullptr; //招式名称与星级
	UPROPERTY() TObjectPtr<UTextBlock> TxtTrickDesc = nullptr; //招式说明
	UPROPERTY() TObjectPtr<UButton> BtnSellTrick = nullptr; //卖出招式按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtSellTrick = nullptr; //卖出招式文案
	UPROPERTY() TObjectPtr<UTextBlock> TxtOccHeader = nullptr; //秘术槽计数
	FOccSlotWidgets OccSlots[6]; //6格秘术槽
	//我方阵容控件

	//对手与商店控件
	UPROPERTY() TObjectPtr<UImage> ImgOppIcon = nullptr; //对手头像
	UPROPERTY() TObjectPtr<UTextBlock> TxtOppTitle = nullptr; //对手名与妖王标
	UPROPERTY() TObjectPtr<UTextBlock> TxtOppStats = nullptr; //对手四维与配置摘要
	UPROPERTY() TObjectPtr<UTextBlock> TxtShopHeader = nullptr; //商店阶数标题
	FShopSlotWidgets ShopSlots[5]; //5格商店货架
	UPROPERTY() TObjectPtr<UTextBlock> TxtToast = nullptr; //操作提示
	UPROPERTY() TObjectPtr<UButton> BtnRoll = nullptr; //刷新商店按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtRollBtn = nullptr; //刷新按钮文案
	UPROPERTY() TObjectPtr<UButton> BtnEndTurn = nullptr; //锁定开战按钮
	//对手与商店控件

	//开局道体三选一浮层
	UPROPERTY() TObjectPtr<UPanelWidget> PanelChoiceOverlay = nullptr; //通用多选一遮罩浮层（开局道体三选一）
	UPROPERTY() TObjectPtr<UTextBlock> TxtChoiceTitle = nullptr; //多选一浮层标题
	UPROPERTY() TObjectPtr<UTextBlock> TxtChoiceSubtitle = nullptr; //多选一浮层副标题
	FDaoBodyChoiceCardWidgets ChoiceCards[3]; //3张候选道体卡
	//开局道体三选一浮层

	//终局结算遮罩
	UPROPERTY() TObjectPtr<UPanelWidget> PanelWaitingOverlay = nullptr; //双人模式等待对手同步遮罩
	UPROPERTY() TObjectPtr<UTextBlock> TxtWaitingTitle = nullptr; //等待遮罩标题
	UPROPERTY() TObjectPtr<UTextBlock> TxtWaitingDetail = nullptr; //等待遮罩明细与倒计时
	UPROPERTY() TObjectPtr<UButton> BtnWaitingRefresh = nullptr; //手动刷新同步按钮
	UPROPERTY() TObjectPtr<UButton> BtnWaitingAbandon = nullptr; //等待中认输退出按钮
	UPROPERTY() TObjectPtr<UPanelWidget> PanelSettlement = nullptr; //终局结算层
	UPROPERTY() TObjectPtr<UImage> ImgSettleBadgeBg = nullptr; //结算印章底板
	UPROPERTY() TObjectPtr<UTextBlock> TxtSettleBadge = nullptr; //印章文字
	UPROPERTY() TObjectPtr<UTextBlock> TxtSettleTitle = nullptr; //结算大标题
	UPROPERTY() TObjectPtr<UTextBlock> TxtSettleDetail = nullptr; //结算明细
	UPROPERTY() TObjectPtr<UButton> BtnPlayAgain = nullptr; //再来一局按钮
	UPROPERTY() TObjectPtr<UButton> BtnSettleBackLobby = nullptr; //结算返回大厅按钮
	//终局结算遮罩

	//运行时缓存
	TArray<FString> CachedOccTags; //当前6格秘术对应的配置标签
	FString CachedChoiceId; //当前待确认多选一事件编号
	TArray<FString> CachedChoiceOptionTags; //当前3张候选卡对应的选项标签
	bool bButtonsBound = false; //防重绑定标记
	//运行时缓存
};
