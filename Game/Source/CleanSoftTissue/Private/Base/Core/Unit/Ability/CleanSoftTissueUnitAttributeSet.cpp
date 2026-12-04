#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"

//*******************************************************************输入钳制*******************************************************************//
//钳制基础四维防止非法的负值或零速度
void UCleanSoftTissueUnitAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	if (Attribute == GetMaxHPAttribute())
	{
		NewValue = FMath::Max(1.0f, NewValue);
	}
	else if (Attribute == GetSpeedAttribute())
	{
		NewValue = FMath::Max(1.0f, NewValue);
	}
	else if (Attribute == GetAttackAttribute() || Attribute == GetDefenseAttribute())
	{
		NewValue = FMath::Max(0.0f, NewValue);
	}
}
//*******************************************************************输入钳制*******************************************************************//
