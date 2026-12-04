#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "CleanSoftTissueBattleAttackGA.generated.h"

//普通攻击与反击共用的通用技能：普攻授予时自主按速度入队，由show事件帧驱动结算，含连击衰减与反击插队
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleAttackGA : public UCleanSoftTissueBattleGA
{
	GENERATED_BODY()

public:

	//技能激活
	UCleanSoftTissueBattleAttackGA(); //构造
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override; //校验对手并通过show事件帧执行一次普通攻击或反击
	//技能激活

protected:

	//生命周期钩子
	virtual void OnDefaultBattleAbilityGranted() override; //普攻授予后按宿主速度排入行动队列，反击不入初排
	//生命周期钩子

	//结算钩子
	virtual void OnHitFrameReached() override; //打击帧到达时落地一次命中判定与充能
	virtual void OnActionAnimationComplete() override; //动作播完时决定连击，反击插队与自身续排
	//结算钩子

private:

	//出手状态
	FBattleHitResolution LastResolution = FBattleHitResolution(); //最近一次命中结论
	double ComboChanceBps = 0.0; //本次出手的连击概率，逐击减半
	int32 HitIndex = 1; //本次出手内的第几击
	bool bCounterAction = false; //本次行动是否为反击
	//出手状态
};
