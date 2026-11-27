#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"

//构造无Tick的战斗组件
UCleanSoftTissueBattleComponent::UCleanSoftTissueBattleComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

//销毁前解绑死亡委托, 清空宿主动作委托并清除本战斗授予的技能
void UCleanSoftTissueBattleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AttributeSet)
	{
		AttributeSet->OnUnitDied.RemoveAll(this);
	}
	if (ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
	{
		OwnerUnit->ClearActionHandler();
	}
	ClearBattleAbilities();
	Super::EndPlay(EndPlayReason);
}

//在宿主Unit默认ASC上挂载战斗属性集并绑定死亡通知
bool UCleanSoftTissueBattleComponent::EnsureBattleAttributeSetReady()
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	if (!OwnerUnit || !AbilitySystemComponent)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::EnsureBattleAttributeSetReady missing owner unit or ability system component"));
		return false;
	}

	//战斗组件在无头测试或延迟BeginPlay场景下挂载时, 显式保证ASC宿主信息已就绪
	AbilitySystemComponent->InitAbilityActorInfo(OwnerUnit, OwnerUnit);

	if (!AttributeSet)
	{
		AttributeSet = NewObject<UCleanSoftTissueBattleAttributeSet>(OwnerUnit, TEXT("BattleAttributeSet"));
		if (!AttributeSet)
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::EnsureBattleAttributeSetReady create attribute set failed"));
			return false;
		}
		AbilitySystemComponent->AddAttributeSetSubobject(AttributeSet.Get());
		AttributeSet->OnUnitDied.AddUObject(this, &UCleanSoftTissueBattleComponent::HandleUnitDied);
	}
	return true;
}

//初始化战斗阵营, 属性, 技能, 外观, 结算权与初始普攻入队
bool UCleanSoftTissueBattleComponent::InitializeBattleUnit(EBattleTeam Faction, const FBattleTeamData& SideInput,
	UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent,
	const TArray<TSubclassOf<UCleanSoftTissueBattleGA>>& InDefaultBattleAbilities,
	bool bInTriggersBattleSettlementOnDeath)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	if (!OwnerUnit || !InBattleFlowComponent || Faction == EBattleTeam::Invalid)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::InitializeBattleUnit invalid parameters"));
		return false;
	}

	if (!EnsureBattleAttributeSetReady())
	{
		return false;
	}

	BattleFaction = Faction;
	BattleFlowComponent = InBattleFlowComponent;
	bTriggersBattleSettlementOnDeath = bInTriggersBattleSettlementOnDeath;

	//把战斗行动的执行入口挂到宿主的通用委托插座上, Base层无需认识Battle组件
	OwnerUnit->SetActionHandler(FCleanSoftTissueUnitActionHandler::CreateUObject(
		this, &UCleanSoftTissueBattleComponent::TryActivateBattleAbilityByTag));

	OwnerUnit->SetUnitDisplayName(SideInput.UnitName.ToString());
	//外观加载失败或无总表时允许继续跑纯逻辑战斗, 避免无头测试依赖视觉资产
	OwnerUnit->ApplySpineByTag(SideInput.CharacterTag);

	if (!InitAttributes(SideInput.Attributes)
		|| !LearnBattleAbilities(InBattleFlowComponent, InDefaultBattleAbilities)
		|| !QueueInitialBattleAction())
	{
		//初始化失败时回收已绑定的动作委托, 避免流程继续把行动投递到半初始化的战斗组件
		OwnerUnit->ClearActionHandler();
		return false;
	}
	return true;
}

//将战斗输入写入战斗单位属性集
bool UCleanSoftTissueBattleComponent::InitAttributes(const FBattleAttributeValues& Attributes)
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	if (!AbilitySystemComponent || !AttributeSet)
	{
		return false;
	}

	const bool bFiniteAttributes = FMath::IsFinite(Attributes.Attack)
		&& FMath::IsFinite(Attributes.Defense)
		&& FMath::IsFinite(Attributes.MaxHp)
		&& FMath::IsFinite(Attributes.Speed)
		&& FMath::IsFinite(Attributes.FinalBonus)
		&& FMath::IsFinite(Attributes.FinalReduction);
	if (!bFiniteAttributes || Attributes.MaxHp <= 0.0 || Attributes.Speed <= 0.0)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::InitAttributes invalid attributes"));
		return false;
	}

	AbilitySystemComponent->SetNumericAttributeBase(AttributeSet->GetAttackAttribute(), static_cast<float>(Attributes.Attack));
	AbilitySystemComponent->SetNumericAttributeBase(AttributeSet->GetDefenseAttribute(), static_cast<float>(Attributes.Defense));
	AbilitySystemComponent->SetNumericAttributeBase(AttributeSet->GetMaxHPAttribute(), static_cast<float>(Attributes.MaxHp));
	AbilitySystemComponent->SetNumericAttributeBase(AttributeSet->GetHPAttribute(), static_cast<float>(Attributes.MaxHp));
	AbilitySystemComponent->SetNumericAttributeBase(AttributeSet->GetSpeedAttribute(), static_cast<float>(Attributes.Speed));
	AbilitySystemComponent->SetNumericAttributeBase(AttributeSet->GetFinalDamageBonusAttribute(), static_cast<float>(Attributes.FinalBonus));
	AbilitySystemComponent->SetNumericAttributeBase(AttributeSet->GetFinalDamageReductionAttribute(), static_cast<float>(Attributes.FinalReduction));
	AbilitySystemComponent->SetNumericAttributeBase(AttributeSet->GetIncomingDamageAttribute(), 0.0f);
	return true;
}

