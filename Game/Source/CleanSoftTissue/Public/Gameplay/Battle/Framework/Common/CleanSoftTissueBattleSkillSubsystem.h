#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillTypes.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"
#include "CleanSoftTissueBattleSkillSubsystem.generated.h"

class ACleanSoftTissueUnit;
class UCleanSoftTissueBattleComponent;
class UCleanSoftTissueBattleFlowComponent;
class UCleanSoftTissueBattleGA;
class UDataTable;
class UGameplayEffect;
struct FSkillConfigRow;

//单段命中的判定结论, 供GA决定连击, 反击与表现
struct FBattleHitResolution
{
	bool bHit = false; //是否命中
	bool bCrit = false; //是否暴击
	bool bDodged = false; //是否被闪避
	bool bStunned = false; //是否成功眩晕
	double Damage = 0.0; //本次伤害
	double ShieldAbsorbed = 0.0; //护盾吸收量
	double HpLoss = 0.0; //实际扣血量
	double Heal = 0.0; //本次吸血或治疗量
};

//全局单份战斗技能子系统: 缓存唯一DT_Skill索引, 解析GA类, 执行原子效果与派发GAS事件
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleSkillSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	//获取当前World的战斗技能子系统
	static UCleanSoftTissueBattleSkillSubsystem* Get(const UObject* WorldContextObject);

	//仅用于自动化测试覆盖内存技能表, 生产环境始终保持为空
	static void SetTestSkillTableOverride(UDataTable* InTestSkillTable);

	//世界销毁时清空缓存索引与计数
	virtual void Deinitialize() override;

	//重置本场战斗内的技能触发计数
	UFUNCTION(BlueprintCallable, Category = "Battle|Skill") void ResetBattleState();

	//显式覆盖当前World使用的技能表并重建O(1)索引
	UFUNCTION(BlueprintCallable, Category = "Battle|Skill") void SetSkillTableOverride(UDataTable* InSkillTable);

	//按SkillTag以O(1)查找技能配置行(主键为SkillTag或RowName), 未配置返回空
	const FSkillConfigRow* FindSkillRowByTag(const FGameplayTag& SkillTag) const;

	//按技能表或默认GA继承树解析SkillTag对应的GA子类
	TSubclassOf<UCleanSoftTissueBattleGA> ResolveAbilityClassForSkill(const FGameplayTag& SkillTag) const;

	//通过宿主ASC读取指定属性的当前生效值
	double GetUnitAttributeMagnitude(const ACleanSoftTissueUnit* Unit, const FGameplayAttribute& Attribute) const;

	//判断战斗单位是否仍存活
	UFUNCTION(BlueprintPure, Category = "Battle|Skill") bool IsUnitAlive(const ACleanSoftTissueUnit* Unit) const;

	//判断战斗单位是否可被敌方单体技能选中(灵宠不可选中)
	UFUNCTION(BlueprintPure, Category = "Battle|Skill") bool IsUnitTargetable(const ACleanSoftTissueUnit* Unit) const;

	//通过BattleFlowComponent解析目标单位(基于UnitTag, 不使用失效对等引用)
	UFUNCTION(BlueprintPure, Category = "Battle|Skill") ACleanSoftTissueUnit* ResolveTargetUnit(
		const ACleanSoftTissueUnit* CasterUnit, const UCleanSoftTissueBattleFlowComponent* FlowComponent,
		bool bAffectEnemySide, bool bPreferPet = false) const;

	//按SkillTag执行一次单段命中判定, 落地伤害GE, 吸血, 击晕与GAS战斗事件
	FBattleHitResolution ResolveHitByTag(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& SkillTag,
		double DamageMultiplierBps, bool bCanCrit, bool bIgnoreDodge, bool bIsPetDamage,
		double SourceAttackOverride = 0.0, TSubclassOf<UGameplayEffect> DamageEffectClass = nullptr);

	//按SkillTag执行一次主动或被动技能的全部原子效果
	UFUNCTION(BlueprintCallable, Category = "Battle|Skill") void ExecuteSkillByTag(ACleanSoftTissueUnit* CasterUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent, const FGameplayTag& SkillTag);

	//按治疗, 护盾, 能量与固定伤害一次性构造资源GE
	UFUNCTION(BlueprintCallable, Category = "Battle|Skill") bool ApplyResourceChange(ACleanSoftTissueUnit* TargetUnit,
		double Heal, double ShieldGain, double EnergyDelta, double FlatDamage,
		TSubclassOf<UGameplayEffect> ResourceEffectClass = nullptr);

	//结算一次持续伤害或持续治疗
	void ApplyDotInstance(ACleanSoftTissueUnit* TargetUnit, const FBattleBuffInstance& DotBuff);

	//反击判定
	bool RollCounter(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit);

	//连击判定, 概率逐击减半
	bool RollCombo(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit, double& InOutComboChanceBps);

	//结算攻方普攻充能, 每次出手只充一次
	UFUNCTION(BlueprintCallable, Category = "Battle|Skill") void ChargeAttackerEnergy(ACleanSoftTissueUnit* AttackerUnit);

	//结算受击方按扣血比例充能, 每段命中结算一次
	UFUNCTION(BlueprintCallable, Category = "Battle|Skill") void ChargeTargetEnergy(ACleanSoftTissueUnit* TargetUnit, double HpLoss);

	//向目标单位的ASC发送GAS原生GameplayEvent, 驱动被动GA自主响应
	UFUNCTION(BlueprintCallable, Category = "Battle|Skill") void SendBattleGameplayEvent(
		ACleanSoftTissueUnit* TargetUnit, const FGameplayTag& EventTag, ACleanSoftTissueUnit* InstigatorUnit = nullptr);

