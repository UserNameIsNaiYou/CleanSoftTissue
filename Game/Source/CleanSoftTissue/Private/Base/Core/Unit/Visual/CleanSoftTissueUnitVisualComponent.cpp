#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"

#include "Base/Core/Unit/Visual/CleanSoftTissueSpineEventBridge.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "GameFramework/Actor.h"
#include "SpineAtlasAsset.h"
#include "SpineSkeletonDataAsset.h"
#include "SpineSkeletonRendererComponent.h"

namespace
{
	const FName DeathHoldAnimationName(TEXT("dead")); //死亡动画播完后定格末帧, 不自动切回待机
	const FName DeathHoldFallbackAnimationName(TEXT("die")); //部分骨骼使用的死亡动画名
	constexpr int32 DefaultAnimationTrackIndex = 0; //默认主动画轨道下标
	constexpr float MinimumPlaybackRate = 0.01f; //播放速率下限, 避免除零与倒放

	//待机槽位候选动画名, 按优先级探测
	const TArray<FName>& GetIdleAnimationCandidates()
	{
		static const TArray<FName> Candidates = { FName(TEXT("idle")), FName(TEXT("stand")) };
		return Candidates;
	}

	//普攻槽位候选动画名(末项兼容仅含idle1~idle3的展示型主角骨骼, 避免无动作瞬发跳过)
	const TArray<FName>& GetAttackAnimationCandidates()
	{
		static const TArray<FName> Candidates = {
			FName(TEXT("attack")), FName(TEXT("attack01")), FName(TEXT("skill")), FName(TEXT("idle1")) };
		return Candidates;
	}

	//技能槽位候选动画名
	const TArray<FName>& GetSkillAnimationCandidates()
	{
		static const TArray<FName> Candidates = {
			FName(TEXT("skill")), FName(TEXT("attack02")), FName(TEXT("attack01")), FName(TEXT("attack")),
			FName(TEXT("idle2")), FName(TEXT("idle1")) };
		return Candidates;
	}

	//受击槽位候选动画名
	const TArray<FName>& GetHitAnimationCandidates()
	{
		static const TArray<FName> Candidates = { FName(TEXT("hit")), FName(TEXT("beAtk")), FName(TEXT("idle3")) };
		return Candidates;
	}

	//死亡槽位候选动画名
	const TArray<FName>& GetDeathAnimationCandidates()
	{
		static const TArray<FName> Candidates = { DeathHoldAnimationName, DeathHoldFallbackAnimationName, FName(TEXT("idle3")) };
		return Candidates;
	}

	//移动槽位候选动画名
	const TArray<FName>& GetRunAnimationCandidates()
	{
		static const TArray<FName> Candidates = { FName(TEXT("run")), FName(TEXT("move")) };
		return Candidates;
	}

	//按槽位取候选动画名表
	const TArray<FName>& GetAnimationCandidates(ECleanSoftTissueUnitAnimSlot Slot)
	{
		switch (Slot)
		{
		case ECleanSoftTissueUnitAnimSlot::Attack:
			return GetAttackAnimationCandidates();
		case ECleanSoftTissueUnitAnimSlot::Skill:
			return GetSkillAnimationCandidates();
		case ECleanSoftTissueUnitAnimSlot::Hit:
			return GetHitAnimationCandidates();
		case ECleanSoftTissueUnitAnimSlot::Death:
			return GetDeathAnimationCandidates();
		case ECleanSoftTissueUnitAnimSlot::Run:
			return GetRunAnimationCandidates();
		case ECleanSoftTissueUnitAnimSlot::Idle:
		default:
			return GetIdleAnimationCandidates();
		}
	}
}

//构造无Tick的2D视觉封装组件
UCleanSoftTissueUnitVisualComponent::UCleanSoftTissueUnitVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

//组件入场时应用默认朝向, 保证骨骼加载前查询到的朝向也正确
void UCleanSoftTissueUnitVisualComponent::BeginPlay()
{
	Super::BeginPlay();
	SetFacing(DefaultFacing);
}

//组件销毁前释放内部Spine组件与回调绑定
void UCleanSoftTissueUnitVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ResetVisual();
	Super::EndPlay(EndPlayReason);
}

