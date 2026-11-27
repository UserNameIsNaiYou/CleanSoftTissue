#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayTagContainer.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueBattleComponent.generated.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueAbilitySystemComponent;
class UCleanSoftTissueBattleAttributeSet;
class UCleanSoftTissueBattleFlowComponent;
class UCleanSoftTissueBattleGA;
class UCleanSoftTissueBattleComponent;

//战斗单位死亡通知, 由属性集首次生命值归零触发
DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueBattleUnitDied, UCleanSoftTissueBattleComponent*);

//战斗组件: 只承接战斗玩法相关的阵营, 战斗属性, 战斗技能与行动队列接入
UCLASS(ClassGroup = (Battle))
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleComponent();

	//销毁前解绑死亡委托, 清空宿主动作委托并清除本战斗授予的技能
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//初始化战斗阵营, 属性, 战斗技能, 外观, 结算权与初始普攻入队
	bool InitializeBattleUnit(EBattleTeam Faction, const FBattleTeamData& SideInput,
		UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent,
		const TArray<TSubclassOf<UCleanSoftTissueBattleGA>>& InDefaultBattleAbilities,
		bool bInTriggersBattleSettlementOnDeath = true);

	//将战斗输入写入战斗单位属性集
	bool InitAttributes(const FBattleAttributeValues& Attributes);

	//按配置授予战斗技能, 并为每个实例生成带阵营的实例标签
	bool LearnBattleAbilities(UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent,
		const TArray<TSubclassOf<UCleanSoftTissueBattleGA>>& InDefaultBattleAbilities);

	//把自己的初始普通攻击按当前速度加入行动队列
	bool QueueInitialBattleAction();

	//通过战斗技能标签索引以O(1)查找并激活已授予的战斗GA
	bool TryActivateBattleAbilityByTag(const FGameplayTag& ActionTag);

	//取消并清除当前单位全部战斗技能
	void ClearBattleAbilities();

	//获取宿主通用Unit实体
	ACleanSoftTissueUnit* GetOwnerUnit() const;

	//获取所属战斗流程组件
	UCleanSoftTissueBattleFlowComponent* GetBattleFlowComponent() const;

	//获取宿主Unit默认持有的通用技能系统组件
	UCleanSoftTissueAbilitySystemComponent* GetAbilitySystemComponent() const;

	//获取本战斗组件挂载的战斗属性集
	UCleanSoftTissueBattleAttributeSet* GetAttributeSet() const;

	//读取包含Modifier影响的当前速度
	float GetSpeed() const;

	//读取当前生命值
	double GetHP() const;

	//读取最大生命值
	double GetMaxHP() const;

	//读取当前攻击力
	double GetAttack() const;

	//读取当前防御力
	double GetDefense() const;

	//判断战斗单位是否仍可行动
	bool IsAlive() const;

	//获取战斗单位阵营
	EBattleTeam GetBattleFaction() const;

	//判断该单位死亡时是否触发整场战斗胜负结算(由初始化时的显式规则决定)
	bool ShouldTriggerBattleSettlementOnDeath() const;

	FCleanSoftTissueBattleUnitDied OnDied; //战斗单位死亡通知

private:

	//在宿主Unit的通用ASC上挂载战斗属性集并绑定死亡通知
	bool EnsureBattleAttributeSetReady();

	//转发自身属性集的死亡通知, 清理残留行动并把死亡行动以立即优先级排入队列
	void HandleUnitDied(UCleanSoftTissueBattleAttributeSet* DeadAttributeSet);

	UPROPERTY(Transient) TObjectPtr<UCleanSoftTissueBattleAttributeSet> AttributeSet = nullptr; //战斗属性集
	UPROPERTY() TWeakObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent; //所属战斗流程弱引用
	TMap<FGameplayTag, FGameplayAbilitySpecHandle> BattleAbilityHandlesByTag; //战斗行动标签到GA句柄的O(1)索引
	bool bTriggersBattleSettlementOnDeath = true; //该单位死亡时是否触发整场战斗胜负结算(主角true, 灵宠false)
	EBattleTeam BattleFaction = EBattleTeam::Invalid; //战斗单位阵营
};
