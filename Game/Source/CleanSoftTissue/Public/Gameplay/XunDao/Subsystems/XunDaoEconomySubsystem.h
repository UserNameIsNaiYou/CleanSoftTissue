#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Gameplay/XunDao/XunDaoTypes.h"
#include "XunDaoEconomySubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FXunDaoSpiritLightChanged, double, NewValue); //灵光余额变更
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FXunDaoFloorChanged, int32, CurrentFloor, int32, MaxClearedFloor); //层数变更
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FXunDaoOfflineMailsUpdated); //离线邮件列表变更

//灵光经济、层数推进与离线邮件
UCLASS()
class CLEANSOFTTISSUE_API UXunDaoEconomySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	//生命周期
	virtual void Initialize(FSubsystemCollectionBase& Collection) override; //启动挂机产出并生成首封模拟邮件
	virtual void Deinitialize() override; //注销挂机产出
	//生命周期

	//获取
	UFUNCTION(BlueprintPure, Category = "XunDao|Economy", meta = (WorldContext = "WorldContextObject")) static UXunDaoEconomySubsystem* Get(const UObject* WorldContextObject); //按世界上下文获取子系统
	//获取

	//灵光
	UFUNCTION(BlueprintPure, Category = "XunDao|Economy") double GetSpiritLight() const { return SpiritLight; } //取当前灵光余额
	UFUNCTION(BlueprintCallable, Category = "XunDao|Economy") void AddSpiritLight(double Amount); //增加灵光
	UFUNCTION(BlueprintCallable, Category = "XunDao|Economy") bool TrySpendSpiritLight(double Amount); //尝试扣除灵光
	UFUNCTION(BlueprintPure, Category = "XunDao|Economy") double GetOnlineSpiritPerSecond() const; //取当前每秒灵光产出
	//灵光

	//层数
	UFUNCTION(BlueprintPure, Category = "XunDao|Economy") int32 GetCurrentFloor() const { return CurrentFloor; } //取当前层
	UFUNCTION(BlueprintPure, Category = "XunDao|Economy") int32 GetMaxClearedFloor() const { return MaxClearedFloor; } //取历史最高通关层
	UFUNCTION(BlueprintCallable, Category = "XunDao|Economy") void SetCurrentFloor(int32 Floor); //设置当前层
	UFUNCTION(BlueprintCallable, Category = "XunDao|Economy") void NotifyFloorCleared(int32 Floor); //通关一层：刷新最高层并发放首通灵光
	//层数

	//离线邮件
	const TArray<FXunDaoOfflineMail>& GetOfflineMails() const { return OfflineMails; } //取全部离线邮件
	UFUNCTION(BlueprintPure, Category = "XunDao|Economy") int32 GetOfflineMailCount() const { return OfflineMails.Num(); } //取离线邮件数量
	UFUNCTION(BlueprintPure, Category = "XunDao|Economy") FXunDaoOfflineMail GetOfflineMailAt(int32 Index) const; //按下标取一封离线邮件副本
	UFUNCTION(BlueprintCallable, Category = "XunDao|Economy") bool ClaimOfflineMail(FName MailID); //领取一封离线邮件
	UFUNCTION(BlueprintCallable, Category = "XunDao|Economy") FName GenerateDebugOfflineMail(double OfflineSeconds, int32 PullCount); //生成一封模拟指定抽数灵光的离线邮件
	//离线邮件

	//事件
	UPROPERTY(BlueprintAssignable, Category = "XunDao|Economy") FXunDaoSpiritLightChanged OnSpiritLightChanged; //灵光余额变更
	UPROPERTY(BlueprintAssignable, Category = "XunDao|Economy") FXunDaoFloorChanged OnFloorChanged; //层数变更
	UPROPERTY(BlueprintAssignable, Category = "XunDao|Economy") FXunDaoOfflineMailsUpdated OnOfflineMailsUpdated; //离线邮件变更
	//事件

private:

	//挂机产出
	bool TickOnlineSpirit(float DeltaSeconds); //按最高通关层累计在线灵光
	//挂机产出

	//运行时状态
	double SpiritLight = 0.0; //灵光余额
	int32 CurrentFloor = 1; //当前推图层
	int32 MaxClearedFloor = 0; //历史最高通关层
	double TickerAccumulator = 0.0; //产出累计器
	FTSTicker::FDelegateHandle TickerHandle; //挂机产出句柄
	TArray<FXunDaoOfflineMail> OfflineMails; //离线邮件列表
	int32 NextMailIndex = 0; //邮件序号
	//运行时状态
};