//按GameplayTag沿骨骼总表解析并应用Spine骨骼资源
bool UCleanSoftTissueUnitVisualComponent::ApplySpineByTag(const FGameplayTag& InSpineTag)
{
	const FString OwnerName = GetOwner() ? GetOwner()->GetName() : GetName();
	if (!InSpineTag.IsValid())
	{
		print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineByTag empty spine tag skipped owner=%s"), *OwnerName);
		return false;
	}

	if (!SpineRegistry)
	{
		//无头测试直接生成原生C++类时总表为空, 静默跳过表现层而不阻断逻辑
		print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineByTag registry not configured tag=%s"), *InSpineTag.ToString());
		return false;
	}

	FUnitSpineAssetEntry ResolvedEntry;
	FGameplayTag MatchedTag;
	if (!SpineRegistry->ResolveSpineAssetByTag(InSpineTag, ResolvedEntry, MatchedTag))
	{
		print(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineByTag no spine asset matched tag=%s"), *InSpineTag.ToString());
		return false;
	}

	print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineByTag resolved requestTag=%s matchedTag=%s"),
		*InSpineTag.ToString(), *MatchedTag.ToString());
	return ApplySpineAsset(ResolvedEntry);
}

//确保宿主Actor上已创建并注册Spine动画与渲染组件
bool UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady missing owner actor"));
		return false;
	}

	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!AnimationComponent)
	{
		//USpineSkeletonRendererComponent::TickComponent通过GetOwner()->GetComponentByClass查找骨骼组件,
		//因此动画与渲染组件均必须挂在宿主Actor实例组件表上
		AnimationComponent = NewObject<USpineSkeletonAnimationComponent>(OwnerActor, TEXT("UnitSpineAnimationComponent"));
		if (!AnimationComponent)
		{
			print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady create animation component failed"));
			return false;
		}
		OwnerActor->AddInstanceComponent(AnimationComponent);
		AnimationComponent->RegisterComponent();
		//USpineSkeletonAnimationComponent::BeginPlay会清空trackEntries并抹空回调指针,
		//提前在轨道为空时完成一次BeginPlay, 防止后续宿主BeginPlay误清已播放动作的完成委托
		if (!AnimationComponent->HasBegunPlay())
		{
			AnimationComponent->BeginPlay();
		}
		SpineAnimationComponent = AnimationComponent;

		//动态多播委托只能绑定UObject上的UFUNCTION, 由Private侧的事件桥承接后转成语义通知
		if (UCleanSoftTissueSpineEventBridge* EventBridge = Cast<UCleanSoftTissueSpineEventBridge>(ResolveSpineEventBridge()))
		{
			EventBridge->BindTo(this, AnimationComponent);
		}
	}

	USpineSkeletonRendererComponent* RendererComponent = Cast<USpineSkeletonRendererComponent>(SpineRendererComponent);
	if (!RendererComponent)
	{
		RendererComponent = NewObject<USpineSkeletonRendererComponent>(OwnerActor, TEXT("UnitSpineRendererComponent"));
		if (!RendererComponent)
		{
			print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::EnsureSpineComponentsReady create renderer component failed"));
			return false;
		}
		RendererComponent->SetupAttachment(this);
		OwnerActor->AddInstanceComponent(RendererComponent);
		RendererComponent->RegisterComponent();
		SpineRendererComponent = RendererComponent;
	}

	return true;
}

