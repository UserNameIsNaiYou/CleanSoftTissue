#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"

//基础技能与阵营实例行动共用的层级原生GameplayTag
namespace CleanSoftTissueBattleGameplayTags
{
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(MyselfFaction);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(EnemyFaction);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(MyselfCharacter);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(EnemyCharacter);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CharacterBaseNormal);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CharacterBaseDead);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(MyselfCharacterAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(EnemyCharacterAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(MyselfCharacterDead);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(EnemyCharacterDead);

	//获取指定阵营的角色根标签, 其下所有子标签都能回溯到同一个角色
	CLEANSOFTTISSUE_API FGameplayTag GetCharacterTag(EBattleTeam Faction);

	//获取指定阵营的普通攻击实例标签
	CLEANSOFTTISSUE_API FGameplayTag GetAttackTag(EBattleTeam Faction);

	//获取指定阵营的死亡技能实例标签
	CLEANSOFTTISSUE_API FGameplayTag GetDeathTag(EBattleTeam Faction);

	//把任意已注册的基础技能标签转换为指定阵营的实例标签
	CLEANSOFTTISSUE_API FGameplayTag MakeActionTag(EBattleTeam Faction, const FGameplayTag& BaseActionTag);

	//从任意战斗行动标签解析所属阵营
	CLEANSOFTTISSUE_API EBattleTeam GetFactionFromActionTag(const FGameplayTag& ActionTag);

	//判断标签是否属于普通攻击
	CLEANSOFTTISSUE_API bool IsAttackTag(const FGameplayTag& ActionTag);

	//判断标签是否属于死亡技能
	CLEANSOFTTISSUE_API bool IsDeathTag(const FGameplayTag& ActionTag);
}
