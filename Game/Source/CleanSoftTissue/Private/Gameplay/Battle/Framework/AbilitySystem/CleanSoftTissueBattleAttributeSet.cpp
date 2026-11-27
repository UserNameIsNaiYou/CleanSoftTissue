#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"

#include "AbilitySystemComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "GameplayEffectExtension.h"

//钳制生命与伤害入口的输入值
void UCleanSoftTissueBattleAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	if (Attribute == GetHPAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHP());
	}
	else if (Attribute == GetIncomingDamageAttribute())
	{
		NewValue = FMath::Max(0.0f, NewValue);
	}
}

//将普通攻击伤害结算到生命值并广播单次死亡
void UCleanSoftTissueBattleAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	if (Data.EvaluatedData.Attribute != GetIncomingDamageAttribute())
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystemComponent = &Data.Target;
	const float Damage = FMath::Max(0.0f, Data.EvaluatedData.Magnitude);
	const float OldHP = GetHP();
	const float NewHP = FMath::Clamp(OldHP - Damage, 0.0f, GetMaxHP());
	AbilitySystemComponent->SetNumericAttributeBase(GetHPAttribute(), NewHP);
	print_dev(Battle, Display,
		TEXT("UCleanSoftTissueBattleAttributeSet::PostGameplayEffectExecute damage=%.0f hp=%.0f to=%.0f"),
		Damage, OldHP, NewHP);

	if (!bDeathBroadcast && OldHP > 0.0f && NewHP <= 0.0f)
	{
		bDeathBroadcast = true;
		print(Battle, Display,
			TEXT("UCleanSoftTissueBattleAttributeSet::PostGameplayEffectExecute unit died"));
		OnUnitDied.Broadcast(this);
	}
}
