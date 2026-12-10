#pragma once

#include "CoreMinimal.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioBase.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "Gameplay/XunDao/XunDaoTypes.h"
#include "XunDaoScenario.generated.h"

class UCleanSoftTissueBattleFlowComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FXunDaoBattleStateChanged, EXunDaoBattleState, NewState); //战斗阶段变更
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FXunDaoDefeatReportReady, const FXunDaoBattleReport&, Report, float, AutoRetrySeconds); //失败战报就绪
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FXunDaoFloorStarted, int32, FloorID); //新一层开战

//寻道挂机玩法容器：按配装快照开战、结算层数、失败重开
UCLASS(Blueprintable)
class CLEANSOFTTISSUE_API AXunDaoScenario : public ACleanSoftTissueScenarioBase
{
	GENERATED_BODY()

public:

	//生命周期
	AXunDaoScenario(); //构造
	virtual void OnEnter() override; //进入玩法：建舞台并开打当前层
	virtual void OnTick(float DeltaSeconds) override; //兜底刷新阶段
	virtual void OnExit(const FString& Reason) override; //退出玩法：清场并停止重试
	virtual void SetupGMCommands() override; //注册寻道玩法验收GM命令
	//生命周期

	//战斗流程
	UFUNCTION(BlueprintCallable, Category = "XunDao|Battle") void StartFloorBattle(); //按当前层与最新快照开战
	UFUNCTION(BlueprintCallable, Category = "XunDao|Battle") void RestartFloorBattle(); //重开当前层
	UFUNCTION(BlueprintPure, Category = "XunDao|Battle") UCleanSoftTissueBattleFlowComponent* GetBattleFlowComponent() const { return BattleFlowComponent; } //取战斗流程组件
	UFUNCTION(BlueprintPure, Category = "XunDao|Battle") EXunDaoBattleState GetBattleState() const { return BattleState; } //取当前战斗阶段
	UFUNCTION(BlueprintPure, Category = "XunDao|Battle") int32 GetCurrentFloor() const { return CurrentFloor; } //取当前层
	UFUNCTION(BlueprintPure, Category = "XunDao|Battle") const FXunDaoBattleSnapshot& GetCurrentSnapshot() const { return CurrentSnapshot; } //取本场快照
	UFUNCTION(BlueprintPure, Category = "XunDao|Battle") bool IsFighting() const; //是否战斗中
	//战斗流程

	//调参
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "XunDao|Battle") float AutoRetrySeconds = 2.5f; //失败后自动重开秒数
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "XunDao|Battle") int32 RoundCap = 30; //单场回合上限
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "XunDao|Battle") FName HeroRowName = TEXT("Unit.Character.Hero.Default"); //主角配置行键
	//调参

	//事件
	UPROPERTY(BlueprintAssignable, Category = "XunDao|Battle") FXunDaoBattleStateChanged OnBattleStateChanged; //战斗阶段变更
	UPROPERTY(BlueprintAssignable, Category = "XunDao|Battle") FXunDaoDefeatReportReady OnDefeatReportReady; //失败战报就绪
	UPROPERTY(BlueprintAssignable, Category = "XunDao|Battle") FXunDaoFloorStarted OnFloorStarted; //新一层开战
	//事件

private:

	//界面绑定
	void BindXunDaoButtons(); //按控件名给六个页面的导航与入口按钮绑定点击
	void OpenXunDaoPage(FName PageKey); //显示指定页面并折叠其余页面
	UFUNCTION() void HandleNavHud(); //切到挂机页
	UFUNCTION() void HandleNavGacha(); //切到抽卡页
	UFUNCTION() void HandleNavEquip(); //切到装备页
	UFUNCTION() void HandleNavSkill(); //切到招式页
	UFUNCTION() void HandleNavArt(); //切到秘术页
	UFUNCTION() void HandleNavPet(); //切到灵宠页
	//界面绑定

	//装配
	void EnsureBattleFlowComponent(); //创建并注册战斗流程组件
	void BindBattleEvents(); //绑定战斗流程事件
	void UnbindBattleEvents(); //解绑战斗流程事件
	//装配

	//编队
	bool BuildAllyFormation(TArray<FBattleUnitData>& OutUnits) const; //按快照组装我方编队
	bool BuildEnemyFormation(int32 Floor, TArray<FBattleUnitData>& OutUnits) const; //按楼层配置组装敌方编队
	bool BuildCharacterUnitData(FName RowName, bool bIsHero, FBattleUnitData& OutUnitData) const; //按角色行组装单位输入
	FBattleAttributeValues ApplySnapshotStats(const FBattleAttributeValues& BaseAttributes) const; //把装备属性叠到面板
	//编队

	//结算
	UFUNCTION() void HandleBattleStarted(); //战斗开始回调
	UFUNCTION() void HandleBattleResultReturned(const FBattleResult& BattleResult); //战斗结束回调
	void SetBattleState(EXunDaoBattleState NewState); //切换阶段并广播
	void HandleRetryElapsed(); //失败倒计时结束重开
	//结算

	//GM命令回调
	UFUNCTION() void HandleGMFloor(const TArray<FString>& Args); //跳层并重开
	UFUNCTION() void HandleGMSpirit(const TArray<FString>& Args); //发放灵光
	UFUNCTION() void HandleGMPull(const TArray<FString>& Args); //按池抽卡
	UFUNCTION() void HandleGMClaimMails(const TArray<FString>& Args); //领取全部离线邮件
	UFUNCTION() void HandleGMGenerateMail(const TArray<FString>& Args); //生成一封模拟离线邮件
	UFUNCTION() void HandleGMAutoEquip(const TArray<FString>& Args); //切换自动装配
	UFUNCTION() void HandleGMInfo(const TArray<FString>& Args); //打印当前状态
	//GM命令回调

	//运行时状态
	UPROPERTY(Transient) TObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent = nullptr; //战斗流程组件
	UPROPERTY(Transient) FXunDaoBattleSnapshot CurrentSnapshot; //本场只读快照
	EXunDaoBattleState BattleState = EXunDaoBattleState::Idle; //当前阶段
	int32 CurrentFloor = 1; //当前层
	FTimerHandle RetryTimerHandle; //失败重试定时器
	bool bGMCommandsRegistered = false; //验收GM命令是否已注册
	//运行时状态
};