//按配置授予战斗技能, 并为每个实例生成带阵营的实例标签
bool UCleanSoftTissueBattleComponent::LearnBattleAbilities(UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent,
	const TArray<TSubclassOf<UCleanSoftTissueBattleGA>>& InDefaultBattleAbilities)
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	if (!AbilitySystemComponent || !InBattleFlowComponent || BattleFaction == EBattleTeam::Invalid)
	{
		return false;
	}

	ClearBattleAbilities();
	TSet<FGameplayTag> GrantedActionTags;
	bool bHasAttackAbility = false;
	bool bHasDeathAbility = false;

	for (const TSubclassOf<UCleanSoftTissueBattleGA>& AbilityClass : InDefaultBattleAbilities)
	{
		if (!AbilityClass || AbilityClass->HasAnyClassFlags(CLASS_Abstract))
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::LearnBattleAbilities invalid ability class"));
			ClearBattleAbilities();
			return false;
		}

		const UCleanSoftTissueBattleGA* AbilityDefault = AbilityClass->GetDefaultObject<UCleanSoftTissueBattleGA>();
		const FGameplayTag BaseActionTag = AbilityDefault ? AbilityDefault->GetBaseActionTag() : FGameplayTag();
		const FGameplayTag InstanceActionTag = CleanSoftTissueBattleGameplayTags::MakeActionTag(BattleFaction, BaseActionTag);
		if (!InstanceActionTag.IsValid() || GrantedActionTags.Contains(InstanceActionTag)
			|| BattleAbilityHandlesByTag.Contains(InstanceActionTag))
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::LearnBattleAbilities invalid or duplicate action tag"));
			ClearBattleAbilities();
			return false;
		}

		//直接使用宿主ASC原生授技接口, 实例动态标签由战斗组件自己维护
		FGameplayAbilitySpec AbilitySpec(AbilityClass, 1);
		AbilitySpec.GetDynamicSpecSourceTags().AddTag(InstanceActionTag);
		const FGameplayAbilitySpecHandle AbilityHandle = AbilitySystemComponent->GiveAbility(AbilitySpec);
		FGameplayAbilitySpec* GrantedSpec = AbilitySystemComponent->FindAbilitySpecFromHandle(AbilityHandle);
		UCleanSoftTissueBattleGA* ActionAbility = GrantedSpec
			? Cast<UCleanSoftTissueBattleGA>(GrantedSpec->GetPrimaryInstance()) : nullptr;
		if (!AbilityHandle.IsValid() || !ActionAbility)
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::LearnBattleAbilities ability grant failed"));
			//已授予但拿不到战斗实例时先回收该句柄, 避免残留无效条目
			if (AbilityHandle.IsValid())
			{
				AbilitySystemComponent->CancelAbilityHandle(AbilityHandle);
				AbilitySystemComponent->ClearAbility(AbilityHandle);
			}
			ClearBattleAbilities();
			return false;
		}

		ActionAbility->InitializeBattleAction(BaseActionTag, InstanceActionTag, InBattleFlowComponent, this);
		GrantedActionTags.Add(InstanceActionTag);
		BattleAbilityHandlesByTag.Add(InstanceActionTag, AbilityHandle);
		bHasAttackAbility |= CleanSoftTissueBattleGameplayTags::IsAttackTag(InstanceActionTag);
		bHasDeathAbility |= CleanSoftTissueBattleGameplayTags::IsDeathTag(InstanceActionTag);
	}

	if (!bHasAttackAbility || !bHasDeathAbility)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::LearnBattleAbilities requires normal attack and death abilities"));
		ClearBattleAbilities();
		return false;
	}
	return true;
}

