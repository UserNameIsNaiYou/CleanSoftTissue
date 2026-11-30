#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Component/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"

//构造无Tick的极简战斗组件
UCleanSoftTissueBattleComponent::UCleanSoftTissueBattleComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

//销毁前解绑宿主动作委托, 卸载本局战斗GA并移除战中动态属性集
void UCleanSoftTissueBattleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CleanupBattleState();
	Super::EndPlay(EndPlayReason);
}

//组件直接销毁(含未BeginPlay的无头场景)时执行同样的幂等清理
void UCleanSoftTissueBattleComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	CleanupBattleState();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

//幂等回收宿主动作委托, 本局战斗GA与战中动态属性集
void UCleanSoftTissueBattleComponent::CleanupBattleState()
{
	if (ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
	{
		OwnerUnit->ClearActionHandler();
	}
	ClearBattleAbilities();

	//卸载仅战中挂载的动态资源属性集并清理ASC回合制GE与监听句柄, 保持Unit离开战斗后只保留通用面板属性集
	if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent())
	{
		AbilitySystemComponent->ClearAllTurnEffects();
		AbilitySystemComponent->ClearWatchedSignals();
		if (const UCleanSoftTissueBattleAttributeSet* BattleAttributeSet =
			AbilitySystemComponent->GetSet<UCleanSoftTissueBattleAttributeSet>())
		{
			AbilitySystemComponent->RemoveSpawnedAttribute(
				const_cast<UCleanSoftTissueBattleAttributeSet*>(BattleAttributeSet));
		}
	}
}

//初始化战斗阵营, 单位身份标签, 双属性集与ASC监听并按BattleSkillTags统一授技
bool UCleanSoftTissueBattleComponent::InitializeBattleUnit(EBattleTeam InBattleTeam, const FGameplayTag& InUnitTag,
	const FBattleUnitData& InUnitData, UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	if (!OwnerUnit || !AbilitySystemComponent || !InBattleFlowComponent
		|| InBattleTeam == EBattleTeam::Invalid || !InUnitTag.IsValid())
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::InitializeBattleUnit invalid parameters"));
		return false;
	}

	ClearBattleAbilities();
	BattleTeam = InBattleTeam;
	UnitTag = InUnitTag;
	BattleFlowComponent = InBattleFlowComponent;

	//无头测试或延迟BeginPlay挂载时显式保证ASC宿主信息就绪
	AbilitySystemComponent->InitAbilityActorInfo(OwnerUnit, OwnerUnit);
	OwnerUnit->SetUnitDisplayName(InUnitData.UnitName.ToString());

	if (!InitializeUnitAndBattleAttributes(InUnitData.Attributes))
	{
		return false;
	}

	//把战斗行动激活入口挂到宿主的通用委托插座上, Base层无需认识Battle组件
	OwnerUnit->SetActionHandler(FCleanSoftTissueUnitActionHandler::CreateUObject(
		this, &UCleanSoftTissueBattleComponent::TryActivateBattleAbilityByTag));

	//按FBattleUnitData携带的GameplayTag数组统一授技, GA授予后自行按需入队或订阅事件
	for (const FGameplayTag& SkillTag : InUnitData.BattleSkillTags)
	{
		if (!SkillTag.IsValid())
		{
			continue;
		}
		if (!GrantBattleAbility(SkillTag))
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::InitializeBattleUnit grant ability failed tag=%s"),
				*SkillTag.ToString());
			OwnerUnit->ClearActionHandler();
			ClearBattleAbilities();
			return false;
		}
	}
	return true;
}

