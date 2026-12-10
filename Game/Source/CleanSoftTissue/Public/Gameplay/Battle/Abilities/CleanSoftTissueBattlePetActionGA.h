#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "CleanSoftTissueBattlePetActionGA.generated.h"

//伴生灵宠主动技通用技能：授予后自主订阅回合推进按间隔回合立即插队，伤害基数实时读取主人攻击
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattlePetActionGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	//技能激活
	UCleanSoftTissueBattlePetActionGA(); //构造
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override; //校验目标后执行一次灵宠主动技
	//技能激活

protected:

	//生命周期钩子
	virtual void OnDefaultBattleAbilityGranted() override; //授予后自主订阅Flow回合推进委托
	virtual void OnBattleAbilityRemoved() override; //能力移除时解绑回合推进委托
	//生命周期钩子

	//结算钩子
	virtual void OnHitFrameReached() override; //打击帧到达时结算灵宠主动技全部原子效果
	virtual void OnActionAnimationComplete() override; //动作播完时灵宠行动不重排，由回合边界再次插队
	//结算钩子

private:

	//回合监听
	UFUNCTION() void HandleRoundChanged(int32 NewRound, int32 MaxRound); //响应回合推进，满足CooldownRounds间隔时立即插队
	//回合监听
};
