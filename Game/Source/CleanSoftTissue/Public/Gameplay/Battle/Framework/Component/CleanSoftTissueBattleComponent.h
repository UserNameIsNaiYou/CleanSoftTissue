#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Components/ActorComponent.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueBattleComponent.generated.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueAbilitySystemComponent;
class UCleanSoftTissueBattleFlowComponent;

//应用回合制GE的可选控制参数（周期时机，持续回合，续期策略与周期DoT结算配置）
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FTurnBasedEffectSpecOptions
{
	GENERATED_BODY()

	//寿命控制
	UPROPERTY() FGameplayTag TickPhaseTag; //周期时机标签
	UPROPERTY() int32 DurationTurns = 0; //持续回合
	UPROPERTY() bool bRefreshDuration = true; //重复施加时是否刷新持续回合
	UPROPERTY() bool bExtendDurationIfPresent = false; //已存在时是否延长持续回合
	UPROPERTY() bool bIgnoreIfPresent = false; //已存在时是否跳过
	//寿命控制

	//周期结算
	UPROPERTY() FGameplayEffectSpecHandle PeriodicEffectSpecHandle; //周期Effect规格句柄
	UPROPERTY() FGameplayTag PeriodicCueTag; //周期表现Cue标签
	UPROPERTY() FGameplayTagContainer PeriodicCueSourceTags; //周期表现Cue来源标签
	UPROPERTY() TArray<FGameplayAttribute> PeriodicCueDeltaAttributes; //周期表现Cue数值变化属性
	//周期结算
};

//挂在BattleComponent上的回合制GE跟踪条目：GAS持有实际属性修改与Tag状态，此结构只记剩余回合与周期执行Spec
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FTurnBasedEffectEntry
{
	GENERATED_BODY()

	//句柄与定义
	FActiveGameplayEffectHandle ActiveHandle; //GAS侧ActiveEffect句柄
	UPROPERTY() TObjectPtr<const UGameplayEffect> EffectDefinition = nullptr; //GE定义
	UPROPERTY() FGameplayTagContainer GrantedTags; //授予的Tag集合
	//句柄与定义

	//寿命
	UPROPERTY() FGameplayTag TickPhaseTag; //周期时机标签
	UPROPERTY() int32 RemainingTurns = 0; //剩余回合
	//寿命

	//周期结算
	UPROPERTY() FGameplayEffectSpecHandle PeriodicEffectSpecHandle; //周期Effect规格句柄
	UPROPERTY() FGameplayTag PeriodicCueTag; //周期表现Cue标签
	UPROPERTY() FGameplayTagContainer PeriodicCueSourceTags; //周期表现Cue来源标签
	UPROPERTY() TArray<FGameplayAttribute> PeriodicCueDeltaAttributes; //周期表现Cue数值变化属性
	//周期结算
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FCleanSoftTissueBattleFeedbackSignature,
	FGameplayTag,
	FeedbackTag,
	float,
	Magnitude,
	const FGameplayTagContainer&,
	SourceFlags);

//战斗组件：负责战中动态属性集，战斗GA授予与清理，回合制GE追踪及BattleFlowComponent队列交互
UCLASS(ClassGroup = (Battle))
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueBattleComponent(); //构造
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override; //销毁前卸载本局战斗GA，回合制GE与战中动态属性集
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override; //组件直接销毁时执行幂等清理
	//生命周期

	//战斗初始化
	bool InitializeBattleUnit(EBattleTeam InBattleTeam, const FGameplayTag& InUnitTag,
		const FBattleUnitData& InUnitData, UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent); //初始化阵营，身份标签，双属性集数值并按BattleSkillTags统一授技
	//战斗初始化

	//战斗GA管理
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool GrantBattleAbility(const FGameplayTag& SkillTag); //按SkillTag查DT_Skill并向宿主ASC授予对应GA
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") void ClearBattleAbilities(); //清除本局授予的全部战斗GA
	UFUNCTION(BlueprintPure, Category = "Battle|Ability") bool HasBattleAbility(const FGameplayTag& SkillTag) const; //判断本局是否已授予指定SkillTag的战斗GA
	UFUNCTION(BlueprintCallable, Category = "Battle|Ability") bool TryActivateBattleAbilityByTag(const FGameplayTag& ActionTag); //按SkillTag查找句柄并激活对应战斗GA
	//战斗GA管理

	//回合制GE
	FActiveGameplayEffectHandle ApplyOrRefreshTurnGameplayEffect(
		const FGameplayEffectSpecHandle& EffectSpecHandle,
		const FTurnBasedEffectSpecOptions& Options); //应用受回合数控制的GE并按Options处理叠加，续期或周期结算
	void AdvanceTurnEffects(const FGameplayTag& TickPhaseTag); //推进指定时机下的全部回合制GE，到期后从GAS移除
	bool ConsumeTurnEffectByTag(const FGameplayTag& GrantedTag, int32 TurnsToConsume = 1); //按授予Tag消耗指定回合数
	int32 GetRemainingTurnsByTag(const FGameplayTag& GrantedTag) const; //查询持有指定GrantedTag的回合制GE剩余回合数
	void ClearAllTurnEffects(); //清理全部受跟踪的回合制GE
	//回合制GE

	//行动队列
	UFUNCTION(BlueprintCallable, Category = "Battle|Queue") bool QueueActionBySpeed(const FGameplayTag& ActionTag); //按宿主当前速度排入行动队列
	UFUNCTION(BlueprintCallable, Category = "Battle|Queue") bool QueueImmediateAction(const FGameplayTag& ActionTag); //以立即出手方式插入行动队列
	UFUNCTION(BlueprintCallable, Category = "Battle|Queue") void NotifyActionFinished(const FGameplayTag& ActionTag); //通知战斗流程组件指定ActionTag已执行完毕
	//行动队列

	//上下文查询
	UFUNCTION(BlueprintPure, Category = "Battle") ACleanSoftTissueUnit* GetOwnerUnit() const; //获取宿主通用Unit实体
	UFUNCTION(BlueprintPure, Category = "Battle") UCleanSoftTissueAbilitySystemComponent* GetAbilitySystemComponent() const; //获取宿主通用ASC
	UFUNCTION(BlueprintPure, Category = "Battle") UCleanSoftTissueBattleFlowComponent* GetBattleFlowComponent() const; //获取所属战斗流程组件
	UFUNCTION(BlueprintPure, Category = "Battle") EBattleTeam GetBattleTeam() const; //获取所属战斗阵营
	UFUNCTION(BlueprintPure, Category = "Battle") FGameplayTag GetUnitTag() const; //获取本单位在战斗流程中的身份标签
	UFUNCTION(BlueprintPure, Category = "Battle") bool IsHeroUnit() const { return bIsHero; } //是否主角单位
	UFUNCTION(BlueprintPure, Category = "Battle") double GetSkillDamageScale() const { return SkillDamageScale; } //取招式星级伤害系数
	UFUNCTION(BlueprintPure, Category = "Battle") bool IsCompanionUnit() const { return bIsCompanion; } //是否从属单位
	UFUNCTION(BlueprintPure, Category = "Battle|Feedback") static UCleanSoftTissueBattleComponent* FindBattleComponent(
		const AActor* UnitActor); //按单位Actor取其挂载的战斗组件
	//上下文查询

	//表现反馈
	UFUNCTION(BlueprintPure, Category = "Battle|Feedback") static bool DoesFeedbackHaveFlagByName(
		const FGameplayTagContainer& SourceFlags, FName FlagTagName); //判断反馈来源修饰标记中是否包含指定Tag
	void EmitBattleFeedback(const FGameplayTag& FeedbackTag, float Magnitude,
		const FGameplayTagContainer& SourceFlags = FGameplayTagContainer()); //派发一次战斗瞬态表现反馈
	UPROPERTY(BlueprintAssignable, Category = "Battle|Feedback") FCleanSoftTissueBattleFeedbackSignature OnBattleFeedback; //战斗瞬态表现输出委托
	//表现反馈

