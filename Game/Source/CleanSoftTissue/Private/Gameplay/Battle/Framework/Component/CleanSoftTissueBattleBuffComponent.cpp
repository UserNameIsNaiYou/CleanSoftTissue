#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleBuffComponent.h"

#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Component/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleBuffStatGE.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleSkillSubsystem.h"

namespace
{
	//属性标签到Base层Unit面板属性定义的映射
	struct FBuffAttributeTagBinding
	{
		FGameplayTag Tag; //属性标签
		FGameplayAttribute Attribute; //对应面板属性定义
	};

	//进程内唯一的属性标签绑定表
	const TArray<FBuffAttributeTagBinding>& GetBuffAttributeTagBindings()
	{
		using namespace CleanSoftTissueBattleGameplayTags;
		static const TArray<FBuffAttributeTagBinding> Bindings = {
			{ StatAttack, UCleanSoftTissueUnitAttributeSet::GetAttackAttribute() },
			{ StatDefense, UCleanSoftTissueUnitAttributeSet::GetDefenseAttribute() },
			{ StatMaxHP, UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute() },
			{ StatSpeed, UCleanSoftTissueUnitAttributeSet::GetSpeedAttribute() },
			{ StatCrit, UCleanSoftTissueUnitAttributeSet::GetCritAttribute() },
			{ StatCombo, UCleanSoftTissueUnitAttributeSet::GetComboAttribute() },
			{ StatDodge, UCleanSoftTissueUnitAttributeSet::GetDodgeAttribute() },
			{ StatCounter, UCleanSoftTissueUnitAttributeSet::GetCounterAttribute() },
			{ StatStun, UCleanSoftTissueUnitAttributeSet::GetStunAttribute() },
			{ StatLifeSteal, UCleanSoftTissueUnitAttributeSet::GetLifeStealAttribute() },
			{ StatAntiCrit, UCleanSoftTissueUnitAttributeSet::GetAntiCritAttribute() },
			{ StatAntiCombo, UCleanSoftTissueUnitAttributeSet::GetAntiComboAttribute() },
			{ StatAntiDodge, UCleanSoftTissueUnitAttributeSet::GetAntiDodgeAttribute() },
			{ StatAntiCounter, UCleanSoftTissueUnitAttributeSet::GetAntiCounterAttribute() },
			{ StatAntiStun, UCleanSoftTissueUnitAttributeSet::GetAntiStunAttribute() },
			{ StatAntiLifeSteal, UCleanSoftTissueUnitAttributeSet::GetAntiLifeStealAttribute() },
			{ StatCritDamageBonus, UCleanSoftTissueUnitAttributeSet::GetCritDamageBonusAttribute() },
			{ StatCritDamageReduction, UCleanSoftTissueUnitAttributeSet::GetCritDamageReductionAttribute() },
			{ StatFinalDamageBonus, UCleanSoftTissueUnitAttributeSet::GetFinalDamageBonusAttribute() },
			{ StatFinalDamageReduction, UCleanSoftTissueUnitAttributeSet::GetFinalDamageReductionAttribute() },
			{ StatPetDamageBonus, UCleanSoftTissueUnitAttributeSet::GetPetDamageBonusAttribute() },
			{ StatPetDamageReduction, UCleanSoftTissueUnitAttributeSet::GetPetDamageReductionAttribute() },
			{ StatHealBonus, UCleanSoftTissueUnitAttributeSet::GetHealBonusAttribute() },
		};
		return Bindings;
	}

	//按属性标签查找Unit面板属性定义
	FGameplayAttribute FindUnitAttributeByTag(const FGameplayTag& AttributeTag)
	{
		if (!AttributeTag.IsValid())
		{
			return FGameplayAttribute();
		}
		for (const FBuffAttributeTagBinding& Binding : GetBuffAttributeTagBindings())
		{
			if (Binding.Tag == AttributeTag)
			{
				return Binding.Attribute;
			}
		}
		return FGameplayAttribute();
	}
}

//构造无Tick的回合制Buff组件
UCleanSoftTissueBattleBuffComponent::UCleanSoftTissueBattleBuffComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

//销毁前解绑流程与死亡委托并卸载全部Buff GE
void UCleanSoftTissueBattleBuffComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindLifecycleDelegates();
	ClearBattleBuffs();
	Super::EndPlay(EndPlayReason);
}

//组件直接销毁(含未BeginPlay的无头场景)时执行同样的幂等清理
void UCleanSoftTissueBattleBuffComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	UnbindLifecycleDelegates();
	ClearBattleBuffs();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

