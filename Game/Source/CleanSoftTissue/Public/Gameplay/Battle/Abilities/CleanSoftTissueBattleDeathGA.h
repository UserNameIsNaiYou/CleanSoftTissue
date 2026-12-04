#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "CleanSoftTissueBattleDeathGA.generated.h"

class UCleanSoftTissueBattleAttributeSet;

//死亡通用技能：授予后自主监听宿主BattleAttributeSet.OnUnitDied，血量归零时立即插队并结算胜负
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleDeathGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	//技能激活
	UCleanSoftTissueBattleDeathGA(); //构造
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override; //校验死亡后播死亡动作并结束自身，再回传终局结果
	//技能激活

protected:

	//生命周期钩子
	virtual void OnDefaultBattleAbilityGranted() override; //授予后绑定宿主BattleAttributeSet的死亡通知
	virtual void OnBattleAbilityRemoved() override; //能力移除时解绑死亡通知
	//生命周期钩子

	//结算钩子
	virtual void OnActionAnimationComplete() override; //死亡动画播完定格末帧后结算整场胜负
	//结算钩子

private:

	//死亡监听
	void HandleUnitDied(UCleanSoftTissueBattleAttributeSet* DeadAttributeSet); //响应宿主死亡通知，立即插队执行死亡结算
	FDelegateHandle UnitDiedHandle = FDelegateHandle(); //死亡通知监听句柄
	//死亡监听

	//待回传结论
	EBattleTeam PendingWinner = EBattleTeam::Invalid; //待回传的胜方阵营
	EBattleEndReason PendingEndReason = EBattleEndReason::Error; //待回传的结束原因
	//待回传结论
};
