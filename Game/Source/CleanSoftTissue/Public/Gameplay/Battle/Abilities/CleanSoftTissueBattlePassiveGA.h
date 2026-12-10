#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "CleanSoftTissueBattlePassiveGA.generated.h"

struct FGameplayEventData;
struct FOnAttributeChangeData;

//被动触发通用技能：授予后按DT_Skill.TriggerTiming自主订阅开场，回合，GAS战斗事件或血线委托，不占用行动队列
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattlePassiveGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	//技能激活
	UCleanSoftTissueBattlePassiveGA(); //构造
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override; //被事件触发激活后执行配置的原子效果或Lua钩子并结束自身
	//技能激活

protected:

	//生命周期钩子
	virtual void OnDefaultBattleAbilityGranted() override; //按DT_Skill.TriggerTiming订阅对应时机
	virtual void OnBattleAbilityRemoved() override; //能力移除时解绑所有已注册的监听句柄
	//生命周期钩子

private:

	//触发
	void TriggerPassiveAbility(); //通过宿主ASC激活本被动GA实例
	//触发

	//时机监听
	UFUNCTION() void HandleBattleStarted(); //响应开场广播
	UFUNCTION() void HandleRoundChanged(int32 NewRound, int32 MaxRound); //响应回合开始广播
	void HandleBattleGameplayEvent(FGameplayTag EventTag, const FGameplayEventData* Payload); //响应GAS原生战斗事件
	void HandleHpChanged(const FOnAttributeChangeData& ChangeData); //响应生命值变化，跌破阈值时激活被动
	//时机监听

	//监听状态
	FGameplayTag SubscribedEventTag = FGameplayTag(); //订阅的GAS事件标签
	FDelegateHandle GameplayEventHandle = FDelegateHandle(); //GAS事件监听句柄
	FDelegateHandle HpChangedHandle = FDelegateHandle(); //血量变更监听句柄
	double HpThresholdPercent = 0.5; //血线触发阈值
	bool bHpThresholdArmed = true; //血线阈值是否处于可触发边沿
	bool bSubscribedBattleStarted = false; //是否已订阅OnBattleStarted
	bool bSubscribedRoundChanged = false; //是否已订阅OnBattleRoundChanged
	//监听状态
};
