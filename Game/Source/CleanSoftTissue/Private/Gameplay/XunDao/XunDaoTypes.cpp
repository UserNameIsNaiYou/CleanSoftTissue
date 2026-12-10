#include "Gameplay/XunDao/XunDaoTypes.h"

//*******************************************************************属性集合*******************************************************************//
double FXunDaoStatBlock::GetStat(EXunDaoStat Stat) const
{
	switch (Stat)
	{
	case EXunDaoStat::Attack:
		return Attack;
	case EXunDaoStat::MaxHP:
		return MaxHP;
	case EXunDaoStat::Defense:
		return Defense;
	case EXunDaoStat::CritRate:
		return CritRate;
	case EXunDaoStat::CritDamage:
		return CritDamage;
	case EXunDaoStat::Speed:
		return Speed;
	case EXunDaoStat::EnergyRegen:
		return EnergyRegen;
	case EXunDaoStat::DamageReduction:
		return DamageReduction;
	case EXunDaoStat::LifeSteal:
		return LifeSteal;
	case EXunDaoStat::HPRegen:
		return HPRegen;
	default:
		return 0.0;
	}
}

void FXunDaoStatBlock::AddStat(EXunDaoStat Stat, double Value)
{
	switch (Stat)
	{
	case EXunDaoStat::Attack:
		Attack += Value;
		break;
	case EXunDaoStat::MaxHP:
		MaxHP += Value;
		break;
	case EXunDaoStat::Defense:
		Defense += Value;
		break;
	case EXunDaoStat::CritRate:
		CritRate += Value;
		break;
	case EXunDaoStat::CritDamage:
		CritDamage += Value;
		break;
	case EXunDaoStat::Speed:
		Speed += Value;
		break;
	case EXunDaoStat::EnergyRegen:
		EnergyRegen += Value;
		break;
	case EXunDaoStat::DamageReduction:
		DamageReduction += Value;
		break;
	case EXunDaoStat::LifeSteal:
		LifeSteal += Value;
		break;
	case EXunDaoStat::HPRegen:
		HPRegen += Value;
		break;
	default:
		break;
	}
}

void FXunDaoStatBlock::Clear()
{
	Attack = 0.0;
	MaxHP = 0.0;
	Defense = 0.0;
	CritRate = 0.0;
	CritDamage = 0.0;
	Speed = 0.0;
	EnergyRegen = 0.0;
	DamageReduction = 0.0;
	LifeSteal = 0.0;
	HPRegen = 0.0;
}
//*******************************************************************属性集合*******************************************************************//


//*******************************************************************装备实例*******************************************************************//
double FXunDaoEquipmentInstance::GetStatValue(EXunDaoStat Stat) const
{
	double TotalValue = 0.0;
	for (const FXunDaoStatValue& StatValue : Stats)
	{
		if (StatValue.Stat == Stat)
		{
			TotalValue += StatValue.Value;
		}
	}
	return TotalValue;
}
//*******************************************************************装备实例*******************************************************************//