//把自己的初始普通攻击按当前速度加入行动队列
bool UCleanSoftTissueBattleComponent::QueueInitialBattleAction()
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get();
	const FGameplayTag AttackTag = CleanSoftTissueBattleGameplayTags::GetAttackTag(BattleFaction);
	const float ActionSpeed = GetSpeed();
	if (!OwnerUnit || !FlowComponent || !AttackTag.IsValid() || !FMath::IsFinite(ActionSpeed) || ActionSpeed <= 0.0f)
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::QueueInitialBattleAction invalid unit, flow, tag or speed"));
		return false;
	}

	//剩余时间由流程组件按一回合路程与当前速度统一换算, 速度越快越早出手
	if (!FlowComponent->AddActionQueue(BattleFaction, OwnerUnit, AttackTag, false, ActionSpeed))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::QueueInitialBattleAction enqueue failed"));
		return false;
	}
	return true;
}

//按实例行动标签O(1)查找句柄并通过宿主ASC激活战斗GA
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

//按记录的句柄定向取消并清除本战斗授予的技能, 保留其他玩法授予的技能
void UCleanSoftTissueBattleComponent::ClearBattleAbilities()
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();

	//先整体搬走句柄表再逐个回收, 避免清除过程中再次进入本函数改写容器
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

//获取宿主通用Unit实体
ACleanSoftTissueUnit* UCleanSoftTissueBattleComponent::GetOwnerUnit() const
{
	return Cast<ACleanSoftTissueUnit>(GetOwner());
}

//获取所属战斗流程组件
UCleanSoftTissueBattleFlowComponent* UCleanSoftTissueBattleComponent::GetBattleFlowComponent() const
{
	return BattleFlowComponent.Get();
}

//获取宿主Unit默认持有的通用技能系统组件
UCleanSoftTissueAbilitySystemComponent* UCleanSoftTissueBattleComponent::GetAbilitySystemComponent() const
{
	const ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	return OwnerUnit ? OwnerUnit->GetUnitAbilitySystemComponent() : nullptr;
}

//获取战斗属性集
UCleanSoftTissueBattleAttributeSet* UCleanSoftTissueBattleComponent::GetAttributeSet() const
{
	return AttributeSet;
}

//读取包含Modifier影响的当前速度
float UCleanSoftTissueBattleComponent::GetSpeed() const
{
	const UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	return AbilitySystemComponent && AttributeSet
		? AbilitySystemComponent->GetAttributeValue(AttributeSet->GetSpeedAttribute())
		: 0.0f;
}

//读取当前生命值
double UCleanSoftTissueBattleComponent::GetHP() const
{
	const UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	return AbilitySystemComponent && AttributeSet
		? AbilitySystemComponent->GetAttributeValue(AttributeSet->GetHPAttribute())
		: 0.0;
}

//读取最大生命值
double UCleanSoftTissueBattleComponent::GetMaxHP() const
{
	const UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	return AbilitySystemComponent && AttributeSet
		? AbilitySystemComponent->GetAttributeValue(AttributeSet->GetMaxHPAttribute())
		: 0.0;
}

//读取当前攻击力
double UCleanSoftTissueBattleComponent::GetAttack() const
{
	const UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	return AbilitySystemComponent && AttributeSet
		? AbilitySystemComponent->GetAttributeValue(AttributeSet->GetAttackAttribute())
		: 0.0;
}

//读取当前防御力
double UCleanSoftTissueBattleComponent::GetDefense() const
{
	const UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	return AbilitySystemComponent && AttributeSet
		? AbilitySystemComponent->GetAttributeValue(AttributeSet->GetDefenseAttribute())
		: 0.0;
}

//判断战斗单位是否仍可行动
bool UCleanSoftTissueBattleComponent::IsAlive() const
{
	return GetHP() > 0.0;
}

//获取战斗单位阵营
EBattleTeam UCleanSoftTissueBattleComponent::GetBattleFaction() const
{
	return BattleFaction;
}

//死亡是否触发整场胜负结算完全由初始化时的显式规则决定, 不再依赖宿主类型判断
bool UCleanSoftTissueBattleComponent::ShouldTriggerBattleSettlementOnDeath() const
{
	return bTriggersBattleSettlementOnDeath;
}

//转发自身属性集的死亡通知, 清理残留行动并把死亡行动以立即优先级入队
void UCleanSoftTissueBattleComponent::HandleUnitDied(UCleanSoftTissueBattleAttributeSet* DeadAttributeSet)
{
	if (DeadAttributeSet != AttributeSet.Get())
	{
		return;
	}
	OnDied.Broadcast(this);

	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get();
	const FGameplayTag DeathTag = CleanSoftTissueBattleGameplayTags::GetDeathTag(BattleFaction);
	if (!OwnerUnit || !FlowComponent || !DeathTag.IsValid())
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::HandleUnitDied missing unit, flow or death tag"));
		return;
	}

	//死亡行动以立即出手入队(剩余时间0, 忽略速度); 残留普攻若先被取出会在AttackGA存活校验中自动跳过
	if (!FlowComponent->AddActionQueue(BattleFaction, OwnerUnit, DeathTag, true, 0.0f))
	{
		print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::HandleUnitDied enqueue death action failed"));
	}
}
