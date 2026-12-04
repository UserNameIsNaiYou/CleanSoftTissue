#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGA.h"

#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleAttributeSet.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/Battle/Framework/Common/CleanSoftTissueBattleHelper.h"
#include "Gameplay/Battle/Framework/Component/CleanSoftTissueBattleComponent.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"
#include "UnLua.h"

namespace
{
	const FName HitFrameEventName(TEXT("show")); //Spine内嵌打击帧事件名
	const char* BattleSkillDispatcherModule = "gameplay.battle.skills.dispatcher"; //Lua战斗技能统一分发器模块名

	//获取当前已启动的主Lua虚拟机状态，无头测试未启动UnLua时返回空
	lua_State* FindActiveLuaState()
	{
		const TMap<lua_State*, UnLua::FLuaEnv*>& AllEnvs = UnLua::FLuaEnv::GetAll();
		for (const TPair<lua_State*, UnLua::FLuaEnv*>& EnvEntry : AllEnvs)
		{
			if (EnvEntry.Key)
			{
				return EnvEntry.Key;
			}
		}
		return nullptr;
	}
}

//*******************************************************************生命周期*******************************************************************//
//构造本地逐单位实例化的单次战斗技能
UCleanSoftTissueBattleGA::UCleanSoftTissueBattleGA()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
}

//授技完成后缓存上下文与LuaModulePath，并触发GA自主入队或事件订阅
void UCleanSoftTissueBattleGA::OnBattleAbilityGranted(const FGameplayTag& InSkillTag,
	UCleanSoftTissueBattleFlowComponent* InBattleFlowComponent,
	UCleanSoftTissueBattleComponent* InBattleComponent)
{
	InstanceActionTag = InSkillTag;
	BattleFlowComponent = InBattleFlowComponent;
	BattleComponent = InBattleComponent;
	LuaModulePath.Reset();
	ExecutedTriggerCount = 0;

	if (const FSkillConfigRow* SkillRow = CleanSoftTissueBattleHelper::FindSkillRowByTag(InBattleFlowComponent, InSkillTag))
	{
		LuaModulePath = SkillRow->LuaModulePath;
	}

	if (!TryDispatchLuaHook(TEXT("OnGranted")))
	{
		OnDefaultBattleAbilityGranted();
	}
}

