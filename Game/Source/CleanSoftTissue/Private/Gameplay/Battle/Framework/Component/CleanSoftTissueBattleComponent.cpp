#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"

#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"

//*******************************************************************生命周期*******************************************************************//
//构造无Tick的战斗组件
UCleanSoftTissueBattleComponent::UCleanSoftTissueBattleComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

//销毁前卸载本局战斗GA，回合制GE与战中动态属性集
void UCleanSoftTissueBattleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CleanupBattleState();
	Super::EndPlay(EndPlayReason);
}

//组件直接销毁（含未BeginPlay的无头场景）时执行同样的幂等清理
void UCleanSoftTissueBattleComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	CleanupBattleState();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************状态回收*******************************************************************//
//幂等回收本局战斗GA，回合制GE与战中动态属性集
void UCleanSoftTissueBattleComponent::CleanupBattleState()
{
	ClearBattleAbilities();
	ClearAllTurnEffects();
	UnbindRemovedDelegate();

	//卸载仅战中挂载的动态资源属性集并清理ASC属性监听句柄，保持Unit离开战斗后只保留通用面板属性集
	if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent())
	{
		AbilitySystemComponent->ClearWatchedAttributes();
		if (const UCleanSoftTissueBattleAttributeSet* BattleAttributeSet =
			AbilitySystemComponent->GetSet<UCleanSoftTissueBattleAttributeSet>())
		{
			AbilitySystemComponent->RemoveSpawnedAttribute(
				const_cast<UCleanSoftTissueBattleAttributeSet*>(BattleAttributeSet));
		}
	}
}
//*******************************************************************状态回收*******************************************************************//


//*******************************************************************战斗初始化*******************************************************************//
//初始化战斗阵营，单位身份标签，双属性集与ASC监听并按BattleSkillTags统一授技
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
	ClearAllTurnEffects();
	BattleTeam = InBattleTeam;
	UnitTag = InUnitTag;
	bIsHero = InUnitData.bIsHero;
	SkillDamageScale = FMath::Max(0.0, InUnitData.SkillDamageScale);
	bIsCompanion = InUnitData.bIsCompanion;
	BattleFlowComponent = InBattleFlowComponent;

	//无头测试或延迟BeginPlay挂载时显式保证ASC宿主信息就绪
	AbilitySystemComponent->InitAbilityActorInfo(OwnerUnit, OwnerUnit);
	OwnerUnit->SetUnitDisplayName(InUnitData.UnitName.ToString());

	if (!InitializeUnitAndBattleAttributes(InUnitData.Attributes))
	{
		return false;
	}

	//按FBattleUnitData携带的GameplayTag数组统一授技，GA授予后自行按需入队或订阅事件
	//死亡行动是全员必备，数据表未配置时在此补齐，否则阵亡后无法出列与结算胜负
	TArray<FGameplayTag> EffectiveSkillTags = InUnitData.BattleSkillTags;
	const FGameplayTag DeathActionTag = CleanSoftTissueBattleGameplayTags::GetDeathTag();
	if (DeathActionTag.IsValid() && !EffectiveSkillTags.Contains(DeathActionTag))
	{
		EffectiveSkillTags.Add(DeathActionTag);
	}

	for (const FGameplayTag& SkillTag : EffectiveSkillTags)
	{
		if (!SkillTag.IsValid())
		{
			continue;
		}
		if (!GrantBattleAbility(SkillTag))
		{
			print(Battle, Error, TEXT("UCleanSoftTissueBattleComponent::InitializeBattleUnit grant ability failed tag=%s"),
				*SkillTag.ToString());
			ClearBattleAbilities();
			ClearAllTurnEffects();
			return false;
		}
	}
	return true;
}
//*******************************************************************战斗初始化*******************************************************************//


