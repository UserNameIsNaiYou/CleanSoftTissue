#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleTypes.h"

//将阵营转换为双方输入数组下标
inline int32 FactionToIndex(EBattleTeam Faction)
{
	if (Faction == EBattleTeam::Myself)
	{
		return 0;
	}
	if (Faction == EBattleTeam::Enemy)
	{
		return 1;
	}
	return INDEX_NONE;
}

//将双方输入数组下标转换为阵营
inline EBattleTeam IndexToFaction(int32 Index)
{
	if (Index == 0)
	{
		return EBattleTeam::Myself;
	}
	if (Index == 1)
	{
		return EBattleTeam::Enemy;
	}
	return EBattleTeam::Invalid;
}

//获取对立阵营
inline EBattleTeam GetOppositeFaction(EBattleTeam Faction)
{
	if (Faction == EBattleTeam::Myself)
	{
		return EBattleTeam::Enemy;
	}
	if (Faction == EBattleTeam::Enemy)
	{
		return EBattleTeam::Myself;
	}
	return EBattleTeam::Invalid;
}
