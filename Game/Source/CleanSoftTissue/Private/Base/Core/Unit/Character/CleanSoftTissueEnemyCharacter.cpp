#include "Base/Core/Unit/Character/CleanSoftTissueEnemyCharacter.h"

//*******************************************************************生命周期*******************************************************************//
//构造通用敌方角色类，视觉默认朝左
ACleanSoftTissueEnemyCharacter::ACleanSoftTissueEnemyCharacter()
{
	if (VisualComponent)
	{
		VisualComponent->SetDefaultFacing(ECleanSoftTissueUnitFacing::Left);
	}
}
//*******************************************************************生命周期*******************************************************************//