//确保宿主ASC上的Unit面板属性集与Battle动态属性集就绪并写入初始数值
bool UCleanSoftTissueBattleComponent::InitializeUnitAndBattleAttributes(const FBattleAttributeValues& Attributes)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	if (!OwnerUnit || !AbilitySystemComponent)
	{
		return false;
	}

	UCleanSoftTissueUnitAttributeSet* UnitAttributeSet = OwnerUnit->GetUnitAttributeSet();
	if (!UnitAttributeSet)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::InitializeUnitAndBattleAttributes missing unit attribute set"));
		return false;
	}
	if (!AbilitySystemComponent->GetSet<UCleanSoftTissueUnitAttributeSet>())
	{
		AbilitySystemComponent->AddAttributeSetSubobject(UnitAttributeSet);
	}

	const bool bIsPetUnit = CleanSoftTissueBattleGameplayTags::IsPetUnitTag(UnitTag);
	const bool bFiniteAttributes = FMath::IsFinite(Attributes.Attack)
		&& FMath::IsFinite(Attributes.Defense)
		&& FMath::IsFinite(Attributes.MaxHp)
		&& FMath::IsFinite(Attributes.Speed);
	if (!bFiniteAttributes || (!bIsPetUnit && (Attributes.MaxHp <= 0.0 || Attributes.Speed <= 0.0)))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::InitializeUnitAndBattleAttributes invalid attributes"));
		return false;
	}

	UCleanSoftTissueBattleAttributeSet* BattleAttributeSet = const_cast<UCleanSoftTissueBattleAttributeSet*>(
		AbilitySystemComponent->GetSet<UCleanSoftTissueBattleAttributeSet>());
	if (!BattleAttributeSet)
	{
		BattleAttributeSet = NewObject<UCleanSoftTissueBattleAttributeSet>(OwnerUnit, TEXT("BattleAttributeSet"));
		if (!BattleAttributeSet)
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::InitializeUnitAndBattleAttributes create battle attribute set failed"));
			return false;
		}
		AbilitySystemComponent->AddAttributeSetSubobject(BattleAttributeSet);
	}
	BattleAttributeSet->ResetDeathBroadcast();

	//写入Base层Unit面板属性集(四维 + 六维六抗 + 增减伤修正)
	const double SafeMaxHp = FMath::Max(1.0, Attributes.MaxHp);
	const double SafeSpeed = FMath::Max(1.0, Attributes.Speed);
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetAttackAttribute(), static_cast<float>(Attributes.Attack));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetDefenseAttribute(), static_cast<float>(Attributes.Defense));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetMaxHPAttribute(), static_cast<float>(SafeMaxHp));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetSpeedAttribute(), static_cast<float>(SafeSpeed));

	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetCritAttribute(), static_cast<float>(Attributes.Crit));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetComboAttribute(), static_cast<float>(Attributes.Combo));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetDodgeAttribute(), static_cast<float>(Attributes.Dodge));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetCounterAttribute(), static_cast<float>(Attributes.Counter));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetStunAttribute(), static_cast<float>(Attributes.Stun));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetLifeStealAttribute(), static_cast<float>(Attributes.LifeSteal));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetAntiCritAttribute(), static_cast<float>(Attributes.AntiCrit));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetAntiComboAttribute(), static_cast<float>(Attributes.AntiCombo));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetAntiDodgeAttribute(), static_cast<float>(Attributes.AntiDodge));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetAntiCounterAttribute(), static_cast<float>(Attributes.AntiCounter));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetAntiStunAttribute(), static_cast<float>(Attributes.AntiStun));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetAntiLifeStealAttribute(), static_cast<float>(Attributes.AntiLifeSteal));

	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetCritDamageBonusAttribute(), static_cast<float>(Attributes.CritDamageBonus));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetCritDamageReductionAttribute(), static_cast<float>(Attributes.CritDamageReduction));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetFinalDamageBonusAttribute(), static_cast<float>(Attributes.FinalBonus));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetFinalDamageReductionAttribute(), static_cast<float>(Attributes.FinalReduction));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetPetDamageBonusAttribute(), static_cast<float>(Attributes.PetDamageBonus));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetPetDamageReductionAttribute(), static_cast<float>(Attributes.PetDamageReduction));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetHealBonusAttribute(), static_cast<float>(Attributes.HealBonus));

	//写入Battle层动态资源属性集(瞬态入口必须清零防止脏值残留)
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetHPAttribute(), static_cast<float>(SafeMaxHp));
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetShieldAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetMaxEnergyAttribute(),
		static_cast<float>(FMath::Max(1.0, Attributes.MaxEnergy)));
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetEnergyAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetIncomingDamageAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetIncomingHealAttribute(), 0.0f);

	//在ASC完成初始化后再挂接核心属性与状态Tag的三轨UI监听
	AbilitySystemComponent->WatchAttribute(UnitAttributeSet->GetMaxHPAttribute());
	AbilitySystemComponent->WatchAttribute(BattleAttributeSet->GetHPAttribute());
	AbilitySystemComponent->WatchAttribute(BattleAttributeSet->GetShieldAttribute());
	AbilitySystemComponent->WatchAttribute(BattleAttributeSet->GetEnergyAttribute());
	AbilitySystemComponent->WatchAttribute(BattleAttributeSet->GetMaxEnergyAttribute());
	AbilitySystemComponent->WatchGameplayTag(CleanSoftTissueBattleGameplayTags::BattleStateStunned);
	AbilitySystemComponent->WatchGameplayTag(CleanSoftTissueBattleGameplayTags::BattleStateBurn);
	return true;
}