//能力从ASC移除时解绑子类订阅并释放Lua侧每实例状态表
void UCleanSoftTissueBattleGA::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilitySpec& Spec)
{
	UnbindAnimationWait();
	OnBattleAbilityRemoved();
	ReleaseLuaInstance();
	Super::OnRemoveAbility(ActorInfo, Spec);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************标签查询*******************************************************************//
//获取技能类别基础标签
FGameplayTag UCleanSoftTissueBattleGA::GetBaseActionTag() const
{
	return BaseActionTag;
}

//获取本次授予的具体SkillTag
FGameplayTag UCleanSoftTissueBattleGA::GetSkillTag() const
{
	return InstanceActionTag;
}

//获取DT_Skill配置的可选Lua定制模块路径
const FString& UCleanSoftTissueBattleGA::GetLuaModulePath() const
{
	return LuaModulePath;
}

//获取本技能类默认承载的全部类别标签
void UCleanSoftTissueBattleGA::GetGrantableBaseActionTags(TArray<FGameplayTag>& OutActionTags) const
{
	OutActionTags.Reset();
	if (BaseActionTag.IsValid())
	{
		OutActionTags.Add(BaseActionTag);
	}
	for (const FGameplayTag& AdditionalTag : AdditionalBaseActionTags)
	{
		if (AdditionalTag.IsValid() && !OutActionTags.Contains(AdditionalTag))
		{
			OutActionTags.Add(AdditionalTag);
		}
	}
}
//*******************************************************************标签查询*******************************************************************//


//*******************************************************************上下文查询*******************************************************************//
//获取当前技能所属的通用Unit实体
ACleanSoftTissueUnit* UCleanSoftTissueBattleGA::GetOwnerUnit() const
{
	if (const UCleanSoftTissueBattleComponent* CachedBattleComponent = BattleComponent.Get())
	{
		if (ACleanSoftTissueUnit* OwnerFromComponent = CachedBattleComponent->GetOwnerUnit())
		{
			return OwnerFromComponent;
		}
	}
	return Cast<ACleanSoftTissueUnit>(GetAvatarActorFromActorInfo());
}

//获取当前技能所属的战斗组件
UCleanSoftTissueBattleComponent* UCleanSoftTissueBattleGA::GetBattleComponent() const
{
	if (UCleanSoftTissueBattleComponent* CachedComponent = BattleComponent.Get())
	{
		return CachedComponent;
	}
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	return OwnerUnit ? OwnerUnit->FindComponentByClass<UCleanSoftTissueBattleComponent>() : nullptr;
}

//获取所属战斗流程组件
UCleanSoftTissueBattleFlowComponent* UCleanSoftTissueBattleGA::GetBattleFlowComponent() const
{
	return BattleFlowComponent.Get();
}

//通过BattleFlowComponent获取敌方主目标单位
ACleanSoftTissueUnit* UCleanSoftTissueBattleGA::GetTargetUnit() const
{
	return CleanSoftTissueBattleHelper::ResolveTargetUnit(GetOwnerUnit(), BattleFlowComponent.Get(), true, false);
}
//*******************************************************************上下文查询*******************************************************************//


//*******************************************************************动作与效果*******************************************************************//
//播放动作并等待Spine内嵌show事件帧
void UCleanSoftTissueBattleGA::BeginActionAnimation(ECleanSoftTissueUnitAnimSlot AnimationSlot)
{
	PlayActionAnimation(AnimationSlot);
}

//执行DT_Skill中当前SkillTag配置的全部原子效果（带本GA实例触发上限校验）
void UCleanSoftTissueBattleGA::ExecuteConfiguredAtomicEffects()
{
	UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get();
	if (const FSkillConfigRow* SkillRow = CleanSoftTissueBattleHelper::FindSkillRowByTag(FlowComponent, InstanceActionTag))
	{
		if (SkillRow->MaxTriggerCount > 0 && ExecutedTriggerCount >= SkillRow->MaxTriggerCount)
		{
			return;
		}
	}
	++ExecutedTriggerCount;
	CleanSoftTissueBattleHelper::ExecuteSkillByTag(GetOwnerUnit(), FlowComponent, InstanceActionTag);
}

//获取持有者当前生命比例（[0,1]），供Lua斩杀或条件倍率公式读取
float UCleanSoftTissueBattleGA::GetOwnerHpRatio() const
{
	const ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	if (!OwnerUnit)
	{
		return 1.0f;
	}
	const double MaxHp = CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(
		OwnerUnit, UCleanSoftTissueUnitAttributeSet::GetMaxHPAttribute());
	if (MaxHp <= 0.0)
	{
		return 1.0f;
	}
	const double CurrentHp = CleanSoftTissueBattleHelper::GetUnitAttributeMagnitude(
		OwnerUnit, UCleanSoftTissueBattleAttributeSet::GetHPAttribute());
	return static_cast<float>(FMath::Clamp(CurrentHp / MaxHp, 0.0, 1.0));
}

//对当前敌方主目标执行自定义倍率命中伤害（含暴击/闪避/吸血/受击充能与GameplayCue）
bool UCleanSoftTissueBattleGA::DealCustomDamageToTarget(float MultiplierBps, bool bCanCrit, bool bIgnoreDodge)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();
	if (!OwnerUnit || !TargetUnit)
	{
		return false;
	}
	const FBattleHitResolution Resolution = CleanSoftTissueBattleHelper::ResolveHitByTag(
		OwnerUnit,
		TargetUnit,
		BattleFlowComponent.Get(),
		InstanceActionTag,
		static_cast<double>(MultiplierBps),
		bCanCrit,
		bIgnoreDodge,
		false);
	if (Resolution.HpLoss > 0.0)
	{
		CleanSoftTissueBattleHelper::ChargeTargetEnergy(TargetUnit, Resolution.HpLoss);
	}
	return Resolution.bHit;
}

