#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "CleanSoftTissueUnitAttributeSet.generated.h"

#define UNIT_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

//跨玩法通用单位面板属性集：承载基础四维，六维六抗与增减伤修正，零Gameplay依赖
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueUnitAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:

	//基础四维
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Base") FGameplayAttributeData Attack; //攻击力
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Base") FGameplayAttributeData Defense; //防御力
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Base") FGameplayAttributeData MaxHP; //最大生命值
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Base") FGameplayAttributeData Speed; //速度
	//基础四维

	//六大战斗属性
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Rate") FGameplayAttributeData Crit; //暴击
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Rate") FGameplayAttributeData Combo; //连击
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Rate") FGameplayAttributeData Dodge; //闪避
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Rate") FGameplayAttributeData Counter; //反击
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Rate") FGameplayAttributeData Stun; //击晕
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Rate") FGameplayAttributeData LifeSteal; //吸血
	//六大战斗属性

	//六大对应抗性
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Anti") FGameplayAttributeData AntiCrit; //抗暴击
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Anti") FGameplayAttributeData AntiCombo; //抗连击
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Anti") FGameplayAttributeData AntiDodge; //抗闪避
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Anti") FGameplayAttributeData AntiCounter; //抗反击
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Anti") FGameplayAttributeData AntiStun; //抗击晕
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Anti") FGameplayAttributeData AntiLifeSteal; //抗吸血
	//六大对应抗性

	//伤害与治疗修正
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Modifier") FGameplayAttributeData CritDamageBonus; //暴击伤害加成
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Modifier") FGameplayAttributeData CritDamageReduction; //暴击伤害减免
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Modifier") FGameplayAttributeData FinalDamageBonus; //最终增伤
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Modifier") FGameplayAttributeData FinalDamageReduction; //最终减伤
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Modifier") FGameplayAttributeData PetDamageBonus; //灵兽增伤
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Modifier") FGameplayAttributeData PetDamageReduction; //灵兽减伤
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Modifier") FGameplayAttributeData HealBonus; //治疗加成
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Modifier") FGameplayAttributeData EnergyRegen; //充能效率加成，万分比
	UPROPERTY(BlueprintReadOnly, Category = "Unit|Modifier") FGameplayAttributeData HPRegen; //每回合回复，按最大生命万分比
	//伤害与治疗修正

	//属性访问器
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, Attack)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, Defense)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, MaxHP)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, Speed)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, Crit)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, Combo)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, Dodge)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, Counter)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, Stun)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, LifeSteal)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, AntiCrit)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, AntiCombo)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, AntiDodge)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, AntiCounter)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, AntiStun)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, AntiLifeSteal)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, CritDamageBonus)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, CritDamageReduction)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, FinalDamageBonus)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, FinalDamageReduction)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, PetDamageBonus)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, PetDamageReduction)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, HealBonus)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, EnergyRegen)
	UNIT_ATTRIBUTE_ACCESSORS(UCleanSoftTissueUnitAttributeSet, HPRegen)
	//属性访问器

protected:

	//输入钳制
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override; //钳制基础四维
	//输入钳制
};
