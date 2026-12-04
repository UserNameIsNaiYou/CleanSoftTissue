#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "CleanSoftTissueBattleActiveSkillGA.generated.h"

struct FOnAttributeChangeData;

//满能量主动大招通用技能：授予后自主监听Energy属性变化，能量满即立即插队释放，不替代普攻队列
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleActiveSkillGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	//技能激活
	UCleanSoftTissueBattleActiveSkillGA(); //构造
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override; //校验能量与存活后执行一次主动大招
	//技能激活

protected:

	//生命周期钩子
	virtual void OnDefaultBattleAbilityGranted() override; //授予后绑定Energy属性变化与回合推进监听，满能时立即插队
	virtual void OnBattleAbilityRemoved() override; //能力移除时解绑属性与回合监听
	//生命周期钩子

	//结算钩子
	virtual void OnHitFrameReached() override; //打击帧到达时结算大招全部原子效果
	virtual void OnActionAnimationComplete() override; //动作播完时直接收口
	//结算钩子

private:

	//能量监听
	void HandleEnergyChanged(const FOnAttributeChangeData& ChangeData); //响应Energy属性变化，满能时立即插队
	UFUNCTION() void HandleRoundChanged(int32 NewRound, int32 MaxRound); //响应回合推进，满能量大招再次插队
	void TryQueueUltIfReady(); //检查能量是否达到施法门槛并立即插队
	double ResolveRequiredEnergy() const; //读取大招释放所需能量门槛
	//能量监听

	//监听句柄
	FDelegateHandle EnergyChangedHandle = FDelegateHandle(); //Energy属性变更监听句柄
	//监听句柄
};