private:

	//状态回收
	void CleanupBattleState(); //幂等回收本局战斗GA，回合制GE与战中动态属性集
	//状态回收

	//属性集初始化
	bool InitializeUnitAndBattleAttributes(const FBattleAttributeValues& Attributes); //确保宿主ASC上的面板属性集与战斗动态属性集就绪并写入初始数值
	//属性集初始化

	//移除监听
	void EnsureRemovedDelegateBound(UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent); //确保已向宿主ASC注册ActiveGameplayEffect移除监听
	void UnbindRemovedDelegate(); //解绑ActiveGameplayEffect移除监听
	void HandleActiveGameplayEffectRemoved(const FActiveGameplayEffect& RemovedEffect); //当GAS移除ActiveGameplayEffect时回收对应回合追踪条目
	//移除监听

	//回合追踪
	void TriggerPeriodicEffectForEntry(const FTurnBasedEffectEntry& Entry); //触发单个回合制GE的周期Effect并按需发射表现Cue
	int32 FindExistingTurnEntryIndex(const FGameplayEffectSpec& EffectSpec) const; //按EffectDefinition或GrantedTags查找已激活的回合追踪条目索引
	int32 FindTurnEntryIndexByHandle(const FActiveGameplayEffectHandle& ActiveHandle) const; //按ActiveHandle查找回合追踪条目索引
	static FGameplayTagContainer CollectGrantedTagsFromSpec(const FGameplayEffectSpec& EffectSpec); //提取Spec授予的Tag集合
	static bool DoesEntryMatchSpec(const FTurnBasedEffectEntry& Entry, const FGameplayEffectSpec& EffectSpec,
		const FGameplayTagContainer& SpecGrantedTags); //判断已跟踪条目与新Spec是否指向同一类状态或同一Buff定义
	//回合追踪

	//运行时状态
	UPROPERTY() TWeakObjectPtr<UCleanSoftTissueBattleFlowComponent> BattleFlowComponent = nullptr; //所属战斗流程弱引用
	TMap<FGameplayTag, FGameplayAbilitySpecHandle> BattleAbilityHandlesByTag = {}; //SkillTag到GA句柄的O（1）索引
	UPROPERTY(Transient) TArray<FTurnBasedEffectEntry> TurnTrackedEffects = {}; //战中受回合数控制的GE追踪表
	TWeakObjectPtr<UCleanSoftTissueAbilitySystemComponent> BoundRemovedAsc = nullptr; //已绑定移除委托的ASC弱引用
	FDelegateHandle EffectRemovedDelegateHandle = FDelegateHandle(); //ActiveGameplayEffect移除委托句柄
	FGameplayTag UnitTag = FGameplayTag(); //本单位在Flow中的身份标签
	EBattleTeam BattleTeam = EBattleTeam::Invalid; //所属战斗阵营
	bool bIsHero = false; //是否主角单位
	double SkillDamageScale = 1.0; //招式星级伤害系数
	bool bIsCompanion = false; //是否从属单位
	bool bClearingTurnEffects = false; //批量清空时移除回调不重入修改数组
	//运行时状态
};
