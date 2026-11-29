#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "CleanSoftTissueBattleActiveSkillGA.generated.h"

struct FOnAttributeChangeData;

//满能量主动大招通用技能: 授予后自主监听Energy属性变化, 能量满即立即插队释放, 不替代普攻队列
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleActiveSkillGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleActiveSkillGA();

	//校验能量与存活后执行一次主动大招
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:

	//授予后绑定Energy属性变化与回合推进监听, 满能时自主立即插队
	virtual void OnDefaultBattleAbilityGranted() override;

	//能力移除时解绑属性与回合监听
	virtual void OnBattleAbilityRemoved() override;

	//打击帧到达: 结算大招全部原子效果
	virtual void OnHitFrameReached() override;

	//动作播完: 直接收口, 普攻仍在速度队列中独立推进
	virtual void OnActionAnimationComplete() override;

private:

	//响应Energy属性变化, 满能时立即插队
	void HandleEnergyChanged(const FOnAttributeChangeData& ChangeData);

	//响应回合推进: 兜底处理曾被眩晕跳过但仍满能量的大招再次插队
	UFUNCTION() void HandleRoundChanged(int32 NewRound, int32 MaxRound);

	//检查能量是否达到施法门槛并立即插队
	void TryQueueUltIfReady();

	//读取大招释放所需能量门槛(优先取DT_Skill.EnergyCost, 否则取MaxEnergy)
	double ResolveRequiredEnergy() const;

	FDelegateHandle EnergyChangedHandle; //Energy属性变更监听句柄
};
