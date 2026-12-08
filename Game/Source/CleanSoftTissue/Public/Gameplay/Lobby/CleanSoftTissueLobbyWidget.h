#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/Lobby/CleanSoftTissueLobbySettingsHelper.h"
#include "CleanSoftTissueLobbyWidget.generated.h"

class UButton;
class UImage;
class UPanelWidget;
class UScrollBox;
class UTextBlock;
class UCleanSoftTissueLobbyWidget;

//公告列表按钮索引转发代理（弱引用宿主避免悬空回调）
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueLobbyIndexButtonProxy : public UObject
{
	GENERATED_BODY()

public:

	//初始化与回调
	void Initialize(UCleanSoftTissueLobbyWidget* InOwner, int32 InIndex); //绑定宿主与条目下标
	UFUNCTION() void HandleClicked(); //转发按钮点击至宿主指定下标
	//初始化与回调

private:

	//代理状态
	TWeakObjectPtr<UCleanSoftTissueLobbyWidget> OwnerWidget; //宿主大厅界面弱引用
	int32 ItemIndex = 0; //对应公告条目下标
	//代理状态
};

//纯标题大厅原生界面：仅承载品牌Logo、开始游戏、设置、公告、关于、退出游戏与版本角标及四大轻量弹窗
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueLobbyWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	//公告条目点击转发
	void SelectAnnouncementByIndex(int32 Index); //选中指定公告条目并刷新右侧正文
	//公告条目点击转发

protected:

	//生命周期
	virtual TSharedRef<SWidget> RebuildWidget() override; //按青岚Bento规范构建纯标题大厅控件树
	virtual void NativeConstruct() override; //绑定按钮回调并初始化版本与公告角标
	virtual void NativeDestruct() override; //解绑全部按钮回调并清理代理引用
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override; //支持Esc键关闭当前打开的弹窗
	//生命周期

