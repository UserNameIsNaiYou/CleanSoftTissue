#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"

namespace CleanSoftTissueBattleGameplayTags
{
	namespace
	{
		//剥离阵营前缀, 把Myself.Character.Base.Normal还原为Character.Base.Normal
		FGameplayTag GetBaseActionTagFromInstance(const FGameplayTag& ActionTag)
		{
			const EBattleTeam Faction = GetFactionFromActionTag(ActionTag);
			if (Faction == EBattleTeam::Invalid)
			{
				return FGameplayTag();
			}

			const FString FactionRoot = Faction == EBattleTeam::Myself
				? MyselfFaction.GetTag().ToString() : EnemyFaction.GetTag().ToString();
			const FString FactionPrefix = FactionRoot + TEXT(".");
			const FString FullTagName = ActionTag.ToString();
			if (!FullTagName.StartsWith(FactionPrefix, ESearchCase::CaseSensitive))
			{
				return FGameplayTag();
			}

			const FString BaseTagName = FullTagName.RightChop(FactionPrefix.Len());
			return FGameplayTag::RequestGameplayTag(FName(*BaseTagName), false);
		}
	}

	UE_DEFINE_GAMEPLAY_TAG(MyselfFaction, "Myself");
	UE_DEFINE_GAMEPLAY_TAG(EnemyFaction, "Enemy");
	UE_DEFINE_GAMEPLAY_TAG(MyselfCharacter, "Myself.Character");
	UE_DEFINE_GAMEPLAY_TAG(EnemyCharacter, "Enemy.Character");
	UE_DEFINE_GAMEPLAY_TAG(CharacterBaseNormal, "Character.Base.Normal");
	UE_DEFINE_GAMEPLAY_TAG(CharacterBaseDead, "Character.Base.Dead");
	UE_DEFINE_GAMEPLAY_TAG(MyselfCharacterAttack, "Myself.Character.Base.Normal");
	UE_DEFINE_GAMEPLAY_TAG(EnemyCharacterAttack, "Enemy.Character.Base.Normal");
	UE_DEFINE_GAMEPLAY_TAG(MyselfCharacterDead, "Myself.Character.Base.Dead");
	UE_DEFINE_GAMEPLAY_TAG(EnemyCharacterDead, "Enemy.Character.Base.Dead");

	//获取指定阵营的角色根标签
	FGameplayTag GetCharacterTag(EBattleTeam Faction)
	{
		if (Faction == EBattleTeam::Myself)
		{
			return MyselfCharacter;
		}
		if (Faction == EBattleTeam::Enemy)
		{
			return EnemyCharacter;
		}
		return FGameplayTag();
	}

	//获取指定阵营的普通攻击实例标签
	FGameplayTag GetAttackTag(EBattleTeam Faction)
	{
		if (Faction == EBattleTeam::Myself)
		{
			return MyselfCharacterAttack;
		}
		if (Faction == EBattleTeam::Enemy)
		{
			return EnemyCharacterAttack;
		}
		return FGameplayTag();
	}

	//获取指定阵营的死亡技能实例标签
	FGameplayTag GetDeathTag(EBattleTeam Faction)
	{
		if (Faction == EBattleTeam::Myself)
		{
			return MyselfCharacterDead;
		}
		if (Faction == EBattleTeam::Enemy)
		{
			return EnemyCharacterDead;
		}
		return FGameplayTag();
		}

		//从任意行动标签的层级前缀解析所属阵营, 没有阵营前缀的基础标签返回Invalid
		EBattleTeam GetFactionFromActionTag(const FGameplayTag& ActionTag)
		{
		if (!ActionTag.IsValid())
		{
			return EBattleTeam::Invalid;
		}

		//Myself / Enemy 是阵营根标签, 实例标签都是它们的子标签
		if (ActionTag.MatchesTag(MyselfFaction))
		{
			return EBattleTeam::Myself;
		}
		if (ActionTag.MatchesTag(EnemyFaction))
		{
			return EBattleTeam::Enemy;
		}
		return EBattleTeam::Invalid;
		}

		//把任意已注册的基础技能标签转换为指定阵营的实例标签
	FGameplayTag MakeActionTag(EBattleTeam Faction, const FGameplayTag& BaseActionTag)
	{
		if (!BaseActionTag.IsValid())
		{
			return FGameplayTag();
		}
		if (BaseActionTag == CharacterBaseNormal)
		{
			return GetAttackTag(Faction);
		}
		if (BaseActionTag == CharacterBaseDead)
		{
			return GetDeathTag(Faction);
		}
		if (Faction != EBattleTeam::Myself && Faction != EBattleTeam::Enemy)
		{
			return FGameplayTag();
		}

		const FString FactionRoot = Faction == EBattleTeam::Myself ? MyselfFaction.GetTag().ToString() : EnemyFaction.GetTag().ToString();
		const FString InstanceTagName = FString::Printf(TEXT("%s.%s"), *FactionRoot, *BaseActionTag.ToString());
		return FGameplayTag::RequestGameplayTag(FName(*InstanceTagName), false);
	}

	//判断标签是否属于普通攻击
	bool IsAttackTag(const FGameplayTag& ActionTag)
	{
		return GetBaseActionTagFromInstance(ActionTag).MatchesTag(CharacterBaseNormal);
	}

	//判断标签是否属于死亡技能
	bool IsDeathTag(const FGameplayTag& ActionTag)
	{
		return GetBaseActionTagFromInstance(ActionTag).MatchesTag(CharacterBaseDead);
	}
}
