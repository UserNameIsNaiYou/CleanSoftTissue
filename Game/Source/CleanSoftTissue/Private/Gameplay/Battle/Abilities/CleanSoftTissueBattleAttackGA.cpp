#include "Gameplay/Battle/Abilities/CleanSoftTissueBattleAttackGA.h"

#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"

//*******************************************************************技能激活*******************************************************************//
//构造使用基础普攻与反击标签的通用技能
UCleanSoftTissueBattleAttackGA::UCleanSoftTissueBattleAttackGA()
{
	BaseActionTag = CleanSoftTissueBattleGameplayTags::CharacterBaseNormal;
	AdditionalBaseActionTags.Add(CleanSoftTissueBattleGameplayTags::CharacterBaseCounter);
}
//*******************************************************************技能激活*******************************************************************//


//*******************************************************************生命周期钩子*******************************************************************//
//普攻授予后自主按宿主速度排入行动队列，反击不入初排
void UCleanSoftTissueBattleAttackGA::OnDefaultBattleAbilityGranted()
{
	if (!CleanSoftTissueBattleGameplayTags::IsCounterTag(InstanceActionTag))
	{
		QueueActionBySpeed();
	}
}

//校验对手并通过show事件帧执行一次普通攻击或反击
void UCleanSoftTissueBattleAttackGA::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (TryHandleActivateByLua())
	{
		return;
	}

	ACleanSoftTissueUnit* AttackerUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();
	if (!AttackerUnit || !TargetUnit
		|| !CleanSoftTissueBattleHelper::IsUnitAlive(AttackerUnit)
		|| !CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit))
	{
		print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleAttackGA::ActivateAbility skip attack for dead or invalid unit"));
		FinishBattleAction(true);
		return;
	}
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleAttackGA::ActivateAbility commit failed"));
		FinishBattleAction(true);
		return;
	}

	bCounterAction = CleanSoftTissueBattleGameplayTags::IsCounterTag(InstanceActionTag);
	HitIndex = 1;
	LastResolution = FBattleHitResolution();

	//眩晕跳过：普攻重新排队等下一次出手，反击属于插队行动直接丢弃
	if (TrySkipByStun(!bCounterAction))
	{
		return;
	}

	//正常轮次出手时结算挂在持有者身上的OwnerAction阶段Buff与持续效果
	if (!bCounterAction && !TickOwnerActionBuffs())
	{
		FinishBattleAction(true);
		return;
	}

	//正常普攻出手前派发BeforeAttack事件供被动GA响应
	if (!bCounterAction)
	{
		CleanSoftTissueBattleHelper::SendBattleGameplayEvent(AttackerUnit,
			CleanSoftTissueBattleGameplayTags::EventBeforeAttack, TargetUnit);
		if (!CleanSoftTissueBattleHelper::IsUnitAlive(AttackerUnit)
			|| !CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit))
		{
			FinishBattleAction(true);
			return;
		}
		ComboChanceBps = FMath::Clamp(
			CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetComboAttribute())
			- CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetAntiComboAttribute()),
			0.0, static_cast<double>(CleanSoftTissueBattleRule::BasisPointScale));
	}

	ECleanSoftTissueUnitAnimSlot AnimationSlot = ECleanSoftTissueUnitAnimSlot::Attack;
	if (const FSkillConfigRow* SkillRow = CleanSoftTissueBattleHelper::FindSkillRowByTag(
		GetBattleFlowComponent(), InstanceActionTag))
	{
		AnimationSlot = SkillRow->AnimationSlot;
	}
	BeginActionAnimation(AnimationSlot);
}
//*******************************************************************生命周期钩子*******************************************************************//


//*******************************************************************结算钩子*******************************************************************//
//打击帧到达：落地一次命中判定与充能
void UCleanSoftTissueBattleAttackGA::OnHitFrameReached()
{
	ACleanSoftTissueUnit* AttackerUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();
	if (!AttackerUnit || !TargetUnit
		|| !CleanSoftTissueBattleHelper::IsUnitAlive(AttackerUnit)
		|| !CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit))
	{
		return;
	}

	double DamageMultiplierBps = CleanSoftTissueBattleRule::BasisPointScale;
	if (!bCounterAction)
	{
		if (const FSkillConfigRow* SkillRow = CleanSoftTissueBattleHelper::FindSkillRowByTag(
			GetBattleFlowComponent(), InstanceActionTag))
		{
			if (SkillRow->DamageMultiplierBps > 0)
			{
				DamageMultiplierBps = SkillRow->DamageMultiplierBps;
			}
		}
	}

	FGameplayTagContainer ExtraCueFlags;
	if (!bCounterAction && HitIndex > 1)
	{
		ExtraCueFlags.AddTag(CleanSoftTissueBattleGameplayTags::CueFlagCombo);
	}
	LastResolution = CleanSoftTissueBattleHelper::ResolveHitByTag(AttackerUnit, TargetUnit, GetBattleFlowComponent(),
		InstanceActionTag, DamageMultiplierBps, true, false, false, 0.0, nullptr, ExtraCueFlags);

	//充能按出手结算攻方，按扣血结算受击方；反击行动双向都不充能
	if (!bCounterAction)
	{
		if (HitIndex == 1)
		{
			CleanSoftTissueBattleHelper::ChargeAttackerEnergy(AttackerUnit);
		}
		if (LastResolution.HpLoss > 0.0)
		{
			CleanSoftTissueBattleHelper::ChargeTargetEnergy(TargetUnit, LastResolution.HpLoss);
		}
	}
}

//动作播完：决定连击，反击插队与自身续排
void UCleanSoftTissueBattleAttackGA::OnActionAnimationComplete()
{
	ACleanSoftTissueUnit* AttackerUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();

	//反击行动不再参与连击与二次反击，直接收口
	if (bCounterAction || !AttackerUnit || !TargetUnit)
	{
		FinishBattleAction();
		return;
	}

	//连击：双方存活且未达5击上限时有概率续播下一段普攻
	if (HitIndex < CleanSoftTissueBattleRule::MaxComboHitCount
		&& CleanSoftTissueBattleHelper::IsUnitAlive(AttackerUnit)
		&& CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit)
		&& HitIndex > 0 && LastResolution.bHit && !LastResolution.bDodged)
	{
		if (CleanSoftTissueBattleHelper::RollCombo(AttackerUnit, TargetUnit, ComboChanceBps))
		{
			++HitIndex;
			BeginActionAnimation(ECleanSoftTissueUnitAnimSlot::Attack);
			return;
		}
	}

	//反击插队：受击方存活，未被眩晕且持有反击GA时委托目标单位插入立即反击
	if (CleanSoftTissueBattleHelper::IsUnitAlive(TargetUnit))
	{
		const UAbilitySystemComponent* TargetAsc = TargetUnit->GetAbilitySystemComponent();
		const bool bTargetStunned = TargetAsc
			&& TargetAsc->HasMatchingGameplayTag(CleanSoftTissueBattleGameplayTags::BattleStateStunned);
		if (!bTargetStunned && CleanSoftTissueBattleHelper::RollCounter(AttackerUnit, TargetUnit))
		{
			QueueImmediateActionForUnit(TargetUnit, CleanSoftTissueBattleGameplayTags::GetCounterTag());
		}
	}

	//攻击方仍存活时委托单位按当前速度续排下一次普攻
	if (CleanSoftTissueBattleHelper::IsUnitAlive(AttackerUnit))
	{
		QueueActionBySpeed();
	}
	FinishBattleAction();
}
//*******************************************************************结算钩子*******************************************************************//
