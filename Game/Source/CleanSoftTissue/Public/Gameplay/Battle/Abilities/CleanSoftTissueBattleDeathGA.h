#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "CleanSoftTissueBattleDeathGA.generated.h"

class UCleanSoftTissueBattleAttributeSet;

//死亡通用技能: 授予后自主监听宿主BattleAttributeSet.OnUnitDied, 血量归零时立即插队并结算胜负
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleDeathGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleDeathGA();

	//校验死亡后先播死亡动作并结束自身, 再回传终局结果
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:

	//授予后绑定宿主BattleAttributeSet的死亡通知
	virtual void OnDefaultBattleAbilityGranted() override;

	//能力移除时解绑死亡通知
	virtual void OnBattleAbilityRemoved() override;

	//死亡动画播完定格末帧后结算整场胜负
	virtual void OnActionAnimationComplete() override;

private:

	//响应宿主死亡通知: 自主立即插队执行死亡结算
	void HandleUnitDied(UCleanSoftTissueBattleAttributeSet* DeadAttributeSet);

	FDelegateHandle UnitDiedHandle; //死亡通知监听句柄
	EBattleTeam PendingWinner = EBattleTeam::Invalid; //待回传的胜方阵营
	EBattleEndReason PendingEndReason = EBattleEndReason::Error; //待回传的结束原因
};
