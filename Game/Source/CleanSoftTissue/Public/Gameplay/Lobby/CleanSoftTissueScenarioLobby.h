#pragma once

#include "CoreMinimal.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "Gameplay/Match/CleanSoftTissueMatchTypes.h"
#include "CleanSoftTissueScenarioLobby.generated.h"

//进入大厅场景时的落位视图
UENUM()
enum class ECleanSoftTissueLobbyLandingView : uint8
{
	Title, //纯标题大厅
	ModeHub, //独立玩法选择界面
	DuoRoom, //玩法选择界面并自动展开双人房
};

//主大厅玩法场景：统一调度纯标题大厅与独立玩法选择视图，并唯一承接对局状态切场景监听
UCLASS(Blueprintable)
class CLEANSOFTTISSUE_API ACleanSoftTissueScenarioLobby : public ACleanSoftTissueScenarioBase
{
	GENERATED_BODY()

public:

	//生命周期
	virtual void OnEnter() override; //进入大厅场景，加载音频设置，静默登录并按落位规则展示视图
	virtual void OnExit(const FString& AbortedReason) override; //退出大厅场景，解绑委托并清理全部大厅侧视图
	//生命周期

	//视图调度
	static ACleanSoftTissueScenarioLobby* GetActive(const UObject* WorldContextObject); //获取当前活跃的大厅场景实例
	static void SetNextLandingView(const UObject* WorldContextObject, ECleanSoftTissueLobbyLandingView LandingView); //预设下次进入大厅时的目标落位视图
	void ShowTitleLobby(); //切回纯标题大厅并关闭玩法侧模态窗
	void ShowModeHub(); //切换至独立玩法选择界面
	void OpenDuoRoom(); //在玩法选择界面之上打开双人好友房间模态界面
	void CloseDuoRoom(); //关闭双人好友房间模态界面
	void OpenHistory(); //在玩法选择界面之上打开战绩与历史战报模态界面
	void CloseHistory(); //关闭战绩与历史战报模态界面
	void StartHistoryReplay(const FString& BattleId); //发起历史战报重播并切入Scenario.Match
	void EnterBattleTest(); //直达演武测试沙盒Scenario.Default
	//视图调度

	//旧局放弃协调
	void RequestAbandonActiveMatch(const FString& ActiveMatchId); //发起两段式放弃未完成旧局流程
	void CancelPendingAbandon(); //取消未完成旧局放弃中间态
	bool IsPendingAbandonActiveMatch() const { return bPendingAbandonActiveMatch; } //查询是否正处于放弃旧局中间态
	//旧局放弃协调

private:

	//子系统回调
	UFUNCTION() void HandleMatchStateUpdated(const FCleanSoftTissueMatchModel& MatchModel, const FCleanSoftTissueBuildModel& BuildModel); //唯一监听位：处理放弃旧局闭环与切入Scenario.Match
	UFUNCTION() void HandleMatchRequestFailed(const FString& ActionName, const FString& ErrorMessage); //请求失败时强制复位放弃旧局中间态
	UFUNCTION() void HandleRoomUpdated(const FCleanSoftTissueRoomInfo& RoomInfo); //双人房进入对局时自动关闭等待室弹窗
	//子系统回调

	//内部辅助
	void HideAllLobbyViews(); //隐藏大厅侧全部原生UI视图
	void NotifyModeHubRefresh(const FString& OptionalToast = FString(), bool bIsError = false); //刷新玩法选择界面并可选推送提示
	//内部辅助

	//运行时状态
	bool bPendingAbandonActiveMatch = false; //是否正在等待旧局拉取并自动执行放弃
	bool bSwitchingToMatch = false; //防重入切入Scenario.Match标记
	//运行时状态
};