//按施法者攻击力万分比向敌方主目标施加回合制DoT
bool UCleanSoftTissueBattleGA::ApplyTurnDotToTarget(int32 BuffId, FName StateTagName, float AttackMultiplierBps,
	int32 DurationRounds, int32 MaxStacks)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	ACleanSoftTissueUnit* TargetUnit = GetTargetUnit();
	if (!OwnerUnit || !TargetUnit)
	{
		return false;
	}
	const FGameplayTag StateTag = StateTagName.IsNone()
		? FGameplayTag()
		: FGameplayTag::RequestGameplayTag(StateTagName, false);
	return CleanSoftTissueBattleHelper::ApplyTurnDotByMultiplier(
		OwnerUnit,
		TargetUnit,
		BuffId,
		StateTag,
		static_cast<double>(AttackMultiplierBps),
		DurationRounds,
		MaxStacks);
}
//*******************************************************************动作与效果*******************************************************************//


//*******************************************************************队列桥接*******************************************************************//
//委托本单位战斗组件按当前速度排队
bool UCleanSoftTissueBattleGA::QueueActionBySpeed(const FGameplayTag& ActionTagOverride)
{
	UCleanSoftTissueBattleComponent* UnitBattleComponent = GetBattleComponent();
	const FGameplayTag TargetTag = ActionTagOverride.IsValid() ? ActionTagOverride : InstanceActionTag;
	return UnitBattleComponent ? UnitBattleComponent->QueueActionBySpeed(TargetTag) : false;
}

//委托本单位战斗组件立即插队
bool UCleanSoftTissueBattleGA::QueueImmediateAction(const FGameplayTag& ActionTagOverride)
{
	UCleanSoftTissueBattleComponent* UnitBattleComponent = GetBattleComponent();
	const FGameplayTag TargetTag = ActionTagOverride.IsValid() ? ActionTagOverride : InstanceActionTag;
	return UnitBattleComponent ? UnitBattleComponent->QueueImmediateAction(TargetTag) : false;
}

//委托指定目标单位的战斗组件插入一条立即执行的行动
bool UCleanSoftTissueBattleGA::QueueImmediateActionForUnit(ACleanSoftTissueUnit* TargetUnit,
	const FGameplayTag& ActionTag)
{
	if (!TargetUnit || !ActionTag.IsValid())
	{
		return false;
	}
	UCleanSoftTissueBattleComponent* TargetBattleComponent =
		TargetUnit->FindComponentByClass<UCleanSoftTissueBattleComponent>();
	if (!TargetBattleComponent || !TargetBattleComponent->HasBattleAbility(ActionTag))
	{
		return false;
	}
	return TargetBattleComponent->QueueImmediateAction(ActionTag);
}

//眩晕跳过：通过战斗组件消耗1回合眩晕并发射跳过Cue
bool UCleanSoftTissueBattleGA::TrySkipByStun(bool bRequeueAction, const FGameplayTag& RequeueTagOverride)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueAbilitySystemComponent* AbilitySystemComponent =
		OwnerUnit ? OwnerUnit->GetUnitAbilitySystemComponent() : nullptr;
	UCleanSoftTissueBattleComponent* UnitBattleComponent = GetBattleComponent();
	if (!AbilitySystemComponent || !UnitBattleComponent
		|| !AbilitySystemComponent->HasMatchingGameplayTag(CleanSoftTissueBattleGameplayTags::BattleStateStunned))
	{
		return false;
	}

	UnitBattleComponent->ConsumeTurnEffectByTag(CleanSoftTissueBattleGameplayTags::BattleStateStunned, 1);

	FGameplayTagContainer FeedbackFlags;
	FeedbackFlags.AddTag(CleanSoftTissueBattleGameplayTags::CueFlagStunSkipped);
	UnitBattleComponent->EmitBattleFeedback(
		CleanSoftTissueBattleGameplayTags::GameplayCueBattleStun, 0.0f, FeedbackFlags);

	print_dev(Battle, Display, TEXT("UCleanSoftTissueBattleGA::TrySkipByStun skipped by stun tag=%s"),
		*InstanceActionTag.ToString());

	if (bRequeueAction)
	{
		QueueActionBySpeed(RequeueTagOverride);
	}
	FinishBattleAction();
	return true;
}

