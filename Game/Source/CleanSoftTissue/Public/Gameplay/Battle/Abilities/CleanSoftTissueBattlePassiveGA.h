#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "CleanSoftTissueBattlePassiveGA.generated.h"

struct FGameplayEventData;
struct FOnAttributeChangeData;

//被动触发通用技能: 授予后按DT_Skill.TriggerTiming自主订阅开场, 回合, GAS战斗事件或血线委托, 不占用行动队列
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattlePassiveGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattlePassiveGA();

	//被事件触发激活后立即执行配置的原子效果或Lua钩子并结束自身
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:

	//按DT_Skill.TriggerTiming订阅对应时机
	virtual void OnDefaultBattleAbilityGranted() override;

	//能力移除时解绑所有已注册的监听句柄
	virtual void OnBattleAbilityRemoved() override;

private:

	//通过宿主ASC激活本被动GA实例
	void TriggerPassiveAbility();

	//响应开场广播
	UFUNCTION() void HandleBattleStarted();

	//响应回合开始广播
	UFUNCTION() void HandleRoundChanged(int32 NewRound, int32 MaxRound);

	//响应GAS原生战斗事件(BeforeAttack/OnHit/OnCrit/OnDodge/OnDamaged)
	void HandleBattleGameplayEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);

	//响应生命值变化, 跌破阈值时激活被动
	void HandleHpChanged(const FOnAttributeChangeData& ChangeData);

	FGameplayTag SubscribedEventTag; //订阅的GAS事件标签
	FDelegateHandle GameplayEventHandle; //GAS事件监听句柄
	FDelegateHandle HpChangedHandle; //血量变更监听句柄
	double HpThresholdPercent = 0.5; //血线触发阈值(取值[0,1])
	bool bSubscribedBattleStarted = false; //是否已订阅OnBattleStarted
	bool bSubscribedRoundChanged = false; //是否已订阅OnBattleRoundChanged
};
