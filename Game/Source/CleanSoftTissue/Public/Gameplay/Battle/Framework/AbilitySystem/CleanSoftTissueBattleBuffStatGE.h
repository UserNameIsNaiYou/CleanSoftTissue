#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueBattleBuffStatGE.generated.h"

//动态生成并缓存回合制Buff专用Infinite GE（承载Native叠加，SetByCaller数值与TargetTags状态授予）
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleBuffStatGE : public UGameplayEffect
{
	GENERATED_BODY()

public:

	//生命周期
	UCleanSoftTissueBattleBuffStatGE(); //构造
	//生命周期

	//GE定义获取
	static UCleanSoftTissueBattleBuffStatGE* GetOrCreateBuffEffect(
		int32 BuffId,
		const FGameplayAttribute& Attribute,
		const FGameplayTag& StateTag = FGameplayTag(),
		int32 MaxStacks = 1); //按BuffId，目标属性，授予Tag与最大叠加层数返回或缓存Infinite GE定义
	//GE定义获取
};