//*******************************************************************属性集初始化*******************************************************************//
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

	//写入Base层Unit面板属性集（四维 + 六维六抗 + 增减伤修正）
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
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetEnergyRegenAttribute(), static_cast<float>(Attributes.EnergyRegen));
	AbilitySystemComponent->SetNumericAttributeBase(UnitAttributeSet->GetHPRegenAttribute(), static_cast<float>(Attributes.HPRegen));

	//写入Battle层动态资源属性集（瞬态入口必须清零防止脏值残留）
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetHPAttribute(), static_cast<float>(SafeMaxHp));
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetShieldAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetMaxEnergyAttribute(),
		static_cast<float>(FMath::Max(1.0, Attributes.MaxEnergy)));
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetEnergyAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetIncomingDamageAttribute(), 0.0f);
	AbilitySystemComponent->SetNumericAttributeBase(BattleAttributeSet->GetIncomingHealAttribute(), 0.0f);

	//属性与状态Tag的监听由表现层按需注册，战斗组件不替UI决定订阅哪些属性
	return true;
}
//*******************************************************************属性集初始化*******************************************************************//


//*******************************************************************战斗GA管理*******************************************************************//
//按SkillTag查单表DT_Skill并向宿主ASC授予对应GA，授予后触发GA自主入队或事件订阅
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

	//先登记句柄表再触发GA初始化回调，确保GA在初始化内按需入队或查表时句柄已就绪
	BattleAbilityHandlesByTag.Add(SkillTag, AbilityHandle);
	ActionAbility->OnBattleAbilityGranted(SkillTag, FlowComponent, this);
	return true;
}

//按记录的句柄定向取消并清除本局授予的全部战斗GA，不影响非战斗ASC状态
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

//按SkillTag以O（1）查找句柄并通过宿主ASC激活对应战斗GA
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
//*******************************************************************战斗GA管理*******************************************************************//


//*******************************************************************回合制GE*******************************************************************//
//向宿主ASC应用或续期受回合控制的GE，通过Native GAS承载属性叠加与Tag授予
FActiveGameplayEffectHandle UCleanSoftTissueBattleComponent::ApplyOrRefreshTurnGameplayEffect(
	const FGameplayEffectSpecHandle& EffectSpecHandle,
	const FTurnBasedEffectSpecOptions& Options)
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	if (!AbilitySystemComponent || !EffectSpecHandle.IsValid() || !EffectSpecHandle.Data.IsValid()
		|| !EffectSpecHandle.Data->Def)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleComponent::ApplyOrRefreshTurnGameplayEffect invalid spec"));
		return FActiveGameplayEffectHandle();
	}

	EnsureRemovedDelegateBound(AbilitySystemComponent);

	const FGameplayEffectSpec& EffectSpec = *EffectSpecHandle.Data;
	const int32 ExistingIndex = FindExistingTurnEntryIndex(EffectSpec);
	if (ExistingIndex != INDEX_NONE)
	{
		if (Options.bIgnoreIfPresent)
		{
			return TurnTrackedEffects[ExistingIndex].ActiveHandle;
		}

		//叠层由UGameplayEffect自身的Stacking配置决定，这里先同步Apply让GAS递增层数（限1层时保持为1层）
		AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(EffectSpec);

		FTurnBasedEffectEntry& ExistingEntry = TurnTrackedEffects[ExistingIndex];
		if (Options.DurationTurns > 0)
		{
			if (Options.bExtendDurationIfPresent)
			{
				const int32 BaseRemaining = ExistingEntry.RemainingTurns > 0 ? ExistingEntry.RemainingTurns : 0;
				ExistingEntry.RemainingTurns = BaseRemaining + Options.DurationTurns;
			}
			else if (Options.bRefreshDuration)
			{
				ExistingEntry.RemainingTurns = Options.DurationTurns;
			}
		}
		if (Options.PeriodicEffectSpecHandle.IsValid())
		{
			ExistingEntry.PeriodicEffectSpecHandle = Options.PeriodicEffectSpecHandle;
			ExistingEntry.PeriodicCueTag = Options.PeriodicCueTag;
			ExistingEntry.PeriodicCueSourceTags = Options.PeriodicCueSourceTags;
			ExistingEntry.PeriodicCueDeltaAttributes = Options.PeriodicCueDeltaAttributes;
		}
		return ExistingEntry.ActiveHandle;
	}

	const FActiveGameplayEffectHandle AppliedHandle = AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(EffectSpec);
	if (!AppliedHandle.IsValid())
	{
		return FActiveGameplayEffectHandle();
	}

	FTurnBasedEffectEntry NewEntry;
	NewEntry.ActiveHandle = AppliedHandle;
	NewEntry.EffectDefinition = EffectSpec.Def;
	NewEntry.GrantedTags = CollectGrantedTagsFromSpec(EffectSpec);
	NewEntry.TickPhaseTag = Options.TickPhaseTag;
	NewEntry.RemainingTurns = Options.DurationTurns > 0 ? Options.DurationTurns : 0;
	NewEntry.PeriodicEffectSpecHandle = Options.PeriodicEffectSpecHandle;
	NewEntry.PeriodicCueTag = Options.PeriodicCueTag;
	NewEntry.PeriodicCueSourceTags = Options.PeriodicCueSourceTags;
	NewEntry.PeriodicCueDeltaAttributes = Options.PeriodicCueDeltaAttributes;
	TurnTrackedEffects.Add(MoveTemp(NewEntry));
	return AppliedHandle;
}