//按SkillTag查单表DT_Skill并向宿主ASC授予对应GA, 授予后触发GA自主入队或事件订阅
bool UCleanSoftTissueBattleComponent::GrantBattleAbility(const FGameplayTag& SkillTag)
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get();
	if (!AbilitySystemComponent || !FlowComponent || !SkillTag.IsValid())
	{
		return false;
	}
	if (BattleAbilityHandlesByTag.Contains(SkillTag))
	{
		return true;
	}

	TSubclassOf<UCleanSoftTissueBattleGA> AbilityClass = CleanSoftTissueBattleHelper::ResolveAbilityClassForSkill(
		FlowComponent, SkillTag);
	if (!AbilityClass || AbilityClass->HasAnyClassFlags(CLASS_Abstract))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::GrantBattleAbility missing GA class for tag=%s"),
			*SkillTag.ToString());
		return false;
	}

	FGameplayAbilitySpec AbilitySpec(AbilityClass, 1);
	AbilitySpec.GetDynamicSpecSourceTags().AddTag(SkillTag);
	const FGameplayAbilitySpecHandle AbilityHandle = AbilitySystemComponent->GiveAbility(AbilitySpec);
	FGameplayAbilitySpec* GrantedSpec = AbilitySystemComponent->FindAbilitySpecFromHandle(AbilityHandle);
	UCleanSoftTissueBattleGA* ActionAbility = GrantedSpec
		? Cast<UCleanSoftTissueBattleGA>(GrantedSpec->GetPrimaryInstance()) : nullptr;
	if (!AbilityHandle.IsValid() || !ActionAbility)
	{
		if (AbilityHandle.IsValid())
		{
			AbilitySystemComponent->CancelAbilityHandle(AbilityHandle);
			AbilitySystemComponent->ClearAbility(AbilityHandle);
		}
		return false;
	}

	//先登记句柄表再触发GA初始化回调, 确保GA在初始化内按需入队或查表时句柄已就绪
	BattleAbilityHandlesByTag.Add(SkillTag, AbilityHandle);
	ActionAbility->OnBattleAbilityGranted(SkillTag, FlowComponent, this);
	return true;
}

//按记录的句柄定向取消并清除本局授予的全部战斗GA, 不影响非战斗ASC状态
void UCleanSoftTissueBattleComponent::ClearBattleAbilities()
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();

	TArray<FGameplayAbilitySpecHandle> HandlesToRemove;
	HandlesToRemove.Reserve(BattleAbilityHandlesByTag.Num());
	for (const TPair<FGameplayTag, FGameplayAbilitySpecHandle>& HandleEntry : BattleAbilityHandlesByTag)
	{
		HandlesToRemove.Add(HandleEntry.Value);
	}
	BattleAbilityHandlesByTag.Reset();
	if (!AbilitySystemComponent)
	{
		return;
	}

	for (const FGameplayAbilitySpecHandle& AbilityHandle : HandlesToRemove)
	{
		if (!AbilityHandle.IsValid())
		{
			continue;
		}
		AbilitySystemComponent->CancelAbilityHandle(AbilityHandle);
		AbilitySystemComponent->ClearAbility(AbilityHandle);
	}
}