//绑定战斗流程回合推进与宿主死亡通知
void UCleanSoftTissueBattleBuffComponent::Initialize(UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent)
{
	UnbindLifecycleDelegates();
	ClearBattleBuffs();
	BattleFlowComponent = InBattleFlowComponent;
	if (InBattleFlowComponent)
	{
		InBattleFlowComponent->OnBattleRoundChanged.AddDynamic(
			this, &UCleanSoftTissueBattleBuffComponent::HandleRoundChanged);
	}
	if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent())
	{
		if (const UCleanSoftTissueBattleAttributeSet* BattleAttributeSet =
			AbilitySystemComponent->GetSet<UCleanSoftTissueBattleAttributeSet>())
		{
			const_cast<UCleanSoftTissueBattleAttributeSet*>(BattleAttributeSet)->OnUnitDied.AddUObject(
				this, &UCleanSoftTissueBattleBuffComponent::HandleUnitDied);
		}
	}
}

//施加一条Buff, 同BuffID按刷新策略与叠层上限合并
bool UCleanSoftTissueBattleBuffComponent::ApplyBuff(const FBattleBuffInstance& BuffInstance)
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	if (BuffInstance.BuffId == 0 || !AbilitySystemComponent)
	{
		return false;
	}

	FBattleBuffInstance IncomingBuff = BuffInstance;
	if (IncomingBuff.StackCount < 1)
	{
		IncomingBuff.StackCount = 1;
	}

	//叠层与刷新: 属性幅度按总层数重算, 始终保持单份GE句柄防止泄漏
	if (FBattleBuffInstance* ExistingBuff = ActiveBuffs.Find(IncomingBuff.BuffId))
	{
		if (IncomingBuff.RefreshPolicy == EBattleBuffRefreshPolicy::IgnoreIfPresent)
		{
			return true;
		}

		const int32 EffectiveMaxStacks = FMath::Max(1, ExistingBuff->MaxStacks);
		const bool bCanStack = IncomingBuff.RefreshPolicy == EBattleBuffRefreshPolicy::StackAndRefresh
			&& ExistingBuff->StackCount < EffectiveMaxStacks;
		if (bCanStack)
		{
			RemoveBuffEffect(*ExistingBuff);
			ExistingBuff->StackCount = FMath::Min(ExistingBuff->StackCount + 1, EffectiveMaxStacks);
			ExistingBuff->Magnitude = IncomingBuff.Magnitude;
			ExistingBuff->ModifierOp = IncomingBuff.ModifierOp;
			ExistingBuff->StatTag = IncomingBuff.StatTag;
			ExistingBuff->StateTag = IncomingBuff.StateTag;
			ExistingBuff->ActiveEffectHandle = ApplyStatBuffEffect(*ExistingBuff);
		}

		if (ExistingBuff->RemainingCount != CleanSoftTissueBattleRule::PermanentBuffDuration)
		{
			ExistingBuff->RemainingCount = FMath::Max(ExistingBuff->RemainingCount, IncomingBuff.RemainingCount);
			if (IncomingBuff.bExtendDurationIfPresent)
			{
				++ExistingBuff->RemainingCount;
			}
		}
		ExistingBuff->SourceTeam = IncomingBuff.SourceTeam;
		return true;
	}

	FBattleBuffInstance NewBuff = IncomingBuff;
	NewBuff.ActiveEffectHandle = ApplyStatBuffEffect(NewBuff);
	if (NewBuff.ActiveEffectHandle.IsValid() || (!NewBuff.StatTag.IsValid() && !NewBuff.StateTag.IsValid()))
	{
		ActiveBuffs.Add(NewBuff.BuffId, NewBuff);
		return true;
	}
	print(Battle, Warning, TEXT("UCleanSoftTissueBattleBuffComponent::ApplyBuff failed buffId=%d"), BuffInstance.BuffId);
	return false;
}

//按BuffID移除一条Buff并卸载其GE
bool UCleanSoftTissueBattleBuffComponent::RemoveBuff(int32 BuffId)
{
	FBattleBuffInstance* ExistingBuff = ActiveBuffs.Find(BuffId);
	if (!ExistingBuff)
	{
		return false;
	}
	RemoveBuffEffect(*ExistingBuff);
	ActiveBuffs.Remove(BuffId);
	return true;
}

//读取指定Buff的运行时实例
const FBattleBuffInstance* UCleanSoftTissueBattleBuffComponent::FindBuff(int32 BuffId) const
{
	return ActiveBuffs.Find(BuffId);
}