//结算持有者出手时机的回合制GE，返回结算后宿主是否仍然存活
bool UCleanSoftTissueBattleGA::TickOwnerActionBuffs()
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	if (!OwnerUnit || !CleanSoftTissueBattleHelper::IsUnitAlive(OwnerUnit))
	{
		return false;
	}

	if (UCleanSoftTissueBattleComponent* UnitBattleComponent = GetBattleComponent())
	{
		UnitBattleComponent->AdvanceTurnEffects(CleanSoftTissueBattleGameplayTags::BattleTickOwnerAction);
	}
	return CleanSoftTissueBattleHelper::IsUnitAlive(OwnerUnit);
}
//*******************************************************************队列桥接*******************************************************************//


//*******************************************************************流程收口*******************************************************************//
//按指定原因与胜方结束整场战斗流程
void UCleanSoftTissueBattleGA::StopBattleFromAbility(const FString& AbortReason, EBattleEndReason EndReason,
	EBattleTeam Winner)
{
	if (UCleanSoftTissueBattleFlowComponent* FlowComponent = BattleFlowComponent.Get())
	{
		FlowComponent->TryStopBattle(AbortReason, EndReason, Winner);
	}
}

//结束当前技能并通知流程组件继续排程
void UCleanSoftTissueBattleGA::FinishBattleAction(bool bWasCancelled)
{
	//先缓存组件与标签，EndAbility后技能实例可能连同单位被销毁
	UCleanSoftTissueBattleComponent* UnitBattleComponent = GetBattleComponent();
	const FGameplayTag FinishedActionTag = InstanceActionTag;
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bWasCancelled);
	if (UnitBattleComponent)
	{
		UnitBattleComponent->NotifyActionFinished(FinishedActionTag);
	}
}

//技能结束时解绑表现层回调并通知Lua OnEnd钩子
void UCleanSoftTissueBattleGA::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	UnbindAnimationWait();
	TryDispatchLuaHook(TEXT("OnEnd"), bWasCancelled);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
//*******************************************************************流程收口*******************************************************************//


//*******************************************************************子类覆写*******************************************************************//
//默认授技回调为空，由各子类按需自主入队或订阅事件
void UCleanSoftTissueBattleGA::OnDefaultBattleAbilityGranted()
{
}

//默认移除清理为空，由各子类解绑自定义监听
void UCleanSoftTissueBattleGA::OnBattleAbilityRemoved()
{
}

//默认打击帧为空，由子类落地结算
void UCleanSoftTissueBattleGA::OnHitFrameReached()
{
}

//默认动作播完直接收口
void UCleanSoftTissueBattleGA::OnActionAnimationComplete()
{
	FinishBattleAction();
}
//*******************************************************************子类覆写*******************************************************************//


//*******************************************************************Lua轻桥*******************************************************************//
//尝试将ActivateAbility派发给Lua OnActivate钩子
bool UCleanSoftTissueBattleGA::TryHandleActivateByLua()
{
	return TryDispatchLuaHook(TEXT("OnActivate"));
}

//尝试把指定生命周期钩子派发至Lua/gameplay/battle/skills/dispatcher.lua
bool UCleanSoftTissueBattleGA::TryDispatchLuaHook(const TCHAR* HookName, bool bExtraFlag)
{
	if (LuaModulePath.IsEmpty() || !HookName)
	{
		return false;
	}
	lua_State* LuaState = FindActiveLuaState();
	if (!LuaState)
	{
		//无头C++测试环境未启动Lua虚拟机时静默回退至C++默认配置逻辑
		return false;
	}

	UnLua::FLuaRetValues ModuleRet = UnLua::Call(LuaState, "require", BattleSkillDispatcherModule);
	if (!ModuleRet.IsValid() || ModuleRet.Num() < 1 || ModuleRet[0].GetType() != LUA_TTABLE)
	{
		print(Battle, Warning, TEXT("UCleanSoftTissueBattleGA::TryDispatchLuaHook failed to load dispatcher module"));
		return false;
	}

	UnLua::FLuaTable DispatcherTable(LuaState, ModuleRet[0]);
	UnLua::FLuaRetValues HookRet = DispatcherTable.Call("DispatchHook", this, LuaModulePath,
		FString(HookName), bExtraFlag);
	return HookRet.IsValid() && HookRet.Num() >= 1 && HookRet[0].Value<bool>();
}