//应用一条Spine骨骼与图集配对并自动进入待机动画
bool UCleanSoftTissueUnitVisualComponent::ApplySpineAsset(const FUnitSpineAssetEntry& SpineEntry)
{
	if (!SpineEntry.IsConfigured())
	{
		print_dev(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineAsset empty spine asset entry"));
		return false;
	}

	USpineSkeletonDataAsset* LoadedSkeletonData = Cast<USpineSkeletonDataAsset>(SpineEntry.SkeletonDataAsset.LoadSynchronous());
	USpineAtlasAsset* LoadedAtlasData = Cast<USpineAtlasAsset>(SpineEntry.AtlasDataAsset.LoadSynchronous());
	if (!LoadedSkeletonData || !LoadedAtlasData)
	{
		print(Core, Error, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineAsset load skeleton or atlas failed"));
		return false;
	}

	if (!EnsureSpineComponentsReady())
	{
		return false;
	}

	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!AnimationComponent)
	{
		return false;
	}

	AnimationComponent->Atlas = LoadedAtlasData;
	AnimationComponent->SkeletonData = LoadedSkeletonData;
	const float ClampedScale = FMath::Max(0.01f, SpineEntry.VisualScale);
	SetRelativeScale3D(FVector(ClampedScale));
	bHasLoadedSpine = true;
	ActiveAnimationName = NAME_None;

	//应用新骨骼后同步播放速率, 回到该单位类型的默认朝向并进入默认待机循环
	AnimationComponent->SetTimeScale(PlaybackRate);
	SetFacing(DefaultFacing);
	PlayIdleAnimation();
	print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineAsset applied scale=%.2f"), ClampedScale);
	return true;
}

//按统一约定的动画名播放动作, 缺失动作时回退待机并保底通知完成
bool UCleanSoftTissueUnitVisualComponent::PlayAnimationByName(FName AnimationName, bool bLoop)
{
	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!bHasLoadedSpine || !AnimationComponent || AnimationName.IsNone())
	{
		if (!bLoop)
		{
			OnAnimationFinished.Broadcast(AnimationName);
		}
		return false;
	}

	const FString AnimationNameString = AnimationName.ToString();
	if (!AnimationComponent->HasAnimation(AnimationNameString))
	{
		print_dev(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::PlayAnimationByName missing animation=%s"), *AnimationNameString);
		PlayIdleAnimation();
		if (!bLoop)
		{
			OnAnimationFinished.Broadcast(AnimationName);
		}
		return false;
	}

	const FName InterruptedAnimationName = ActiveAnimationName;
	ActiveAnimationName = bLoop ? NAME_None : AnimationName;
	AnimationComponent->SetAnimation(DefaultAnimationTrackIndex, AnimationNameString, bLoop);
	//新动作顶掉尚未播完的旧非循环动作时立即通知旧动作结束, 避免等待方永久挂起
	if (!InterruptedAnimationName.IsNone())
	{
		OnAnimationFinished.Broadcast(InterruptedAnimationName);
	}
	return true;
}

//按语义槽位播放动画, 全部候选缺失时保底广播完成
bool UCleanSoftTissueUnitVisualComponent::PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot Slot, bool bLoop)
{
	const bool bPlayed = PlayFirstAvailableAnimation(GetAnimationCandidates(Slot), bLoop);
	if (!bPlayed && !bLoop)
	{
		//无骨骼, 无槽位动画或纯逻辑测试场景下立即落地, 保证战斗流程永不因表现缺失停摆
		print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::PlaySemanticAnimation fallback slot=%d"),
			static_cast<int32>(Slot));
		OnAnimationFinished.Broadcast(NAME_None);
	}
	return bPlayed;
}

//按候选动画名列表依次探测并播放
bool UCleanSoftTissueUnitVisualComponent::PlayFirstAvailableAnimation(const TArray<FName>& CandidateNames, bool bLoop)
{
	for (const FName& CandidateName : CandidateNames)
	{
		if (HasAnimationName(CandidateName))
		{
			return PlayAnimationByName(CandidateName, bLoop);
		}
	}
	return false;
}

//播放默认待机循环动画, 优先idle其次stand
void UCleanSoftTissueUnitVisualComponent::PlayIdleAnimation()
{
	PlayFirstAvailableAnimation(GetIdleAnimationCandidates(), true);
}

//切换2D朝向, 内部使用Spine骨骼ScaleX翻转
void UCleanSoftTissueUnitVisualComponent::SetFacing(ECleanSoftTissueUnitFacing InFacing)
{
	CurrentFacing = InFacing;
	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!bHasLoadedSpine || !AnimationComponent)
	{
		return;
	}

	AnimationComponent->SetScaleX(CurrentFacing == ECleanSoftTissueUnitFacing::Right ? 1.0f : -1.0f);
}

//查询当前2D朝向
ECleanSoftTissueUnitFacing UCleanSoftTissueUnitVisualComponent::GetFacing() const
{
	return CurrentFacing;
}

//设置默认2D朝向并立即同步当前朝向
void UCleanSoftTissueUnitVisualComponent::SetDefaultFacing(ECleanSoftTissueUnitFacing InDefaultFacing)
{
	DefaultFacing = InDefaultFacing;
	SetFacing(DefaultFacing);
}

//查询默认2D朝向
ECleanSoftTissueUnitFacing UCleanSoftTissueUnitVisualComponent::GetDefaultFacing() const
{
	return DefaultFacing;
}

//设置播放速率并与战斗倍速同步
void UCleanSoftTissueUnitVisualComponent::SetPlaybackRate(float InPlaybackRate)
{
	PlaybackRate = FMath::Max(MinimumPlaybackRate, InPlaybackRate);
	if (USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent))
	{
		AnimationComponent->SetTimeScale(PlaybackRate);
	}
}