//推进Buff寿命: 扣减到期条目并收集本次应当结算的持续效果
void UCleanSoftTissueBattleBuffComponent::AdvanceBuffTimers(EBattleBuffTickTiming Timing,
	TArray<FBattleBuffInstance>& OutDueDots)
{
	TArray<int32> ExpiredBuffIds;
	for (TPair<int32, FBattleBuffInstance>& BuffEntry : ActiveBuffs)
	{
		FBattleBuffInstance& BuffInstance = BuffEntry.Value;
		if (BuffInstance.TickTiming != Timing)
		{
			continue;
		}
		if (BuffInstance.bIsDot)
		{
			OutDueDots.Add(BuffInstance);
		}
		if (BuffInstance.RemainingCount != CleanSoftTissueBattleRule::PermanentBuffDuration
			&& BuffInstance.RemainingCount > 0)
		{
			--BuffInstance.RemainingCount;
			if (BuffInstance.RemainingCount <= 0)
			{
				ExpiredBuffIds.Add(BuffInstance.BuffId);
			}
		}
	}
	for (const int32 ExpiredBuffId : ExpiredBuffIds)
	{
		RemoveBuff(ExpiredBuffId);
	}
}

//消耗一层指定状态Buff
bool UCleanSoftTissueBattleBuffComponent::ConsumeStateBuff(const FGameplayTag& StateTag)
{
	if (!StateTag.IsValid())
	{
		return false;
	}
	for (TPair<int32, FBattleBuffInstance>& BuffEntry : ActiveBuffs)
	{
		FBattleBuffInstance& BuffInstance = BuffEntry.Value;
		if (BuffInstance.StateTag != StateTag)
		{
			continue;
		}
		if (BuffInstance.RemainingCount > 1
			&& BuffInstance.RemainingCount != CleanSoftTissueBattleRule::PermanentBuffDuration)
		{
			--BuffInstance.RemainingCount;
		}
		else
		{
			RemoveBuff(BuffInstance.BuffId);
		}
		return true;
	}
	return false;
}

//判断宿主ASC是否持有指定状态标签
bool UCleanSoftTissueBattleBuffComponent::HasStateTag(const FGameplayTag& StateTag) const
{
	const UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	return AbilitySystemComponent && StateTag.IsValid() && AbilitySystemComponent->HasMatchingGameplayTag(StateTag);
}

//清理本场战斗残留的全部Buff与GE
void UCleanSoftTissueBattleBuffComponent::ClearBattleBuffs()
{
	for (TPair<int32, FBattleBuffInstance>& BuffEntry : ActiveBuffs)
	{
		RemoveBuffEffect(BuffEntry.Value);
	}
	ActiveBuffs.Reset();
}

//获取宿主通用Unit实体
ACleanSoftTissueUnit* UCleanSoftTissueBattleBuffComponent::GetOwnerUnit() const
{
	return Cast<ACleanSoftTissueUnit>(GetOwner());
}

//获取宿主通用ASC
UCleanSoftTissueAbilitySystemComponent* UCleanSoftTissueBattleBuffComponent::GetAbilitySystemComponent() const
{
	const ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	return OwnerUnit ? OwnerUnit->GetUnitAbilitySystemComponent() : nullptr;
}

//响应流程回合推进: 执行RoundStart阶段Buff递减与DoT结算
void UCleanSoftTissueBattleBuffComponent::HandleRoundChanged(int32 NewRound, int32 MaxRound)
{
	if (NewRound <= 1)
	{
		return;
	}

	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueBattleSkillSubsystem* SkillSubsystem = UCleanSoftTissueBattleSkillSubsystem::Get(this);
	if (!OwnerUnit || !SkillSubsystem || !SkillSubsystem->IsUnitAlive(OwnerUnit))
	{
		return;
	}

	TArray<FBattleBuffInstance> DueDots;
	AdvanceBuffTimers(EBattleBuffTickTiming::RoundStart, DueDots);
	for (const FBattleBuffInstance& DotBuff : DueDots)
	{
		SkillSubsystem->ApplyDotInstance(OwnerUnit, DotBuff);
		if (!SkillSubsystem->IsUnitAlive(OwnerUnit))
		{
			break;
		}
	}
}

//响应宿主死亡通知: 清理残留Buff
void UCleanSoftTissueBattleBuffComponent::HandleUnitDied(UCleanSoftTissueBattleAttributeSet* DeadAttributeSet)
{
	ClearBattleBuffs();
}

