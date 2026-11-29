#include "Gameplay/Battle/Abilities/CleanSoftTissueBattleAttackGA.h"

#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Component/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"

//构造使用基础普攻与反击标签的通用技能
UCleanSoftTissueBattleAttackGA::UCleanSoftTissueBattleAttackGA()
{
	BaseActionTag = CleanSoftTissueBattleGameplayTags::CharacterBaseNormal;
	AdditionalBaseActionTags.Add(CleanSoftTissueBattleGameplayTags::CharacterBaseCounter);
}

//普攻授予后自主按宿主速度排入行动队列, 反击不入初排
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
	UCleanSoftTissueBattleSkillSubsystem* SkillSubsystem = GetSkillSubsystem();
	if (!AttackerUnit || !TargetUnit || !SkillSubsystem
		|| !SkillSubsystem->IsUnitAlive(AttackerUnit) || !SkillSubsystem->IsUnitAlive(TargetUnit))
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

	//眩晕跳过: 普攻重新排队等下一次出手, 反击属于插队行动直接丢弃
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
		SkillSubsystem->SendBattleGameplayEvent(AttackerUnit,
			CleanSoftTissueBattleGameplayTags::EventBeforeAttack, TargetUnit);
		if (!SkillSubsystem->IsUnitAlive(AttackerUnit) || !SkillSubsystem->IsUnitAlive(TargetUnit))
		{
			FinishBattleAction(true);
			return;
		}
		ComboChanceBps = FMath::Clamp(
			SkillSubsystem->GetUnitAttributeMagnitude(AttackerUnit, UCleanSoftTissueUnitAttributeSet::GetComboAttribute())
			- SkillSubsystem->GetUnitAttributeMagnitude(TargetUnit, UCleanSoftTissueUnitAttributeSet::GetAntiComboAttribute()),
			0.0, static_cast<double>(CleanSoftTissueBattleRule::BasisPointScale));
	}

	ECleanSoftTissueUnitAnimSlot AnimationSlot = ECleanSoftTissueUnitAnimSlot::Attack;
	if (const FSkillConfigRow* SkillRow = SkillSubsystem->FindSkillRowByTag(InstanceActionTag))
	{
		AnimationSlot = SkillRow->AnimationSlot;
	}
	BeginActionAnimation(AnimationSlot);
}

//打击帧到达: 落地一次命中判定与充能
void UCleanSoftTissueBattleAttackGA::OnHitFrameReached()
{
	ACleanSoftTissueUnit* AttackerUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();
	UCleanSoftTissueBattleSkillSubsystem* SkillSubsystem = GetSkillSubsystem();
	if (!AttackerUnit || !TargetUnit || !SkillSubsystem
		|| !SkillSubsystem->IsUnitAlive(AttackerUnit) || !SkillSubsystem->IsUnitAlive(TargetUnit))
	{
		return;
	}

	double DamageMultiplierBps = CleanSoftTissueBattleRule::BasisPointScale;
	if (!bCounterAction)
	{
		if (const FSkillConfigRow* SkillRow = SkillSubsystem->FindSkillRowByTag(InstanceActionTag))
		{
			if (SkillRow->DamageMultiplierBps > 0)
			{
				DamageMultiplierBps = SkillRow->DamageMultiplierBps;
			}
		}
	}

	LastResolution = SkillSubsystem->ResolveHitByTag(AttackerUnit, TargetUnit, GetBattleFlowComponent(),
		InstanceActionTag, DamageMultiplierBps, true, false, false);

	//充能按出手结算攻方, 按扣血结算受击方; 反击行动双向都不充能
	if (!bCounterAction)
	{
		if (HitIndex == 1)
		{
			SkillSubsystem->ChargeAttackerEnergy(AttackerUnit);
		}
		if (LastResolution.HpLoss > 0.0)
		{
			SkillSubsystem->ChargeTargetEnergy(TargetUnit, LastResolution.HpLoss);
		}
	}
}

//动作播完: 决定连击, 反击插队与自身续排
void UCleanSoftTissueBattleAttackGA::OnActionAnimationComplete()
{
	ACleanSoftTissueUnit* AttackerUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();
	UCleanSoftTissueBattleSkillSubsystem* SkillSubsystem = GetSkillSubsystem();

	//反击行动不再参与连击与二次反击, 直接收口
	if (bCounterAction || !AttackerUnit || !TargetUnit || !SkillSubsystem)
	{
		FinishBattleAction();
		return;
	}

	//连击: 双方存活且未达5击上限时有概率续播下一段普攻
	if (HitIndex < CleanSoftTissueBattleRule::MaxComboHitCount
		&& SkillSubsystem->IsUnitAlive(AttackerUnit) && SkillSubsystem->IsUnitAlive(TargetUnit)
		&& HitIndex > 0 && LastResolution.bHit && !LastResolution.bDodged)
	{
		if (SkillSubsystem->RollCombo(AttackerUnit, TargetUnit, ComboChanceBps))
		{
			++HitIndex;
			BeginActionAnimation(ECleanSoftTissueUnitAnimSlot::Attack);
			return;
		}
	}

	//反击插队: 受击方存活, 未被眩晕且持有反击GA时委托目标单位插入立即反击
	if (SkillSubsystem->IsUnitAlive(TargetUnit))
	{
		const UAbilitySystemComponent* TargetAsc = TargetUnit->GetAbilitySystemComponent();
		const bool bTargetStunned = TargetAsc
			&& TargetAsc->HasMatchingGameplayTag(CleanSoftTissueBattleGameplayTags::BattleStateStunned);
		if (!bTargetStunned && SkillSubsystem->RollCounter(AttackerUnit, TargetUnit))
		{
			QueueImmediateActionForUnit(TargetUnit, CleanSoftTissueBattleGameplayTags::GetCounterTag());
		}
	}

	//攻击方仍存活时委托单位按当前速度续排下一次普攻
	if (SkillSubsystem->IsUnitAlive(AttackerUnit))
	{
		QueueActionBySpeed();
	}
	FinishBattleAction();
}
