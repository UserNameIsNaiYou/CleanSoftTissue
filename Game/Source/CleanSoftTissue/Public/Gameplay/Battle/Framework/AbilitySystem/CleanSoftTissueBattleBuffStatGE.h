#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "CleanSoftTissueBattleBuffStatGE.generated.h"

//常驻属性增减益GE模板: 每个属性复用同一个实例, 幅度由SetByCaller注入
//寿命与层数由单位ActiveBuffs容器记账, GE本身永不过期, 因此免疫暂停, 倍速与动画时长漂移
UCLASS()
class CLEANSOFTTISSUE_API UCleanSoftTissueBattleBuffStatGE : public UGameplayEffect
{
	GENERATED_BODY()

public:

	UCleanSoftTissueBattleBuffStatGE();

	//获取或创建指定属性的常驻GE模板, 失败返回空
	static UCleanSoftTissueBattleBuffStatGE* GetOrCreateStatBuffEffect(const FGameplayAttribute& Attribute);
};