//判断本单位本局是否已授予指定SkillTag的战斗GA
bool UCleanSoftTissueBattleComponent::HasBattleAbility(const FGameplayTag& SkillTag) const
{
	return SkillTag.IsValid() && BattleAbilityHandlesByTag.Contains(SkillTag);
}

//按SkillTag以O(1)查找句柄并通过宿主ASC激活对应战斗GA
bool UCleanSoftTissueBattleComponent::TryActivateBattleAbilityByTag(const FGameplayTag& ActionTag)
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	const FGameplayAbilitySpecHandle* AbilityHandle = BattleAbilityHandlesByTag.Find(ActionTag);
	if (!AbilitySystemComponent || !AbilityHandle || !AbilityHandle->IsValid())
	{
		print_dev(Battle, Warning, TEXT("UCleanSoftTissueBattleComponent::TryActivateBattleAbilityByTag missing handle tag=%s"),
			*ActionTag.ToString());
		return false;
	}
	return AbilitySystemComponent->TryActivateAbility(*AbilityHandle, false);
}

//按宿主当前速度把指定ActionTag排入战斗流程行动队列
bool UCleanSoftTissueBattleComponent::QueueActionBySpeed(const FGameplayTag& ActionTag)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get();
	if (!OwnerUnit || !AbilitySystemComponent || !FlowComponent || BattleTeam == EBattleTeam::Invalid || !ActionTag.IsValid())
	{
		return false;
	}

	const float CurrentHp = AbilitySystemComponent->GetNumericAttribute(UCleanSoftTissueBattleAttributeSet::GetHPAttribute());
	const float CurrentSpeed = AbilitySystemComponent->GetNumericAttribute(UCleanSoftTissueUnitAttributeSet::GetSpeedAttribute());
	if (CurrentHp <= 0.0f || !FMath::IsFinite(CurrentSpeed) || CurrentSpeed <= 0.0f)
	{
		return false;
	}
	return FlowComponent->AddActionQueue(BattleTeam, OwnerUnit, ActionTag, false, CurrentSpeed);
}

//以立即出手方式把指定ActionTag插入战斗流程行动队列
bool UCleanSoftTissueBattleComponent::QueueImmediateAction(const FGameplayTag& ActionTag)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get();
	if (!OwnerUnit || !FlowComponent || BattleTeam == EBattleTeam::Invalid || !ActionTag.IsValid())
	{
		return false;
	}
	return FlowComponent->AddActionQueue(BattleTeam, OwnerUnit, ActionTag, true, 0.0f);
}

//通知战斗流程组件本单位指定ActionTag已执行完毕
void UCleanSoftTissueBattleComponent::NotifyActionFinished(const FGameplayTag& ActionTag)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get();
	if (!OwnerUnit || !FlowComponent || BattleTeam == EBattleTeam::Invalid || !ActionTag.IsValid())
	{
		return;
	}
	FlowComponent->BattleActionFinished(BattleTeam, OwnerUnit, ActionTag);
}

//获取宿主通用Unit实体
ACleanSoftTissueUnit* UCleanSoftTissueBattleComponent::GetOwnerUnit() const
{
	return Cast<ACleanSoftTissueUnit>(GetOwner());
}

//获取宿主通用ASC
UCleanSoftTissueAbilitySystemComponent* UCleanSoftTissueBattleComponent::GetAbilitySystemComponent() const
{
	const ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	return OwnerUnit ? OwnerUnit->GetUnitAbilitySystemComponent() : nullptr;
}

//获取所属战斗流程组件
UCleanSoftTissueBattleFlowComponent* UCleanSoftTissueBattleComponent::GetBattleFlowComponent() const
{
	return BattleFlowComponent.Get();
}

//获取所属战斗阵营
EBattleTeam UCleanSoftTissueBattleComponent::GetBattleTeam() const
{
	return BattleTeam;
}

//获取本单位在BattleFlowComponent中的身份标签
FGameplayTag UCleanSoftTissueBattleComponent::GetUnitTag() const
{
	return UnitTag;
}
