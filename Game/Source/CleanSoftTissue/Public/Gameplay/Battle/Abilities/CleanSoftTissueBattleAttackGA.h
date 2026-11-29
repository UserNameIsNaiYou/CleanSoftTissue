#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillSubsystem.h"
#include "CleanSoftTissueBattleAttackGA.generated.h"

//普通攻击与反击共用的通用技能: 普攻授予时自主按速度入队, 由show事件帧驱动结算, 含连击衰减与反击插队
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleAttackGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleAttackGA();

	//校验对手并通过show事件帧执行一次普通攻击或反击
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:

	//普攻授予后自主按宿主速度排入行动队列, 反击不入初排
	virtual void OnDefaultBattleAbilityGranted() override;

	//打击帧到达: 落地一次命中判定与充能
	virtual void OnHitFrameReached() override;

	//动作播完: 决定连击, 反击插队与自身续排
	virtual void OnActionAnimationComplete() override;

private:

	FBattleHitResolution LastResolution; //最近一次命中结论
	double ComboChanceBps = 0.0; //本次出手的连击概率, 逐击减半
	int32 HitIndex = 1; //本次出手内的第几击
	bool bCounterAction = false; //本次行动是否为反击
};