//推进指定TickPhaseTag下的所有回合制GE：先按栈数执行周期Effect，再统一扣减并移除到期GE
void UCleanSoftTissueBattleComponent::AdvanceTurnEffects(const FGameplayTag& TickPhaseTag)
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	if (!AbilitySystemComponent || !TickPhaseTag.IsValid() || TurnTrackedEffects.Num() == 0)
	{
		return;
	}

	//按Handle快照迭代，防止DoT致死或驱散在遍历期间直接改写TurnTrackedEffects数组
	TArray<FActiveGameplayEffectHandle> SnapshotHandles;
	SnapshotHandles.Reserve(TurnTrackedEffects.Num());
	for (const FTurnBasedEffectEntry& Entry : TurnTrackedEffects)
	{
		if (Entry.ActiveHandle.IsValid() && Entry.TickPhaseTag == TickPhaseTag)
		{
			SnapshotHandles.Add(Entry.ActiveHandle);
		}
	}

	TArray<FActiveGameplayEffectHandle> ExpiredHandles;
	for (const FActiveGameplayEffectHandle& SnapshotHandle : SnapshotHandles)
	{
		if (bClearingTurnEffects || !IsValid(GetOwner()))
		{
			break;
		}

		const int32 EntryIndex = FindTurnEntryIndexByHandle(SnapshotHandle);
		if (EntryIndex == INDEX_NONE)
		{
			continue;
		}

		//复制需要用于触发周期结算的数据，防止回调重入导致引用失效
		const FTurnBasedEffectEntry EntryCopy = TurnTrackedEffects[EntryIndex];
		TriggerPeriodicEffectForEntry(EntryCopy);

		if (bClearingTurnEffects || !IsValid(GetOwner()))
		{
			break;
		}

		const int32 PostTriggerIndex = FindTurnEntryIndexByHandle(SnapshotHandle);
		if (PostTriggerIndex == INDEX_NONE)
		{
			continue;
		}

		FTurnBasedEffectEntry& MutableEntry = TurnTrackedEffects[PostTriggerIndex];
		if (MutableEntry.RemainingTurns > 0)
		{
			--MutableEntry.RemainingTurns;
			if (MutableEntry.RemainingTurns <= 0)
			{
				ExpiredHandles.Add(SnapshotHandle);
			}
		}
	}

	for (const FActiveGameplayEffectHandle& ExpiredHandle : ExpiredHandles)
	{
		AbilitySystemComponent->RemoveActiveGameplayEffect(ExpiredHandle);
		const int32 ResidualIndex = FindTurnEntryIndexByHandle(ExpiredHandle);
		if (ResidualIndex != INDEX_NONE)
		{
			TurnTrackedEffects.RemoveAt(ResidualIndex);
		}
	}
}

