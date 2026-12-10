#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualTypes.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueBattleGA.generated.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueBattleComponent;
class UCleanSoftTissueBattleFlowComponent;

//单次战斗技能基类：承接授予初始化，目标查询，show事件帧等待，队列桥接与Private层UnLua轻桥
UCLASS(Abstract)
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleGA : public UGameplayAbility
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueBattleGA(); //构造
	void OnBattleAbilityGranted(const FGameplayTag& InSkillTag,
		UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent,
		UCleanSoftTissueBattleComponent* InBattleComponent); //授技完成后缓存上下文与LuaModulePath，并触发自主入队或事件订阅
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override; //能力从ASC移除时解绑子类订阅并释放Lua侧状态表
	//生命周期

	//标签查询
	FGameplayTag GetBaseActionTag() const; //获取技能类别基础标签
	UFUNCTION(BlueprintPure, Category = "Battle|Ability") FGameplayTag GetSkillTag() const; //获取本次授予的具体SkillTag
	UFUNCTION(BlueprintPure, Category = "Battle|Ability") const FString& GetLuaModulePath() const; //获取DT_Skill配置的可选Lua定制模块路径
	void GetGrantableBaseActionTags(TArray<FGameplayTag>& OutActionTags) const; //获取本技能类默认承载的全部类别标签
	//标签查询

	//上下文查询
	UFUNCTION(BlueprintPure, Category = "Battle|Ability") ACleanSoftTissueUnit* GetOwnerUnit() const; //获取当前技能所属的通用Unit实体
	UFUNCTION(BlueprintPure, Category = "Battle|Ability") UCleanSoftTissueBattleComponent* GetBattleComponent() const; //获取当前技能所属的战斗组件
	UFUNCTION(BlueprintPure, Category = "Battle|Ability") UCleanSoftTissueBattleFlowComponent* GetBattleFlowComponent() const; //获取所属战斗流程组件
	UFUNCTION(BlueprintPure, Category = "Battle|Ability") ACleanSoftTissueUnit* GetTargetUnit() const; //获取敌方主目标单位
	UFUNCTION(BlueprintPure, Category = "Battle|Ability") float GetOwnerHpRatio() const; //获取持有者当前生命比例
	//上下文查询

	//动作与效果
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") void BeginActionAnimation(ECleanSoftTissueUnitAnimSlot AnimationSlot); //播放动作并等待Spine内嵌show事件帧
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") void ExecuteConfiguredAtomicEffects(); //执行DT_Skill中当前SkillTag配置的全部原子效果
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool DealCustomDamageToTarget(
		float MultiplierBps, bool bCanCrit = true, bool bIgnoreDodge = false); //对敌方主目标执行自定义倍率命中伤害
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool ApplyTurnDotToTarget(
		int32 BuffId, FName StateTagName, float AttackMultiplierBps, int32 DurationRounds, int32 MaxStacks = 1); //按施法者攻击力万分比向敌方主目标施加回合制DoT
	//动作与效果

	//队列桥接
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool QueueActionBySpeed(const FGameplayTag& ActionTagOverride = FGameplayTag()); //委托本单位战斗组件按当前速度排队
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool QueueImmediateAction(const FGameplayTag& ActionTagOverride = FGameplayTag()); //委托本单位战斗组件立即插队
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool QueueImmediateActionForUnit(
		ACleanSoftTissueUnit* TargetUnit, const FGameplayTag& ActionTag); //委托指定目标单位的战斗组件插入一条立即执行的行动
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool TrySkipByStun(
		bool bRequeueAction, const FGameplayTag& RequeueTagOverride = FGameplayTag()); //眩晕跳过，消耗一层眩晕并按需重新排队
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool TickOwnerActionBuffs(); //结算持有者出手时机的Buff与持续效果
	//队列桥接

	//流程收口
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") void StopBattleFromAbility(
		const FString& AbortReason, EBattleEndReason EndReason, EBattleTeam Winner); //按指定原因与胜方结束整场战斗流程
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") void FinishBattleAction(bool bWasCancelled = false); //结束当前技能并通知流程组件继续排程
	//流程收口

protected:

	//生命周期
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override; //技能结束时解绑表现层回调并通知Lua OnEnd钩子
	//生命周期

	//子类覆写
	virtual void OnDefaultBattleAbilityGranted(); //授技完成时执行自主入队或事件订阅
	virtual void OnBattleAbilityRemoved(); //能力移除时解绑所有自定义委托与属性监听
	virtual void OnHitFrameReached(); //show事件帧到达时落地默认结算
	virtual void OnActionAnimationComplete(); //动作播放完毕时决定连击，反击与收口
	//子类覆写

	//Lua轻桥
	bool TryHandleActivateByLua(); //尝试将ActivateAbility派发给Lua OnActivate钩子
	bool TryDispatchLuaHook(const TCHAR* HookName, bool bExtraFlag = false); //尝试把指定生命周期钩子派发至Lua分发器
	void UnbindAnimationWait(); //解绑表现层回调
	//Lua轻桥

	//标签配置
	UPROPERTY(EditDefaultsOnly, Category = "Battle") FGameplayTag BaseActionTag; //技能类别基础标签
	UPROPERTY(EditDefaultsOnly, Category = "Battle") TArray<FGameplayTag> AdditionalBaseActionTags; //同一实现承载的旁支类别标签
	UPROPERTY(VisibleInstanceOnly, Category = "Battle") FGameplayTag InstanceActionTag; //当前授予的具体SkillTag
	UPROPERTY(VisibleInstanceOnly, Category = "Battle") FString LuaModulePath; //DT_Skill配置的可选Lua脚本路径
	//标签配置

	//上下文引用
	UPROPERTY() TWeakObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent; //所属战斗流程弱引用
	UPROPERTY() TWeakObjectPtr<UCleanSoftTissueBattleComponent> BattleComponent; //所属战斗组件弱引用
	//上下文引用

	//运行时状态
	bool bAwaitingHitFrame = false; //是否正在等待show事件帧
	bool bHitFrameReached = false; //本次动作是否已落地结算
	int32 ExecutedTriggerCount = 0; //本场战斗内本GA实例已触发原子效果次数
	//运行时状态

private:

	//表现层回调
	void HandleAnimationEvent(FName EventName); //承接表现层的Spine内嵌事件
	void HandleAnimationFinished(FName AnimationName); //承接表现层的动作播完通知
	void PlayActionAnimation(ECleanSoftTissueUnitAnimSlot AnimationSlot); //按语义槽位播放动作并完成等待状态切换
	//表现层回调

	//钩子派发
	void DispatchHitFrame(); //命中帧统一入口，优先派发Lua OnHitFrame
	void DispatchActionAnimationComplete(); //动作播完统一入口，优先派发Lua OnAnimComplete
	void ReleaseLuaInstance(); //通知Lua分发器释放本GA实例的独立状态表
	//钩子派发
};
