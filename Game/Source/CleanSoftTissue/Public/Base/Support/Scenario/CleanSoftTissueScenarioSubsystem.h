#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Base/Support/Scenario/CleanSoftTissueScenarioTypes.h"
#include "CleanSoftTissueScenarioSubsystem.generated.h"

class ACleanSoftTissueScenarioBase;

//玩法进行了变更
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueScenarioChangedSig, FGameplayTag, OldScenarioTag, FGameplayTag, NewScenarioTag);

//玩法系统
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueScenarioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	//子系统生命周期
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//子系统生命周期

	//获取子系统
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario", meta = (WorldContext = "WorldContextObject")) static UCleanSoftTissueScenarioSubsystem* GetScenarioSubsystem(const UObject* WorldContextObject); //按世界上下文获取子系统
	static UCleanSoftTissueScenarioSubsystem* GetScenarioSubsystemGlobal(); //按全局实例获取子系统
	//获取子系统

	//注册玩法
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void RegisterScenario(FGameplayTag ScenarioTag, TSubclassOf<ACleanSoftTissueScenarioBase> Class); //注册一个玩法标签到玩法类
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") void RegisterAllScenario(); //按玩法配置表注册全部玩法
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") bool UnregisterScenario(FGameplayTag ScenarioTag); //注销指定玩法标签
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") int32 UnregisterAllScenarios(); //注销全部玩法并返回注销数量
	//注册玩法

	//查询
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Scenario") bool IsRegistered(FGameplayTag ScenarioTag) const; //判断指定玩法标签是否已注册
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") TArray<FGameplayTag> GetRegisteredScenarioTags() const; //获取全部已注册玩法标签
	//查询

	//进退运行切换
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") bool EnterScenario(FGameplayTag ScenarioTag, FString& OutError); //进入指定玩法
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") bool SwitchScenario(FGameplayTag ScenarioTag, FString& OutError); //退出当前玩法后进入指定玩法
	UFUNCTION(BlueprintCallable, Category = "CleanSoftTissue|Scenario") bool ExitCurrentScenario(const FString& ExitReason = TEXT("exit")); //退出当前玩法
	void Tick(float DeltaSeconds); //推进当前玩法实例的每帧逻辑
	//进退运行切换
	
	//当前玩法查询
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Scenario") FGameplayTag GetActiveScenarioTag() const { return ActiveScenarioTag; } //当前在跑的玩法
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Scenario") ACleanSoftTissueScenarioBase* GetActiveScenarioInstance() const { return ActiveScenarioInstance; } //当前在跑的玩法实例
	UFUNCTION(BlueprintPure, Category = "CleanSoftTissue|Scenario") bool IsScenarioActive(FGameplayTag ScenarioTag) const; //当前在跑的是不是这个玩法
	//当前玩法查询

	//事件
	UPROPERTY(BlueprintAssignable, Category = "CleanSoftTissue|Scenario") FCleanSoftTissueScenarioChangedSig OnScenarioChanged; //玩法变更通知
	//事件

private:

	//实例管理
	ACleanSoftTissueScenarioBase* CreateScenarioInstance(FGameplayTag ScenarioTag); //按注册表在当前世界生成一个玩法实例
	void DestroyScenarioInstance(ACleanSoftTissueScenarioBase* Instance); //销毁玩法实例
	void BroadcastScenarioChanged(FGameplayTag OldScenarioTag, FGameplayTag NewScenarioTag); //广播玩法变更事件
	//实例管理

	//注册表
	UPROPERTY() TMap<FGameplayTag, TSubclassOf<ACleanSoftTissueScenarioBase>> ScenarioTable = {}; //玩法tag到玩法类
	//注册表

	//运行时状态
	FGameplayTag ActiveScenarioTag = FGameplayTag(); //当前在跑的玩法
	UPROPERTY() TObjectPtr<ACleanSoftTissueScenarioBase> ActiveScenarioInstance = nullptr; //当前在跑的实例
	//运行时状态

	//进出记录
	UPROPERTY() TMap<int32, FCleanSoftTissueScenarioTimeRecord> ScenarioTimeTable = {}; //进出记录表
	int32 CurrentTimeRecordIndex = 0; //进玩法时自增
	//进出记录
};
