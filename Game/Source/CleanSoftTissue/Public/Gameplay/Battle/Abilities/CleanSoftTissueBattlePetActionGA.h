#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "CleanSoftTissueBattlePetActionGA.generated.h"

//伴生灵宠主动技通用技能: 授予后自主订阅回合推进按间隔回合立即插队, 伤害基数实时读取主人攻击
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattlePetActionGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattlePetActionGA();

	//校验目标后执行一次灵宠主动技
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:

	//授予后自主订阅Flow回合推进委托
	virtual void OnDefaultBattleAbilityGranted() override;

	//能力移除时解绑回合推进委托
	virtual void OnBattleAbilityRemoved() override;

	//打击帧到达: 结算灵宠主动技全部原子效果
	virtual void OnHitFrameReached() override;

	//动作播完: 灵宠行动不重排, 由回合边界再次插队
	virtual void OnActionAnimationComplete() override;

private:

	//响应回合推进: 满足CooldownRounds间隔时立即插队
	UFUNCTION() void HandleRoundChanged(int32 NewRound, int32 MaxRound);
};
