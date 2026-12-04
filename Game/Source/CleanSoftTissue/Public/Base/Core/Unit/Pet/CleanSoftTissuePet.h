#pragma once

#include "CoreMinimal.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "CleanSoftTissuePet.generated.h"

//跨玩法通用灵宠基类：共享Spine视觉管线，可在战斗，主城展示等任意玩法中复用
UCLASS()
class CLEANSOFTTISSUE_API ACleanSoftTissuePet : public ACleanSoftTissueUnit
{
	GENERATED_BODY()

public:

	//生命周期
	ACleanSoftTissuePet(); //构造
	//生命周期
};
