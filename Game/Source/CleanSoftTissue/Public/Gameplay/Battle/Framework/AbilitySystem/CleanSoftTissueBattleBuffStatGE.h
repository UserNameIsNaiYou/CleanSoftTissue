#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueBattleBuffStatGE.generated.h"

//动态生成并缓存回合制Buff专用Infinite GE(承载Native叠加, SetByCaller数值与TargetTags状态授予)
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleBuffStatGE : public UGameplayEffect
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleBuffStatGE();

	//按(BuffId, 目标属性, 授予Tag, 最大叠加层数)返回或缓存原生Infinite GE定义
	static UCleanSoftTissueBattleBuffStatGE* GetOrCreateBuffEffect(
		int32 BuffId,
		const FGameplayAttribute& Attribute,
		const FGameplayTag& StateTag = FGameplayTag(),
		int32 MaxStacks = 1);
};