//按GrantedTag消耗指定回合数，到期则从GAS移除对应ActiveEffect
bool UCleanSoftTissueBattleComponent::ConsumeTurnEffectByTag(
	const FGameplayTag& GrantedTag,
	int32 TurnsToConsume)
{
	if (!GrantedTag.IsValid() || TurnsToConsume <= 0)
	{
		return false;
	}

	TArray<FActiveGameplayEffectHandle> ExpiredHandles;
	bool bConsumedAny = false;
	for (FTurnBasedEffectEntry& Entry : TurnTrackedEffects)
	{
		if (!Entry.GrantedTags.HasTag(GrantedTag))
		{
			continue;
		}

		bConsumedAny = true;
		if (Entry.RemainingTurns > 0)
		{
			Entry.RemainingTurns -= TurnsToConsume;
			if (Entry.RemainingTurns <= 0)
			{
				ExpiredHandles.Add(Entry.ActiveHandle);
			}
		}
	}

	if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent())
	{
		for (const FActiveGameplayEffectHandle& ExpiredHandle : ExpiredHandles)
		{
			AbilitySystemComponent->RemoveActiveGameplayEffect(ExpiredHandle);
			const int32 ResidualIndex = FindTurnEntryIndexByHandle(ExpiredHandle);
			if (ResidualIndex != INDEX_NONE)
			{
				TurnTrackedEffects.RemoveAt(ResidualIndex);
			}
		}
	}
	return bConsumedAny;
}

//查询持有指定GrantedTag的回合制GE最大剩余回合数
int32 UCleanSoftTissueBattleComponent::GetRemainingTurnsByTag(const FGameplayTag& GrantedTag) const
{
	if (!GrantedTag.IsValid())
	{
		return 0;
	}

	int32 BestTurns = 0;
	for (const FTurnBasedEffectEntry& Entry : TurnTrackedEffects)
	{
		if (!Entry.GrantedTags.HasTag(GrantedTag))
		{
			continue;
		}
		if (Entry.RemainingTurns <= 0)
		{
			return -1;
		}
		BestTurns = FMath::Max(BestTurns, Entry.RemainingTurns);
	}
	return BestTurns;
}

//清空并移除全部受跟踪的回合制GE
void UCleanSoftTissueBattleComponent::ClearAllTurnEffects()
{
	bClearingTurnEffects = true;
	TArray<FTurnBasedEffectEntry> EntriesToRemove = MoveTemp(TurnTrackedEffects);
	TurnTrackedEffects.Reset();

	if (UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent())
	{
		for (const FTurnBasedEffectEntry& Entry : EntriesToRemove)
		{
			if (Entry.ActiveHandle.IsValid())
			{
				AbilitySystemComponent->RemoveActiveGameplayEffect(Entry.ActiveHandle);
			}
		}
	}
	bClearingTurnEffects = false;
}
//*******************************************************************回合制GE*******************************************************************//


//*******************************************************************行动队列*******************************************************************//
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
//*******************************************************************行动队列*******************************************************************//


//*******************************************************************上下文查询*******************************************************************//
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

//按单位Actor取其挂载的战斗组件
UCleanSoftTissueBattleComponent* UCleanSoftTissueBattleComponent::FindBattleComponent(const AActor* UnitActor)
{
	return UnitActor ? UnitActor->FindComponentByClass<UCleanSoftTissueBattleComponent>() : nullptr;
}
//*******************************************************************上下文查询*******************************************************************//


