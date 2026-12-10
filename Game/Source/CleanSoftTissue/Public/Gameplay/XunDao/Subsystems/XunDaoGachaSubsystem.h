#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Gameplay/XunDao/XunDaoTypes.h"
#include "XunDaoGachaSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FXunDaoGachaItemPresented, const FXunDaoGachaResult&, Result); //单件翻牌
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FXunDaoEquipDecisionRequired,
	const FXunDaoEquipmentInstance&, CurrentEquipment, const FXunDaoEquipmentInstance&, NewEquipment); //装备二选一
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FXunDaoGachaSequenceFinished); //整轮翻牌结束

//四池抽卡、软保底与逐件展示状态机
UCLASS()
class CLEANSOFTTISSUE_API UXunDaoGachaSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	//生命周期
	virtual void Initialize(FSubsystemCollectionBase& Collection) override; //初始化四池保底计数
	//生命周期

	//获取
	UFUNCTION(BlueprintPure, Category = "XunDao|Gacha", meta = (WorldContext = "WorldContextObject")) static UXunDaoGachaSubsystem* Get(const UObject* WorldContextObject); //按世界上下文获取子系统
	//获取

	//池状态
	UFUNCTION(BlueprintPure, Category = "XunDao|Gacha") bool IsPoolUnlocked(EXunDaoPoolType PoolType) const; //池是否已按最高通关层解锁
	UFUNCTION(BlueprintPure, Category = "XunDao|Gacha") int32 GetPoolUnlockFloor(EXunDaoPoolType PoolType) const; //池解锁所需层数
	UFUNCTION(BlueprintPure, Category = "XunDao|Gacha") double GetPullCost(EXunDaoPoolType PoolType) const; //单抽价格
	UFUNCTION(BlueprintPure, Category = "XunDao|Gacha") int32 GetPityCounter(EXunDaoPoolType PoolType) const; //连续未出高稀有度抽数
	//池状态

	//抽取
	UFUNCTION(BlueprintCallable, Category = "XunDao|Gacha") bool Pull(EXunDaoPoolType PoolType, int32 Count); //单抽为一，十连为十，同价扣费后入队
	UFUNCTION(BlueprintCallable, Category = "XunDao|Gacha") void PresentNextResult(); //翻开展示队列下一件
	UFUNCTION(BlueprintCallable, Category = "XunDao|Gacha") void ResolveEquipDecision(bool bReplaceWithNew); //处理手动二选一
	UFUNCTION(BlueprintPure, Category = "XunDao|Gacha") bool IsSequenceRunning() const { return PresentedIndex < PendingResults.Num(); } //是否处于翻牌流程
	UFUNCTION(BlueprintPure, Category = "XunDao|Gacha") bool IsWaitingEquipDecision() const { return bWaitingEquipDecision; } //是否暂停等待二选一
	//抽取

	//事件
	UPROPERTY(BlueprintAssignable, Category = "XunDao|Gacha") FXunDaoGachaItemPresented OnGachaItemPresented; //单件翻牌
	UPROPERTY(BlueprintAssignable, Category = "XunDao|Gacha") FXunDaoEquipDecisionRequired OnEquipDecisionRequired; //装备二选一
	UPROPERTY(BlueprintAssignable, Category = "XunDao|Gacha") FXunDaoGachaSequenceFinished OnGachaSequenceFinished; //翻牌结束
	//事件

private:

	//随机
	EXunDaoRarity RollRarity(const FXunDaoGachaPoolConfigRow* PoolRow, EXunDaoPoolType PoolType) const; //按权重与软保底抽稀有度
	FName PickRandomEntry(const FXunDaoGachaPoolConfigRow* PoolRow) const; //从池条目中随机取一项
	//随机

	//生成
	FXunDaoGachaResult RollEquipment(const FXunDaoGachaPoolConfigRow* PoolRow); //生成一件装备并结算装配
	FXunDaoGachaResult RollSkill(const FXunDaoGachaPoolConfigRow* PoolRow); //生成招式结果并结算升星
	FXunDaoGachaResult RollSecretArt(const FXunDaoGachaPoolConfigRow* PoolRow); //生成秘法结果并结算升星
	FXunDaoGachaResult RollPet(const FXunDaoGachaPoolConfigRow* PoolRow); //生成灵宠结果并结算解锁
	//生成

	//流程
	void ResetSequenceState(); //清空本轮队列状态
	//流程

	//运行时状态
	TArray<FXunDaoGachaResult> PendingResults; //本轮待翻牌结果
	int32 PresentedIndex = 0; //已翻开件数
	bool bWaitingEquipDecision = false; //是否等待二选一
	FXunDaoEquipmentInstance PendingOldEquipment; //待比较的旧装备
	TMap<EXunDaoPoolType, int32> PityCounters; //各池软保底计数
	//运行时状态
};