//通知Lua分发器释放本GA实例的独立状态表
void UCleanSoftTissueBattleGA::ReleaseLuaInstance()
{
	if (LuaModulePath.IsEmpty())
	{
		return;
	}
	lua_State* LuaState = FindActiveLuaState();
	if (!LuaState)
	{
		return;
	}

	UnLua::FLuaRetValues ModuleRet = UnLua::Call(LuaState, "require", BattleSkillDispatcherModule);
	if (!ModuleRet.IsValid() || ModuleRet.Num() < 1 || ModuleRet[0].GetType() != LUA_TTABLE)
	{
		return;
	}

	UnLua::FLuaTable DispatcherTable(LuaState, ModuleRet[0]);
	DispatcherTable.Call("ReleaseInstance", this);
}

//解绑表现层回调
void UCleanSoftTissueBattleGA::UnbindAnimationWait()
{
	bAwaitingHitFrame = false;
	if (ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit())
	{
		if (UCleanSoftTissueUnitVisualComponent* VisualComponent = OwnerUnit->GetVisualComponent())
		{
			VisualComponent->OnAnimationEvent.RemoveAll(this);
			VisualComponent->OnAnimationFinished.RemoveAll(this);
		}
	}
}
//*******************************************************************Lua轻桥*******************************************************************//


//*******************************************************************表现层回调*******************************************************************//
//承接表现层的Spine内嵌事件
void UCleanSoftTissueBattleGA::HandleAnimationEvent(FName EventName)
{
	if (!bAwaitingHitFrame || bHitFrameReached || EventName != HitFrameEventName)
	{
		return;
	}
	bHitFrameReached = true;
	DispatchHitFrame();
}

//承接表现层的动作播完通知
void UCleanSoftTissueBattleGA::HandleAnimationFinished(FName AnimationName)
{
	if (!bAwaitingHitFrame)
	{
		return;
	}

	//无show事件的骨骼以动作播完作为打击帧保底，保证逻辑永不卡死
	if (!bHitFrameReached)
	{
		bHitFrameReached = true;
		DispatchHitFrame();
	}
	bAwaitingHitFrame = false;
	DispatchActionAnimationComplete();
}
//*******************************************************************表现层回调*******************************************************************//


//*******************************************************************钩子派发*******************************************************************//
//命中帧统一入口：优先派发Lua OnHitFrame，未接管时回退C++子类实现
void UCleanSoftTissueBattleGA::DispatchHitFrame()
{
	if (!TryDispatchLuaHook(TEXT("OnHitFrame")))
	{
		OnHitFrameReached();
	}
}

//动作播完统一入口：优先派发Lua OnAnimComplete，未接管时回退C++子类实现
void UCleanSoftTissueBattleGA::DispatchActionAnimationComplete()
{
	if (!TryDispatchLuaHook(TEXT("OnAnimComplete")))
	{
		OnActionAnimationComplete();
	}
}

//按语义槽位播放动作并完成等待状态切换
void UCleanSoftTissueBattleGA::PlayActionAnimation(ECleanSoftTissueUnitAnimSlot AnimationSlot)
{
	ACleanSoftTissueUnit* OwnerUnit = GetOwnerUnit();
	UCleanSoftTissueUnitVisualComponent* VisualComponent = OwnerUnit ? OwnerUnit->GetVisualComponent() : nullptr;
	bHitFrameReached = false;
	bAwaitingHitFrame = false;

	if (!VisualComponent)
	{
		bHitFrameReached = true;
		DispatchHitFrame();
		DispatchActionAnimationComplete();
		return;
	}

	VisualComponent->OnAnimationEvent.RemoveAll(this);
	VisualComponent->OnAnimationFinished.RemoveAll(this);
	VisualComponent->OnAnimationEvent.AddUObject(this, &UCleanSoftTissueBattleGA::HandleAnimationEvent);
	VisualComponent->OnAnimationFinished.AddUObject(this, &UCleanSoftTissueBattleGA::HandleAnimationFinished);

	const bool bPlaying = VisualComponent->PlaySemanticAnimation(AnimationSlot, false);
	if (!bPlaying)
	{
		if (!bHitFrameReached)
		{
			bHitFrameReached = true;
			DispatchHitFrame();
		}
		bAwaitingHitFrame = false;
		DispatchActionAnimationComplete();
		return;
	}
	bAwaitingHitFrame = true;
}
//*******************************************************************钩子派发*******************************************************************//
