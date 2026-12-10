#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "CleanSoftTissueBattleAttributeSet.generated.h"

#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

class UCleanSoftTissueBattleAttributeSet;

//属性集死亡通知，生命值首次归零时广播
DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueBattleAttributeSetDied, UCleanSoftTissueBattleAttributeSet*);

//伤害落地通知，参数为实际扣血量与被护盾吸收量
DECLARE_MULTICAST_DELEGATE_TwoParams(FCleanSoftTissueBattleDamageResolved, double, double);

//治疗落地通知，参数为实际生效治疗量
DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueBattleHealResolved, double);

//战中动态资源属性集：仅在战斗玩法挂载，承载生命，护盾，能量与瞬态结算入口
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:

	//战中动态资源
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Resource") FGameplayAttributeData HP; //当前生命值
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Resource") FGameplayAttributeData Shield; //当前护盾
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Resource") FGameplayAttributeData Energy; //当前能量
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Resource") FGameplayAttributeData MaxEnergy; //能量上限
	//战中动态资源

	//瞬态结算入口
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Meta") FGameplayAttributeData IncomingDamage; //伤害入口
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Meta") FGameplayAttributeData IncomingHeal; //治疗入口
	//瞬态结算入口

	//属性访问器
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, HP)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, Shield)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, Energy)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, MaxEnergy)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, IncomingDamage)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, IncomingHeal)
	//属性访问器

	//状态与查询
	void ResetDeathBroadcast(); //重置死亡广播状态，用于同实例重开战斗
	double GetResolvedMaxHP() const; //通过宿主ASC读取面板属性集上的最大生命值上限
	//状态与查询

	//落地通知
	FCleanSoftTissueBattleAttributeSetDied OnUnitDied; //单次死亡通知
	FCleanSoftTissueBattleDamageResolved OnDamageResolved; //伤害落地通知
	FCleanSoftTissueBattleHealResolved OnHealResolved; //治疗落地通知
	//落地通知

protected:

	//输入钳制
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override; //钳制生命，护盾，能量与两个瞬态入口的输入值
	//输入钳制

	//结算
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override; //把伤害与治疗入口结算到生命值，并广播死亡与落地通知
	//结算

private:

	//广播状态
	bool bDeathBroadcast = false; //死亡通知只广播一次
	//广播状态
};