//查询当前播放速率
float UCleanSoftTissueUnitVisualComponent::GetPlaybackRate() const
{
	return PlaybackRate;
}

//暂停或恢复骨骼动画, 战斗暂停即冻结表现时间轴
void UCleanSoftTissueUnitVisualComponent::SetAnimationPaused(bool bInPaused)
{
	if (USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent))
	{
		AnimationComponent->SetTimeScale(bInPaused ? 0.0f : PlaybackRate);
	}
}

//判断当前是否已成功加载可用Spine骨骼
bool UCleanSoftTissueUnitVisualComponent::HasLoadedSpineAsset() const
{
	return bHasLoadedSpine;
}

//判断骨骼内是否存在指定动画
bool UCleanSoftTissueUnitVisualComponent::HasAnimationName(FName AnimationName) const
{
	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!bHasLoadedSpine || !AnimationComponent || AnimationName.IsNone())
	{
		return false;
	}
	return AnimationComponent->HasAnimation(AnimationName.ToString());
}

//查询当前已加载Spine骨骼内的全部动画名称
void UCleanSoftTissueUnitVisualComponent::GetAvailableAnimationNames(TArray<FName>& OutAnimationNames) const
{
	OutAnimationNames.Reset();
	USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent);
	if (!bHasLoadedSpine || !AnimationComponent)
	{
		return;
	}

	TArray<FString> RawAnimations;
	AnimationComponent->GetAnimations(RawAnimations);
	OutAnimationNames.Reserve(RawAnimations.Num());
	for (const FString& RawAnimation : RawAnimations)
	{
		OutAnimationNames.Add(FName(*RawAnimation));
	}
}

//清理当前挂接的Spine运行组件
void UCleanSoftTissueUnitVisualComponent::ResetVisual()
{
	if (USpineSkeletonAnimationComponent* AnimationComponent = Cast<USpineSkeletonAnimationComponent>(SpineAnimationComponent))
	{
		if (UCleanSoftTissueSpineEventBridge* EventBridge = Cast<UCleanSoftTissueSpineEventBridge>(SpineEventBridge))
		{
			EventBridge->UnbindFrom(AnimationComponent);
		}
		AnimationComponent->DestroyComponent();
	}
	if (USceneComponent* RendererComponent = SpineRendererComponent)
	{
		RendererComponent->DestroyComponent();
	}

	SpineAnimationComponent = nullptr;
	SpineRendererComponent = nullptr;
	ActiveAnimationName = NAME_None;
	bHasLoadedSpine = false;
}

//Spine事件桥转发入口: 动画播完或被顶掉
void UCleanSoftTissueUnitVisualComponent::NotifySpineAnimationFinished(FName AnimationName, bool bInterrupted)
{
	if (AnimationName.IsNone() || ActiveAnimationName.IsNone() || AnimationName != ActiveAnimationName)
	{
		return;
	}

	const FName FinishedAnimationName = ActiveAnimationName;
	ActiveAnimationName = NAME_None;
	//死亡动作定格末帧, 其余动作先切回待机再广播完成, 保证监听者连播新动作时不被待机覆盖
	const bool bHoldDeathFrame = FinishedAnimationName == DeathHoldAnimationName
		|| FinishedAnimationName == DeathHoldFallbackAnimationName;
	if (!bInterrupted && !bHoldDeathFrame)
	{
		PlayIdleAnimation();
	}
	OnAnimationFinished.Broadcast(FinishedAnimationName);
}

//Spine事件桥转发入口: 内嵌事件名, 上层只在show帧落地结算
void UCleanSoftTissueUnitVisualComponent::NotifySpineAnimationEvent(FName EventName)
{
	if (EventName.IsNone())
	{
		return;
	}
	OnAnimationEvent.Broadcast(EventName);
}

//按需创建Spine事件桥实例
UObject* UCleanSoftTissueUnitVisualComponent::ResolveSpineEventBridge()
{
	if (UCleanSoftTissueSpineEventBridge* ExistingBridge = Cast<UCleanSoftTissueSpineEventBridge>(SpineEventBridge))
	{
		return ExistingBridge;
	}

	UCleanSoftTissueSpineEventBridge* NewBridge = NewObject<UCleanSoftTissueSpineEventBridge>(this);
	SpineEventBridge = NewBridge;
	return NewBridge;
}
