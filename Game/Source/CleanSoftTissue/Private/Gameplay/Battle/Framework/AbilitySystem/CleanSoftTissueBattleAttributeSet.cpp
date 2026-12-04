#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"

#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "GameplayEffectExtension.h"

//*******************************************************************状态与查询*******************************************************************//
//重置死亡广播状态
void UCleanSoftTissueBattleAttributeSet::ResetDeathBroadcast()
{
	bDeathBroadcast = false;
}

//通过宿主ASC读取Unit面板属性集上的最大生命值上限
double UCleanSoftTissueBattleAttributeSet::GetResolvedMaxHP() const
{
	const UAbilitySystemComponent* AbilitySystemComponent = GetOwningAbilitySystemComponent();
	if (!AbilitySystemComponent)
	{
		return 0.0;
	}
	return FMath::Max(0.0, static_cast<double>(
		AbilitySystemComponent->GetNumericAttribute(UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute())));
}
//*******************************************************************状态与查询*******************************************************************//


//*******************************************************************输入钳制*******************************************************************//
//钳制生命，护盾，能量与两个瞬态入口的输入值
void UCleanSoftTissueBattleAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	if (Attribute == GetHPAttribute())
	{
		const float MaxHpValue = static_cast<float>(GetResolvedMaxHP());
		NewValue = MaxHpValue > 0.0f ? FMath::Clamp(NewValue, 0.0f, MaxHpValue) : FMath::Max(0.0f, NewValue);
	}
	else if (Attribute == GetShieldAttribute())
	{
		NewValue = FMath::Max(0.0f, NewValue);
	}
	else if (Attribute == GetMaxEnergyAttribute())
	{
		NewValue = FMath::Max(1.0f, NewValue);
	}
	else if (Attribute == GetEnergyAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxEnergy());
	}
	else if (Attribute == GetIncomingDamageAttribute() || Attribute == GetIncomingHealAttribute())
	{
		NewValue = FMath::Max(0.0f, NewValue);
	}
}
//*******************************************************************输入钳制*******************************************************************//


//*******************************************************************结算*******************************************************************//
//把伤害与治疗入口结算到生命值，并广播死亡与落地通知
void UCleanSoftTissueBattleAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	UAbilitySystemComponent* AbilitySystemComponent = &Data.Target;
	const double MaxHpValue = GetResolvedMaxHP();

	//伤害入口：先扣护盾再扣生命，扣完立即清零避免重复结算
	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		const double DamageAmount = FMath::Max(0.0, static_cast<double>(Data.EvaluatedData.Magnitude));
		AbilitySystemComponent->SetNumericAttributeBase(GetIncomingDamageAttribute(), 0.0f);
		if (DamageAmount <= 0.0)
		{
			return;
		}

		const double ShieldBefore = GetShield();
		const double Absorbed = FMath::Min(ShieldBefore, DamageAmount);
		if (Absorbed > 0.0)
		{
			AbilitySystemComponent->SetNumericAttributeBase(GetShieldAttribute(), static_cast<float>(ShieldBefore - Absorbed));
		}

		const double HpLoss = FMath::Min(FMath::Max(0.0, GetHP()), DamageAmount - Absorbed);
		const double OldHP = GetHP();
		const double NewHP = MaxHpValue > 0.0 ? FMath::Clamp(OldHP - HpLoss, 0.0, MaxHpValue) : FMath::Max(0.0, OldHP - HpLoss);
		AbilitySystemComponent->SetNumericAttributeBase(GetHPAttribute(), static_cast<float>(NewHP));
		print_dev(Battle, Display,
			TEXT("UCleanSoftTissueBattleAttributeSet::PostGameplayEffectExecute damage=%.0f absorbed=%.0f hp=%.0f to=%.0f"),
			DamageAmount, Absorbed, OldHP, NewHP);

		OnDamageResolved.Broadcast(HpLoss, Absorbed);
		if (!bDeathBroadcast && OldHP > 0.0 && NewHP <= 0.0)
		{
			bDeathBroadcast = true;
			print(Battle, Display, TEXT("UCleanSoftTissueBattleAttributeSet::PostGameplayEffectExecute unit died"));
			OnUnitDied.Broadcast(this);
		}
		return;
	}

	//治疗入口：加满即止，结算后立即清零
	if (Data.EvaluatedData.Attribute == GetIncomingHealAttribute())
	{
		const double HealAmount = FMath::Max(0.0, static_cast<double>(Data.EvaluatedData.Magnitude));
		AbilitySystemComponent->SetNumericAttributeBase(GetIncomingHealAttribute(), 0.0f);
		if (HealAmount <= 0.0)
		{
			return;
		}

		const double OldHP = GetHP();
		const double NewHP = MaxHpValue > 0.0 ? FMath::Clamp(OldHP + HealAmount, 0.0, MaxHpValue) : (OldHP + HealAmount);
		AbilitySystemComponent->SetNumericAttributeBase(GetHPAttribute(), static_cast<float>(NewHP));
		print_dev(Battle, Display,
			TEXT("UCleanSoftTissueBattleAttributeSet::PostGameplayEffectExecute heal=%.0f hp=%.0f to=%.0f"),
			HealAmount, OldHP, NewHP);
		OnHealResolved.Broadcast(NewHP - OldHP);
		if (!bDeathBroadcast && OldHP > 0.0 && NewHP <= 0.0)
		{
			bDeathBroadcast = true;
			OnUnitDied.Broadcast(this);
		}
	}
}
//*******************************************************************结算*******************************************************************//