private:

	//确保默认技能表已按需加载并构建索引
	void EnsureSkillTableLoaded() const;

	//从当前技能表重建SkillTag到配置行的O(1)索引
	void RebuildSkillRowIndex();

	//按类别或标签族推导默认GA匹配标签
	FGameplayTag ResolveDefaultBaseCategoryTag(const FGameplayTag& SkillTag, const FSkillConfigRow* SkillRow) const;

	//按已解析的技能行执行具体原子效果数组
	void ExecuteResolvedSkillRow(ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* PrimaryTargetUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent, const FSkillConfigRow* SkillRow, double OwnerAttackBase);

	//执行单条原子效果
	void ExecuteAtomicEffect(ACleanSoftTissueUnit* CasterUnit, ACleanSoftTissueUnit* PrimaryTargetUnit,
		UCleanSoftTissueBattleFlowComponent* FlowComponent, const FBattleAtomicEffectSpec& EffectSpec);

	//按缩放来源换算效果基数
	double ResolveScaleValue(const FBattleAtomicEffectSpec& EffectSpec, ACleanSoftTissueUnit* CasterUnit,
		ACleanSoftTissueUnit* TargetUnit, UCleanSoftTissueBattleFlowComponent* FlowComponent) const;

	//检查原子效果前置条件
	bool CheckEffectCondition(const FBattleAtomicEffectSpec& EffectSpec, ACleanSoftTissueUnit* CasterUnit,
		ACleanSoftTissueUnit* TargetUnit) const;

	//按万分比掷点
	bool RollBasisPoints(int32 ChanceBps) const;

	//播放受击动作, 无骨骼表现时静默跳过
	void PlayHitReaction(ACleanSoftTissueUnit* TargetUnit) const;

	//结算吸血
	double ResolveLifeSteal(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit, double HpLoss) const;

	//按击晕概率给目标施加眩晕
	bool TryApplyStun(ACleanSoftTissueUnit* AttackerUnit, ACleanSoftTissueUnit* TargetUnit) const;

	UPROPERTY(Transient) TObjectPtr<UDataTable> SkillTable = nullptr; //当前World共享技能表
	TMap<FGameplayTag, const FSkillConfigRow*> SkillRowByTag; //SkillTag到配置行的O(1)索引
	TMap<TPair<FObjectKey, FGameplayTag>, int32> TriggerCountByUnitAndSkill; //每单位每技能本场已触发次数
	bool bAttemptedDefaultSkillTable = false; //是否已尝试按需加载默认技能表
};