//*******************************************************************表现反馈*******************************************************************//
//判断本次反馈的来源修饰标记中是否包含指定Tag
bool UCleanSoftTissueBattleComponent::DoesFeedbackHaveFlagByName(
	const FGameplayTagContainer& SourceFlags, FName FlagTagName)
{
	const FGameplayTag FlagTag = FGameplayTag::RequestGameplayTag(FlagTagName, false);
	return FlagTag.IsValid() && SourceFlags.HasTag(FlagTag);
}

//派发一次战斗瞬态表现反馈，表现层通过OnBattleFeedback消费
void UCleanSoftTissueBattleComponent::EmitBattleFeedback(const FGameplayTag& FeedbackTag, float Magnitude,
	const FGameplayTagContainer& SourceFlags)
{
	if (!FeedbackTag.IsValid())
	{
		return;
	}
	OnBattleFeedback.Broadcast(FeedbackTag, Magnitude, SourceFlags);
}
//*******************************************************************表现反馈*******************************************************************//


//*******************************************************************移除监听*******************************************************************//
//保证ActiveGameplayEffect移除监听只注册一次，若更换了ASC实例则先解绑旧监听
void UCleanSoftTissueBattleComponent::EnsureRemovedDelegateBound(
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent)
{
	if (!AbilitySystemComponent)
	{
		return;
	}
	if (EffectRemovedDelegateHandle.IsValid() && BoundRemovedAsc.Get() == AbilitySystemComponent)
	{
		return;
	}

	UnbindRemovedDelegate();
	BoundRemovedAsc = AbilitySystemComponent;
	EffectRemovedDelegateHandle = AbilitySystemComponent->OnAnyGameplayEffectRemovedDelegate().AddUObject(
		this,
		&UCleanSoftTissueBattleComponent::HandleActiveGameplayEffectRemoved);
}

//解绑ActiveGameplayEffect移除监听
void UCleanSoftTissueBattleComponent::UnbindRemovedDelegate()
{
	if (EffectRemovedDelegateHandle.IsValid())
	{
		if (UCleanSoftTissueAbilitySystemComponent* PreviousAsc = BoundRemovedAsc.Get())
		{
			PreviousAsc->OnAnyGameplayEffectRemovedDelegate().Remove(EffectRemovedDelegateHandle);
		}
		EffectRemovedDelegateHandle.Reset();
	}
	BoundRemovedAsc.Reset();
}

//当GAS主动或被驱散移除GE时同步剔除本地回合追踪条目
void UCleanSoftTissueBattleComponent::HandleActiveGameplayEffectRemoved(
	const FActiveGameplayEffect& RemovedEffect)
{
	if (bClearingTurnEffects)
	{
		return;
	}

	const int32 EntryIndex = FindTurnEntryIndexByHandle(RemovedEffect.Handle);
	if (EntryIndex != INDEX_NONE)
	{
		TurnTrackedEffects.RemoveAt(EntryIndex);
	}
}
//*******************************************************************移除监听*******************************************************************//