private:

	//当前打开的轻量弹窗类型（严格互斥）
	enum class EActiveModal : uint8
	{
		None,
		Settings,
		Announcements,
		About,
		QuitConfirm,
	};

	//单条公告列表项控件引用
	struct FAnnouncementRowRefs
	{
		UButton* RowButton = nullptr;
		UImage* RowBg = nullptr;
		UTextBlock* TitleText = nullptr;
	};

	//界面构建
	void BuildWidgetTree(); //构建2560x1440标题大厅及4个互斥轻量弹窗
	void BuildTitleLayer(class UCanvasPanel* Canvas); //构建非对称左文右画纯标题大厅层
	void BuildSettingsModal(class UCanvasPanel* Canvas); //构建设置轻量弹窗
	void BuildAnnouncementModal(class UCanvasPanel* Canvas); //构建公告轻量弹窗
	void BuildAboutModal(class UCanvasPanel* Canvas); //构建关于轻量弹窗
	void BuildQuitConfirmModal(class UCanvasPanel* Canvas); //构建退出游戏二次确认弹窗
	//界面构建

	//弹窗管理
	void OpenModal(EActiveModal TargetModal); //互斥打开指定弹窗
	void CloseActiveModal(bool bRollbackUnsavedSettings = true); //关闭当前弹窗并按需回滚未保存设置
	void RefreshSettingsModalUI(); //按当前编辑态刷新设置面板全部数值与高亮态
	void ReloadAndPopulateAnnouncements(); //加载Announcements.json并重建左侧条目列表
	void RefreshAnnouncementSelectionUI(); //按当前选中公告刷新左右双栏显示
	void SetSettingsToast(const FString& Message, bool bIsError = false); //更新设置底栏反馈提示
	void ClearAnnouncementListBindings(); //解绑并清理动态公告条目按钮与代理
	//弹窗管理

	//标题大厅按钮回调
	UFUNCTION() void OnClickStartGame(); //进入独立玩法选择界面ModeHub
	UFUNCTION() void OnClickOpenSettings(); //打开设置弹窗
	UFUNCTION() void OnClickOpenAnnouncements(); //打开公告弹窗
	UFUNCTION() void OnClickOpenAbout(); //打开关于弹窗
	UFUNCTION() void OnClickOpenQuitConfirm(); //打开退出二次确认弹窗
	UFUNCTION() void OnClickCloseActiveModal(); //关闭当前激活弹窗（含遮罩点击）
	//标题大厅按钮回调

	//设置弹窗按钮回调
	UFUNCTION() void OnClickMasterVolDec(); //主音量减5%
	UFUNCTION() void OnClickMasterVolInc(); //主音量加5%
	UFUNCTION() void OnClickMuteToggle(); //切换全局静音
	UFUNCTION() void OnClickBgmVolDec(); //背景音乐减5%
	UFUNCTION() void OnClickBgmVolInc(); //背景音乐加5%
	UFUNCTION() void OnClickSfxVolDec(); //战斗音效减5%
	UFUNCTION() void OnClickSfxVolInc(); //战斗音效加5%
	UFUNCTION() void OnClickWindowModeFullscreen(); //选择全屏模式
	UFUNCTION() void OnClickWindowModeBorderless(); //选择无边框窗口模式
	UFUNCTION() void OnClickWindowModeWindowed(); //选择窗口化模式
	UFUNCTION() void OnClickResolution0(); //选择分辨率档位0
	UFUNCTION() void OnClickResolution1(); //选择分辨率档位1
	UFUNCTION() void OnClickResolution2(); //选择分辨率档位2
	UFUNCTION() void OnClickResolution3(); //选择分辨率档位3
	UFUNCTION() void OnClickVSyncToggle(); //切换垂直同步开关
	UFUNCTION() void OnClickFps30(); //选择30FPS上限
	UFUNCTION() void OnClickFps60(); //选择60FPS上限
	UFUNCTION() void OnClickFps120(); //选择120FPS上限
	UFUNCTION() void OnClickFpsUnlimited(); //选择不限帧率
	UFUNCTION() void OnClickSettingsResetDefaults(); //恢复默认设置并立即应用落盘
	UFUNCTION() void OnClickSettingsApplySave(); //应用并保存当前设置
	UFUNCTION() void OnClickSettingsCancel(); //取消并回滚未保存设置
	void HandleSelectResolutionIndex(int32 Index); //按可用档位下标选择分辨率
	//设置弹窗按钮回调

	//退出确认按钮回调
	UFUNCTION() void OnClickConfirmQuitGame(); //防重入退出游戏
	//退出确认按钮回调

	//标题大厅控件
	UPROPERTY() TObjectPtr<UImage> ImgGameIcon = nullptr; //品牌游戏图标
	UPROPERTY() TObjectPtr<UTextBlock> TxtBrandSealFallback = nullptr; //图标缺失时的论剑印章文字兜底
	UPROPERTY() TObjectPtr<UImage> ImgGameLogo = nullptr; //游戏主标题Logo图
	UPROPERTY() TObjectPtr<UTextBlock> TxtGameTitleFallback = nullptr; //Logo缺失时的纯文本主标题兜底
	UPROPERTY() TObjectPtr<UTextBlock> TxtGameSubtitle = nullptr; //主界面副标题
	UPROPERTY() TObjectPtr<UButton> BtnStartGame = nullptr; //开始游戏主CTA按钮
	UPROPERTY() TObjectPtr<UButton> BtnSettings = nullptr; //设置按钮
	UPROPERTY() TObjectPtr<UButton> BtnAnnouncements = nullptr; //公告按钮
	UPROPERTY() TObjectPtr<UImage> ImgAnnouncementDot = nullptr; //公告右上朱砂提醒小点
	UPROPERTY() TObjectPtr<UButton> BtnAbout = nullptr; //关于按钮
	UPROPERTY() TObjectPtr<UButton> BtnQuitGame = nullptr; //退出游戏按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtVersionTag = nullptr; //版本号角标
	//标题大厅控件

	//设置弹窗控件
	UPROPERTY() TObjectPtr<UPanelWidget> PanelSettingsModal = nullptr; //设置弹窗根容器
	UPROPERTY() TObjectPtr<UButton> BtnSettingsScrim = nullptr; //设置遮罩防穿透按钮
	UPROPERTY() TObjectPtr<UButton> BtnSettingsClose = nullptr; //设置右上关闭按钮
	UPROPERTY() TObjectPtr<UButton> BtnMasterVolDec = nullptr; //主音量减按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtMasterVolValue = nullptr; //主音量百分比文本
	UPROPERTY() TObjectPtr<UButton> BtnMasterVolInc = nullptr; //主音量加按钮
	UPROPERTY() TObjectPtr<UButton> BtnMuteToggle = nullptr; //静音切换按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtMuteToggleLabel = nullptr; //静音按钮文案
	UPROPERTY() TObjectPtr<UButton> BtnBgmVolDec = nullptr; //BGM音量减按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtBgmVolValue = nullptr; //BGM音量百分比文本
	UPROPERTY() TObjectPtr<UButton> BtnBgmVolInc = nullptr; //BGM音量加按钮
	UPROPERTY() TObjectPtr<UButton> BtnSfxVolDec = nullptr; //音效音量减按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtSfxVolValue = nullptr; //音效音量百分比文本
	UPROPERTY() TObjectPtr<UButton> BtnSfxVolInc = nullptr; //音效音量加按钮
	UPROPERTY() TObjectPtr<UButton> BtnWindowModeFullscreen = nullptr; //全屏按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtWindowModeFullscreen = nullptr; //全屏按钮文案
	UPROPERTY() TObjectPtr<UButton> BtnWindowModeBorderless = nullptr; //无边框窗口按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtWindowModeBorderless = nullptr; //无边框按钮文案
	UPROPERTY() TObjectPtr<UButton> BtnWindowModeWindowed = nullptr; //窗口化按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtWindowModeWindowed = nullptr; //窗口化按钮文案
	UPROPERTY() TObjectPtr<UTextBlock> TxtResolutionHint = nullptr; //分辨率说明与跟随桌面提示
	UPROPERTY() TObjectPtr<UButton> BtnResolution0 = nullptr; //分辨率档位0按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtResolution0 = nullptr; //分辨率档位0文案
	UPROPERTY() TObjectPtr<UButton> BtnResolution1 = nullptr; //分辨率档位1按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtResolution1 = nullptr; //分辨率档位1文案
	UPROPERTY() TObjectPtr<UButton> BtnResolution2 = nullptr; //分辨率档位2按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtResolution2 = nullptr; //分辨率档位2文案
	UPROPERTY() TObjectPtr<UButton> BtnResolution3 = nullptr; //分辨率档位3按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtResolution3 = nullptr; //分辨率档位3文案
	UPROPERTY() TObjectPtr<UButton> BtnVSyncToggle = nullptr; //垂直同步开关按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtVSyncLabel = nullptr; //垂直同步开关文案
	UPROPERTY() TObjectPtr<UButton> BtnFps30 = nullptr; //30FPS按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtFps30 = nullptr; //30FPS文案
	UPROPERTY() TObjectPtr<UButton> BtnFps60 = nullptr; //60FPS按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtFps60 = nullptr; //60FPS文案
	UPROPERTY() TObjectPtr<UButton> BtnFps120 = nullptr; //120FPS按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtFps120 = nullptr; //120FPS文案
	UPROPERTY() TObjectPtr<UButton> BtnFpsUnlimited = nullptr; //不限帧率按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtFpsUnlimited = nullptr; //不限帧率文案
	UPROPERTY() TObjectPtr<UTextBlock> TxtPieDisplayHint = nullptr; //PIE降级提示微标签
	UPROPERTY() TObjectPtr<UTextBlock> TxtSettingsToast = nullptr; //设置保存反馈文案
	UPROPERTY() TObjectPtr<UButton> BtnSettingsResetDefaults = nullptr; //恢复默认按钮
	UPROPERTY() TObjectPtr<UButton> BtnSettingsCancel = nullptr; //取消按钮
	UPROPERTY() TObjectPtr<UButton> BtnSettingsApplySave = nullptr; //应用并保存按钮
	//设置弹窗控件

	//公告弹窗控件
	UPROPERTY() TObjectPtr<UPanelWidget> PanelAnnouncementModal = nullptr; //公告弹窗根容器
	UPROPERTY() TObjectPtr<UButton> BtnAnnouncementScrim = nullptr; //公告遮罩防穿透按钮
	UPROPERTY() TObjectPtr<UButton> BtnAnnouncementClose = nullptr; //公告右上关闭按钮
	UPROPERTY() TObjectPtr<UButton> BtnAnnouncementFooterClose = nullptr; //公告底栏我知道了按钮
	UPROPERTY() TObjectPtr<UScrollBox> ScrollAnnouncementList = nullptr; //左侧公告条目滚动容器
	UPROPERTY() TObjectPtr<UTextBlock> TxtAnnouncementListEmpty = nullptr; //左侧空态提示
	UPROPERTY() TObjectPtr<UTextBlock> TxtAnnouncementBadge = nullptr; //右侧分类与置顶日期行
	UPROPERTY() TObjectPtr<UTextBlock> TxtAnnouncementTitle = nullptr; //右侧公告标题
	UPROPERTY() TObjectPtr<UScrollBox> ScrollAnnouncementBody = nullptr; //右侧正文垂直滚动容器
	UPROPERTY() TObjectPtr<UTextBlock> TxtAnnouncementBody = nullptr; //右侧公告正文
	UPROPERTY() TObjectPtr<UTextBlock> TxtAnnouncementEmptyBody = nullptr; //右侧友好空态提示
	UPROPERTY() TArray<TObjectPtr<UCleanSoftTissueLobbyIndexButtonProxy>> AnnouncementClickProxies; //动态公告列表点击代理
	TArray<FAnnouncementRowRefs> AnnouncementRows; //当前构建的左侧公告条目控件集合
	//公告弹窗控件

	//关于弹窗控件
	UPROPERTY() TObjectPtr<UPanelWidget> PanelAboutModal = nullptr; //关于弹窗根容器
	UPROPERTY() TObjectPtr<UButton> BtnAboutScrim = nullptr; //关于遮罩防穿透按钮
	UPROPERTY() TObjectPtr<UButton> BtnAboutClose = nullptr; //关于右上关闭按钮
	UPROPERTY() TObjectPtr<UButton> BtnAboutFooterClose = nullptr; //关于底栏关闭按钮
	UPROPERTY() TObjectPtr<UTextBlock> TxtAboutVersionLine = nullptr; //关于面板版本与引擎构建信息
	//关于弹窗控件

	//退出确认弹窗控件
	UPROPERTY() TObjectPtr<UPanelWidget> PanelQuitConfirmModal = nullptr; //退出确认弹窗根容器
	UPROPERTY() TObjectPtr<UButton> BtnQuitScrim = nullptr; //退出确认遮罩按钮
	UPROPERTY() TObjectPtr<UButton> BtnQuitCancel = nullptr; //取消退出按钮
	UPROPERTY() TObjectPtr<UButton> BtnQuitConfirm = nullptr; //确认退出按钮
	//退出确认弹窗控件

	//运行时状态
	EActiveModal ActiveModal = EActiveModal::None; //当前激活弹窗
	TArray<FIntPoint> AvailableResolutions; //按当前桌面分辨率过滤后的合法档位
	FCleanSoftTissueUserSettingsData SavedSettingsSnapshot; //打开设置时的已落盘快照
	FCleanSoftTissueUserSettingsData DraftSettings; //设置面板当前编辑草稿
	TArray<FCleanSoftTissueAnnouncementItem> LoadedAnnouncements; //已读取并排序的本地公告集合
	int32 SelectedAnnouncementIndex = 0; //当前选中的公告下标
	bool bAnnouncementVisited = false; //本次展示期间是否已浏览公告
	bool bQuitRequested = false; //退出按钮防重入标记
	//运行时状态
};
