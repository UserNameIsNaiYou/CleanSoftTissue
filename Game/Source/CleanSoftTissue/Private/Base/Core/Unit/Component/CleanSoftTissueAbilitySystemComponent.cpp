#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"

//通过GAS通用属性句柄读取当前值, 无需了解具体AttributeSet类型
float UCleanSoftTissueAbilitySystemComponent::GetAttributeValue(const FGameplayAttribute& Attribute) const
{
	return Attribute.IsValid() ? GetNumericAttribute(Attribute) : 0.0f;
}