//*******************************************************************回合追踪*******************************************************************//
//按当前堆叠层数执行周期性GE，并通过属性前后差量派发战斗表现反馈
void UCleanSoftTissueBattleComponent::TriggerPeriodicEffectForEntry(const FTurnBasedEffectEntry& Entry)
{
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent();
	if (!AbilitySystemComponent || !Entry.PeriodicEffectSpecHandle.IsValid()
		|| !Entry.PeriodicEffectSpecHandle.Data.IsValid())
	{
		return;
	}

	const int32 StackCount = FMath::Max(1, AbilitySystemComponent->GetCurrentStackCount(Entry.ActiveHandle));

	float BeforeAttributeSum = 0.0f;
	const bool bMeasureCueDelta = Entry.PeriodicCueTag.IsValid() && Entry.PeriodicCueDeltaAttributes.Num() > 0;
	if (bMeasureCueDelta)
	{
		for (const FGameplayAttribute& MeasuredAttribute : Entry.PeriodicCueDeltaAttributes)
		{
			BeforeAttributeSum += MeasuredAttribute.IsValid()
				? AbilitySystemComponent->GetNumericAttribute(MeasuredAttribute) : 0.0f;
		}
	}

	for (int32 StackIndex = 0; StackIndex < StackCount; ++StackIndex)
	{
		if (bClearingTurnEffects || !IsValid(GetOwner()))
		{
			break;
		}
		AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Entry.PeriodicEffectSpecHandle.Data);
	}

	if (bMeasureCueDelta && !bClearingTurnEffects && IsValid(AbilitySystemComponent))
	{
		float AfterAttributeSum = 0.0f;
		for (const FGameplayAttribute& MeasuredAttribute : Entry.PeriodicCueDeltaAttributes)
		{
			AfterAttributeSum += MeasuredAttribute.IsValid()
				? AbilitySystemComponent->GetNumericAttribute(MeasuredAttribute) : 0.0f;
		}

		const float ResolvedDelta = FMath::Abs(BeforeAttributeSum - AfterAttributeSum);
		if (ResolvedDelta > 0.0f)
		{
			EmitBattleFeedback(Entry.PeriodicCueTag, ResolvedDelta, Entry.PeriodicCueSourceTags);
		}
	}
}

//查找匹配同一Buff定义或同GrantedTag的活动条目索引
int32 UCleanSoftTissueBattleComponent::FindExistingTurnEntryIndex(const FGameplayEffectSpec& EffectSpec) const
{
	const FGameplayTagContainer SpecGrantedTags = CollectGrantedTagsFromSpec(EffectSpec);
	for (int32 EntryIndex = 0; EntryIndex < TurnTrackedEffects.Num(); ++EntryIndex)
	{
		if (DoesEntryMatchSpec(TurnTrackedEffects[EntryIndex], EffectSpec, SpecGrantedTags))
		{
			return EntryIndex;
		}
	}
	return INDEX_NONE;
}

//按ActiveHandle检索条目索引
int32 UCleanSoftTissueBattleComponent::FindTurnEntryIndexByHandle(
	const FActiveGameplayEffectHandle& ActiveHandle) const
{
	if (!ActiveHandle.IsValid())
	{
		return INDEX_NONE;
	}

	for (int32 EntryIndex = 0; EntryIndex < TurnTrackedEffects.Num(); ++EntryIndex)
	{
		if (TurnTrackedEffects[EntryIndex].ActiveHandle == ActiveHandle)
		{
			return EntryIndex;
		}
	}
	return INDEX_NONE;
}

//收集Spec及其Definition授予的全部Tag
FGameplayTagContainer UCleanSoftTissueBattleComponent::CollectGrantedTagsFromSpec(
	const FGameplayEffectSpec& EffectSpec)
{
	FGameplayTagContainer CollectedTags;
	if (EffectSpec.Def)
	{
		CollectedTags.AppendTags(EffectSpec.Def->GetGrantedTags());
	}
	CollectedTags.AppendTags(EffectSpec.DynamicGrantedTags);
	return CollectedTags;
}

//先匹配同GrantedTag（用于不同技能续期同一个Stun状态），再回退匹配相同UGameplayEffect定义
bool UCleanSoftTissueBattleComponent::DoesEntryMatchSpec(
	const FTurnBasedEffectEntry& Entry,
	const FGameplayEffectSpec& EffectSpec,
	const FGameplayTagContainer& SpecGrantedTags)
{
	if (!SpecGrantedTags.IsEmpty() && Entry.GrantedTags.HasAny(SpecGrantedTags))
	{
		return true;
	}
	return EffectSpec.Def && Entry.EffectDefinition == EffectSpec.Def;
}
//*******************************************************************回合追踪*******************************************************************//