//解绑流程与属性集委托
void UCleanSoftTissueBattleBuffComponent::UnbindLifecycleDelegates()
{
	if (UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get())
	{
		FlowComponent->OnBattleRoundChanged.RemoveDynamic(
			this, &UCleanSoftTissueBattleBuffComponent::HandleRoundChanged);
	}
	if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent())
	{
		if (const UCleanSoftTissueBattleAttributeSet* BattleAttributeSet =
			AbilitySystemComponent->GetSet<UCleanSoftTissueBattleAttributeSet>())
		{
			const_cast<UCleanSoftTissueBattleAttributeSet*>(BattleAttributeSet)->OnUnitDied.RemoveAll(this);
		}
	}
}

//把一条Infinite属性增减益GE挂到宿主ASC
FActiveGameplayEffectHandle UCleanSoftTissueBattleBuffComponent::ApplyStatBuffEffect(
	const FBattleBuffInstance& BuffInstance)
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	const FGameplayAttribute StatAttribute = FindUnitAttributeByTag(BuffInstance.StatTag);
	const bool bHasStat = StatAttribute.IsValid();
	if (!AbilitySystemComponent || (!bHasStat && !BuffInstance.StateTag.IsValid()))
	{
		return FActiveGameplayEffectHandle();
	}

	//优先选用配置中显式指定的GE子类(非通用模板时), 否则按属性动态创建常驻Buff GE模板
	UGameplayEffect* StatBuffEffect = nullptr;
	if (BuffInstance.GameplayEffectClass
		&& BuffInstance.GameplayEffectClass != UCleanSoftTissueBattleBuffStatGE::StaticClass())
	{
		StatBuffEffect = BuffInstance.GameplayEffectClass->GetDefaultObject<UGameplayEffect>();
	}
	if (!StatBuffEffect)
	{
		StatBuffEffect = bHasStat
			? UCleanSoftTissueBattleBuffStatGE::GetOrCreateStatBuffEffect(StatAttribute)
			: GetMutableDefault<UCleanSoftTissueBattleBuffStatGE>();
	}
	if (!StatBuffEffect)
	{
		return FActiveGameplayEffectHandle();
	}

	FGameplayEffectContextHandle EffectContext = AbilitySystemComponent->MakeEffectContext();
	EffectContext.AddSourceObject(GetOwnerUnit());
	FGameplayEffectSpec BuffSpec(StatBuffEffect, EffectContext, 1.0f);

	//万分比口径按基础面板值折算成固定增量, 避免多个同类Buff相互叠乘导致顺序敏感
	const double BaseStatValue = bHasStat
		? static_cast<double>(AbilitySystemComponent->GetNumericAttributeBase(StatAttribute))
		: 0.0;
	const double SingleStackMagnitude = BuffInstance.ModifierOp == EBattleModifierOp::AddFlat
		? BuffInstance.Magnitude
		: BaseStatValue * BuffInstance.Magnitude / CleanSoftTissueBattleRule::BasisPointScale;
	const double AppliedMagnitude = SingleStackMagnitude * FMath::Max(1, BuffInstance.StackCount);
	BuffSpec.SetSetByCallerMagnitude(CleanSoftTissueBattleGameplayTags::DataBuffMagnitude,
		static_cast<float>(AppliedMagnitude));
	if (BuffInstance.StateTag.IsValid())
	{
		BuffSpec.DynamicGrantedTags.AddTag(BuffInstance.StateTag);
	}
	const FActiveGameplayEffectHandle AppliedHandle = AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(BuffSpec);
	print_dev(Battle, Display,
		TEXT("UCleanSoftTissueBattleBuffComponent::ApplyStatBuffEffect buffId=%d stat=%s op=%d magnitude=%.4f applied=%d"),
		BuffInstance.BuffId, *BuffInstance.StatTag.ToString(), static_cast<int32>(BuffInstance.ModifierOp),
		AppliedMagnitude, AppliedHandle.IsValid() ? 1 : 0);
	return AppliedHandle;
}

//卸载Buff实例持有的GE句柄
void UCleanSoftTissueBattleBuffComponent::RemoveBuffEffect(FBattleBuffInstance& BuffInstance)
{
	if (!BuffInstance.ActiveEffectHandle.IsValid())
	{
		return;
	}
	if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent())
	{
		AbilitySystemComponent->RemoveActiveGameplayEffect(BuffInstance.ActiveEffectHandle);
	}
	BuffInstance.ActiveEffectHandle.Invalidate();
}
