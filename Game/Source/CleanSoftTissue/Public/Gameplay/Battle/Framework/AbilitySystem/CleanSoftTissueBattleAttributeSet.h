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

//属性集死亡通知, 生命值首次归零时广播
DECLARE_MULTICAST_DELEGATE_OneParam(FCleanSoftTissueBattleAttributeSetDied, UCleanSoftTissueBattleAttributeSet*);

//普通攻击与速度排程所需的最小战斗属性集
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:

	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayAttributeData Attack; //攻击力
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayAttributeData Defense; //防御力
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayAttributeData HP; //当前生命值
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayAttributeData MaxHP; //最大生命值
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayAttributeData Speed; //速度
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayAttributeData FinalDamageBonus; //最终增伤
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayAttributeData FinalDamageReduction; //最终减伤
	UPROPERTY(BlueprintReadOnly, Category = "Battle") FGameplayAttributeData IncomingDamage; //伤害入口

	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, Attack)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, Defense)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, HP)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, MaxHP)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, Speed)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, FinalDamageBonus)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, FinalDamageReduction)
	ATTRIBUTE_ACCESSORS(UCleanSoftTissueBattleAttributeSet, IncomingDamage)

	FCleanSoftTissueBattleAttributeSetDied OnUnitDied; //单次死亡通知

protected:

	//钳制生命与伤害入口的输入值
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	//将伤害结算到生命值并广播单次死亡
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

private:

	bool bDeathBroadcast = false; //防止重复死亡通知
};
