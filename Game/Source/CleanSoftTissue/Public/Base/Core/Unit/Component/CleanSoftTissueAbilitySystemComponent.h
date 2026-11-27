#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "CleanSoftTissueAbilitySystemComponent.generated.h"

//跨玩法通用GAS插座: 承载等级, 境界, 装备等来源的GE叠加并提供面板属性读取, 非战斗玩法不激活GA
UCLASS(ClassGroup = (Unit))
class CLEANSOFTTISSUE_API UCleanSoftTissueAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:

	float GetAttributeValue(const FGameplayAttribute& Attribute) const; //读取包含Modifier影响的当前属性值, 无效属性返回0
};
