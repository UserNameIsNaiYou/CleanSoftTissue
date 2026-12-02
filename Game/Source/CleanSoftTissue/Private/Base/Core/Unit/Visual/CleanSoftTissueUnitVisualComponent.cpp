#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "SpineAtlasAsset.h"
#include "SpineSkeletonRendererComponent.h"

namespace
{
	constexpr int32 DefaultAnimationTrackIndex = 0; //默认主动画轨道下标
	constexpr float MinimumPlaybackRate = 0.01f; //播放速率下限, 避免除零与倒放

	//标准动画名, 导入管线会把各骨骼的原始动画名统一洗成这六个
	const FName IdleAnimationName(TEXT("idle"));
	const FName AttackAnimationName(TEXT("attack"));
	const FName SkillAnimationName(TEXT("skill"));
	const FName HitAnimationName(TEXT("hit"));
	const FName DeathAnimationName(TEXT("death"));
	const FName RunAnimationName(TEXT("run"));

	//槽位--->标准动画名
	FName GetStandardAnimationName(ECleanSoftTissueUnitAnimSlot Slot)
	{
		switch (Slot)
		{
		case ECleanSoftTissueUnitAnimSlot::Attack: return AttackAnimationName;
		case ECleanSoftTissueUnitAnimSlot::Skill:  return SkillAnimationName;
		case ECleanSoftTissueUnitAnimSlot::Hit:    return HitAnimationName;
		case ECleanSoftTissueUnitAnimSlot::Death:  return DeathAnimationName;
		case ECleanSoftTissueUnitAnimSlot::Run:    return RunAnimationName;
		case ECleanSoftTissueUnitAnimSlot::Idle:   return IdleAnimationName;
		default: return IdleAnimationName;
		}
	}
}

//私有Spine驱动层: 纯C++类,完整定义封闭在本cpp内
class FCleanSoftTissueSpineVisualDriver final : public spine::AnimationStateListenerObject
{
public:

	//析构兜底: 正常路径由门面EndPlay先走Shutdown, 这里只做解绑与清记录
	~FCleanSoftTissueSpineVisualDriver()
	{
		Shutdown();
	}

	//是否已成功应用骨骼资产
	bool HasAppliedAsset() const
	{
		return bHasAppliedAsset;
	}

	//查询骨骼内是否存在指定动画
	bool HasAnimationName(FName InAnimationName) const
	{
		USpineSkeletonAnimationComponent* AnimationComponentPtr = AnimationComponent.Get();
		if (!bHasAppliedAsset || !AnimationComponentPtr || InAnimationName.IsNone())
		{
			return false;
		}
		return AnimationComponentPtr->HasAnimation(InAnimationName.ToString());
	}

	//查询当前已加载Spine骨骼内的全部动画名称
	void GetAvailableAnimationNames(TArray<FName>& OutAnimationNames) const
	{
		OutAnimationNames.Reset();
		USpineSkeletonAnimationComponent* AnimationComponentPtr = AnimationComponent.Get();
		if (!bHasAppliedAsset || !AnimationComponentPtr)
		{
			return;
		}
		TArray<FString> RawAnimations;
		AnimationComponentPtr->GetAnimations(RawAnimations);
		OutAnimationNames.Reserve(RawAnimations.Num());
		for (const FString& RawAnimation : RawAnimations)
		{
			OutAnimationNames.Add(FName(*RawAnimation));
		}
	}

	//确保宿主Actor上已懒创建并注册动画组件与渲染组件
	bool EnsureComponentsReady(USceneComponent* InVisualRoot)
	{
		AActor* OwnerActor = InVisualRoot ? InVisualRoot->GetOwner() : nullptr;
		if (!OwnerActor)
		{
			print(Core, Error, TEXT("FCleanSoftTissueSpineVisualDriver::EnsureComponentsReady missing owner actor"));
			return false;
		}

		USpineSkeletonAnimationComponent* AnimationComponentPtr = AnimationComponent.Get();
		if (!AnimationComponentPtr)
		{
			//用MakeUniqueObjectName避免ResetVisual销毁后同帧重建时固定名与pending kill对象重名冲突
			AnimationComponentPtr = NewObject<USpineSkeletonAnimationComponent>(OwnerActor, MakeUniqueObjectName(OwnerActor, USpineSkeletonAnimationComponent::StaticClass(), TEXT("UnitSpineAnimationComponent")));
			if (!AnimationComponentPtr)
			{
				print(Core, Error, TEXT("FCleanSoftTissueSpineVisualDriver::EnsureComponentsReady create animation component failed"));
				return false;
			}
			OwnerActor->AddInstanceComponent(AnimationComponentPtr);
			AnimationComponentPtr->RegisterComponent();
			if (!AnimationComponentPtr->HasBegunPlay())
			{
				AnimationComponentPtr->BeginPlay();
			}
			AnimationComponent = AnimationComponentPtr;
		}

		USpineSkeletonRendererComponent* RendererComponentPtr = RendererComponent.Get();
		if (!RendererComponentPtr)
		{
			RendererComponentPtr = NewObject<USpineSkeletonRendererComponent>(OwnerActor, MakeUniqueObjectName(OwnerActor, USpineSkeletonRendererComponent::StaticClass(), TEXT("UnitSpineRendererComponent")));
			if (!RendererComponentPtr)
			{
				print(Core, Error, TEXT("FCleanSoftTissueSpineVisualDriver::EnsureComponentsReady create renderer component failed"));
				return false;
			}
			RendererComponentPtr->SetupAttachment(InVisualRoot);
			OwnerActor->AddInstanceComponent(RendererComponentPtr);
			RendererComponentPtr->RegisterComponent();
			RendererComponent = RendererComponentPtr;
		}

		return true;
	}

	//加载并应用一条Spine骨骼资产, 先解绑旧轨道再替换, 防止旧state销毁后的悬空回调
	bool ApplySpineEntry(USceneComponent* InVisualRoot, const FUnitSpineAssetEntry& InSpineEntry)
	{
		if (!InSpineEntry.IsConfigured())
		{
			print_dev(Core, Warning, TEXT("FCleanSoftTissueSpineVisualDriver::ApplySpineEntry empty spine asset entry"));
			return false;
		}

		USpineSkeletonDataAsset* LoadedSkeletonData = Cast<USpineSkeletonDataAsset>(InSpineEntry.SkeletonDataAsset.LoadSynchronous());
		USpineAtlasAsset* LoadedAtlasData = Cast<USpineAtlasAsset>(InSpineEntry.AtlasDataAsset.LoadSynchronous());
		if (!LoadedSkeletonData || !LoadedAtlasData)
		{
			print(Core, Error, TEXT("FCleanSoftTissueSpineVisualDriver::ApplySpineEntry load skeleton or atlas failed"));
			return false;
		}

		if (!EnsureComponentsReady(InVisualRoot))
		{
			return false;
		}

		USpineSkeletonAnimationComponent* AnimationComponentPtr = AnimationComponent.Get();
		if (!AnimationComponentPtr)
		{
			return false;
		}

		//先切断旧骨骼轨道监听, 再替换资产, 旧state随后在CheckState内整体销毁
		UnbindActiveTrack();
		AnimationComponentPtr->Atlas = LoadedAtlasData;
		AnimationComponentPtr->SkeletonData = LoadedSkeletonData;

		//GetSkeleton与GetAnimationState内部CheckState会立即重建spine::Skeleton与spine::AnimationState, 用以校验资产可用
		spine::Skeleton* Skeleton = AnimationComponentPtr->GetSkeleton();
		spine::AnimationState* State = AnimationComponentPtr->GetAnimationState();
		if (!Skeleton || !State)
		{
			bHasAppliedAsset = false;
			print(Core, Error, TEXT("FCleanSoftTissueSpineVisualDriver::ApplySpineEntry spine runtime state rebuild failed"));
			return false;
		}

		bHasAppliedAsset = true;
		return true;
	}

	//精确单轨播放: 解绑旧轨道监听, 直调spine-cpp换轨, 结算旧动作打断通知
	bool PlayTrackAnimation(FName InAnimationName, bool bInLoop, bool bInHoldEndFrame)
	{
		USpineSkeletonAnimationComponent* AnimationComponentPtr = AnimationComponent.Get();
		if (!bHasAppliedAsset || !AnimationComponentPtr || InAnimationName.IsNone())
		{
			return false;
		}

		//先调GetSkeleton触发CheckState, 资产变化时可能delete旧state重建, 之后GetAnimationState拿到的才是活指针
		spine::Skeleton* Skeleton = AnimationComponentPtr->GetSkeleton();
		spine::AnimationState* State = AnimationComponentPtr->GetAnimationState();
		if (!State || !Skeleton)
		{
			return false;
		}

		//直调spine-cpp查找动画, 不走插件封装避免每次播放NewObject<UTrackEntry>与队列守卫问题
		const FString AnimationNameString = InAnimationName.ToString();
		spine::Animation* TargetAnimation = Skeleton->getData().findAnimation(TCHAR_TO_UTF8(*AnimationNameString));
		if (!TargetAnimation)
		{
			return false;
		}

		//记录将被顶掉的未完成非循环动作, 用于结算打断通知
		const FName InterruptedName = (!bActiveTrackLoop && !ActiveTrackAnimationName.IsNone()) ? ActiveTrackAnimationName : NAME_None;

		UnbindActiveTrack();

		//不经disableQueue/enableQueue包装, spine-cpp官方支持在Complete回调内直接setAnimation, 新事件会在同一轮drain内消化
		spine::TrackEntry& NewEntry = State->setAnimation(DefaultAnimationTrackIndex, *TargetAnimation, bInLoop);

		BoundAnimationState = State;
		ActiveTrackEntry = &NewEntry;
		ActiveTrackAnimationName = InAnimationName;
		bActiveTrackLoop = bInLoop;
		bHoldActiveEndFrame = bInHoldEndFrame;
		NewEntry.setListener(this);

		//新动作已落轨后再通知旧动作被打断, 保证监听者连播时时序正确
		if (!InterruptedName.IsNone())
		{
			OnTrackFinished.ExecuteIfBound(InterruptedName, true, false);
		}
		return true;
	}

	//Spine骨骼ScaleX翻转
	void SetScaleX(float InScaleX)
	{
		if (USpineSkeletonAnimationComponent* AnimationComponentPtr = AnimationComponent.Get())
		{
			AnimationComponentPtr->SetScaleX(InScaleX);
		}
	}

	//下发播放速率或暂停冻结(0倍速)
	void SetTimeScale(float InTimeScale)
	{
		if (USpineSkeletonAnimationComponent* AnimationComponentPtr = AnimationComponent.Get())
		{
			AnimationComponentPtr->SetTimeScale(InTimeScale);
		}
	}

	//全路径清理: 解绑监听, 销毁挂接组件并复位应用标记
	void Shutdown()
	{
		UnbindActiveTrack();
		if (USpineSkeletonAnimationComponent* AnimationComponentPtr = AnimationComponent.Get())
		{
			AnimationComponentPtr->DestroyComponent();
		}
		if (USpineSkeletonRendererComponent* RendererComponentPtr = RendererComponent.Get())
		{
			RendererComponentPtr->DestroyComponent();
		}
		AnimationComponent = nullptr;
		RendererComponent = nullptr;
		bHasAppliedAsset = false;
	}

	//上行事件委托访问器, 由门面在GetOrCreateSpineDriver时用BindUObject绑定
	TDelegate<void(FName, bool, bool)>& GetOnTrackFinished()
	{
		return OnTrackFinished;
	}
	TDelegate<void(FName)>& GetOnTrackEvent()
	{
		return OnTrackEvent;
	}

	//TrackEntry级精确回调: 守卫只处理当前绑定轨道, 过滤同名连击等旧轨道残余事件
	virtual void callback(spine::AnimationState* InState, spine::EventType InType, spine::TrackEntry* InEntry, spine::Event* InEvent) override
	{
		//守卫: 轨道条目与状态必须与当前绑定记录一致, 防池化复用与悬空
		if (!InEntry || InEntry != ActiveTrackEntry || InState != BoundAnimationState)
		{
			return;
		}

		if (InType == spine::EventType_Event)
		{
			if (InEvent)
			{
				const char* RawEventName = InEvent->getData().getName().buffer();
				if (RawEventName)
				{
					OnTrackEvent.ExecuteIfBound(FName(UTF8_TO_TCHAR(RawEventName)));
				}
			}
			return;
		}

		if (InType == spine::EventType_Complete)
		{
			//循环动画每圈都触发Complete, 不算播完
			if (bActiveTrackLoop)
			{
				return;
			}
			const FName FinishedAnimationName = ActiveTrackAnimationName;
			const bool bHoldEndFrame = bHoldActiveEndFrame;
			//先解绑再通知, 物理切断后续残余事件, 回调内部再连播新动作也安全
			UnbindActiveTrack();
			OnTrackFinished.ExecuteIfBound(FinishedAnimationName, false, bHoldEndFrame);
			return;
		}

		if (InType == spine::EventType_End || InType == spine::EventType_Dispose)
		{
			//兜底防悬空: 轨道被移除或归还池时立即清空记录
			ActiveTrackEntry = nullptr;
			BoundAnimationState = nullptr;
			ActiveTrackAnimationName = NAME_None;
			bActiveTrackLoop = false;
			bHoldActiveEndFrame = false;
		}
	}

private:

	//解绑当前轨道监听: 三重守卫校验后才触碰池化裸指针, 之后无条件清空记录
	void UnbindActiveTrack()
	{
		USpineSkeletonAnimationComponent* AnimationComponentPtr = AnimationComponent.Get();
		//守卫: 组件有效, 绑定的state未被重建, 轨道条目仍挂在track 0上
		if (AnimationComponentPtr && BoundAnimationState && ActiveTrackEntry
			&& AnimationComponentPtr->GetAnimationState() == BoundAnimationState
			&& BoundAnimationState->getTrack(DefaultAnimationTrackIndex) == ActiveTrackEntry)
		{
			//对象指针重载会把监听安全重置回dummy函数, 不会留下空函数指针
			ActiveTrackEntry->setListener(static_cast<spine::AnimationStateListenerObject*>(nullptr));
		}
		ActiveTrackEntry = nullptr;
		BoundAnimationState = nullptr;
		ActiveTrackAnimationName = NAME_None;
		bActiveTrackLoop = false;
		bHoldActiveEndFrame = false;
	}

	//插件运行组件弱持有, 实际由OwnerActor的OwnedComponents保活
	TWeakObjectPtr<USpineSkeletonAnimationComponent> AnimationComponent;
	TWeakObjectPtr<USpineSkeletonRendererComponent> RendererComponent;

	//当前绑定的底层状态与轨道条目, 成对记录用于回调守卫
	spine::AnimationState* BoundAnimationState = nullptr;
	spine::TrackEntry* ActiveTrackEntry = nullptr;
	FName ActiveTrackAnimationName = NAME_None; //当前播放中动画名
	bool bActiveTrackLoop = false; //当前轨道是否循环
	bool bHoldActiveEndFrame = false; //播完后是否定格末帧(死亡)
	bool bHasAppliedAsset = false; //是否已成功应用骨骼资产

	//上行事件管道, 由门面BindUObject绑定
	TDelegate<void(FName, bool, bool)> OnTrackFinished;
	TDelegate<void(FName)> OnTrackEvent;
};

//*******************************************************************生命周期*******************************************************************//
UCleanSoftTissueUnitVisualComponent::UCleanSoftTissueUnitVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCleanSoftTissueUnitVisualComponent::BeginPlay()
{
	Super::BeginPlay();
	SetFacing(DefaultFacing);
}

void UCleanSoftTissueUnitVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SpineDriver.IsValid())
	{
		SpineDriver->Shutdown();
	}
	Super::EndPlay(EndPlayReason);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************骨骼加载*******************************************************************//
bool UCleanSoftTissueUnitVisualComponent::FindOneSpineByTag(const FGameplayTag& InSpineTag)
{
	const FString OwnerName = GetOwner() ? GetOwner()->GetName() : GetName();
	if (!InSpineTag.IsValid())
	{
		print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::FindOneSpineByTag empty spine tag skipped owner=%s"), *OwnerName);
		return false;
	}

	if (!SpineRegistry)
	{
		print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::FindOneSpineByTag registry not configured tag=%s"), *InSpineTag.ToString());
		return false;
	}

	FUnitSpineAssetEntry ResolvedEntry;
	FGameplayTag MatchedTag;
	if (!SpineRegistry->ResolveSpineAssetByTag(InSpineTag, ResolvedEntry, MatchedTag)) //用GameplayTag向上查找一条可用Spine骨骼
	{
		print(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::FindOneSpineByTag no spine asset matched tag=%s"), *InSpineTag.ToString());
		return false;
	}

	print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::FindOneSpineByTag resolved requestTag=%s matchedTag=%s"), *InSpineTag.ToString(), *MatchedTag.ToString());
	return ApplySpineAsset(ResolvedEntry);
}

bool UCleanSoftTissueUnitVisualComponent::ApplySpineAsset(const FUnitSpineAssetEntry& SpineEntry)
{
	if (!SpineEntry.IsConfigured())
	{
		print_dev(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineAsset empty spine asset entry"));
		return false;
	}

	FCleanSoftTissueSpineVisualDriver& Driver = GetOrCreateSpineDriver();
	if (!Driver.ApplySpineEntry(this, SpineEntry))
	{
		return false;
	}

	const float ClampedScale = FMath::Max(0.01f, SpineEntry.VisualScale);
	SetRelativeScale3D(FVector(ClampedScale)); //大小
	SyncDriverTimeScale();	//速度
	SetFacing(CurrentFacing); //朝向
	PlayIdleAnimationLoop(); //动画
	print_dev(Core, Display, TEXT("UCleanSoftTissueUnitVisualComponent::ApplySpineAsset applied scale=%.2f"), ClampedScale);
	return true;
}
//*******************************************************************骨骼加载*******************************************************************//



//*******************************************************************朝向*******************************************************************//
void UCleanSoftTissueUnitVisualComponent::SetFacing(ECleanSoftTissueUnitFacing InFacing)
{
	CurrentFacing = InFacing;
	if (!HasLoadedSpineAsset() || !SpineDriver.IsValid())
	{
		return;
	}
	SpineDriver->SetScaleX(CurrentFacing == ECleanSoftTissueUnitFacing::Right ? 1.0f : -1.0f);
}

ECleanSoftTissueUnitFacing UCleanSoftTissueUnitVisualComponent::GetCurrentFacing() const
{
	return CurrentFacing;
}

ECleanSoftTissueUnitFacing UCleanSoftTissueUnitVisualComponent::GetDefaultFacing() const
{
	return DefaultFacing;
}
//*******************************************************************朝向*******************************************************************//




//*******************************************************************动画播放*******************************************************************//
bool UCleanSoftTissueUnitVisualComponent::PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot Slot, bool bLoop)
{
	const FName AnimationName = GetStandardAnimationName(Slot);
	if (HasLoadedSpineAsset() && !HasAnimationName(AnimationName))
	{
		const FString OwnerName = GetOwner() ? GetOwner()->GetName() : GetName();
		print_dev(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::PlaySemanticAnimation missing animation slot=%d animation=%s owner=%s"), static_cast<int32>(Slot), *AnimationName.ToString(), *OwnerName);
	}
	return PlayAnimationByName(AnimationName, bLoop);
}

bool UCleanSoftTissueUnitVisualComponent::PlayAnimationByName(FName AnimationName, bool bLoop)
{
	if (!HasLoadedSpineAsset() || AnimationName.IsNone())
	{
		if (!bLoop)
		{
			OnAnimationFinished.Broadcast(AnimationName);
		}
		return false;
	}

	if (!GetOrCreateSpineDriver().HasAnimationName(AnimationName))
	{
		print_dev(Core, Warning, TEXT("UCleanSoftTissueUnitVisualComponent::PlayAnimationByName missing animation=%s"), *AnimationName.ToString());
		if (AnimationName != IdleAnimationName)
		{
			PlayIdleAnimationLoop();
		}
		if (!bLoop)
		{
			OnAnimationFinished.Broadcast(AnimationName);
		}
		return false;
	}

	//非循环死亡动作播完后定格末帧, 其余动作正常回退待机
	return GetOrCreateSpineDriver().PlayTrackAnimation(AnimationName, bLoop, !bLoop && AnimationName == DeathAnimationName);
}
//*******************************************************************动画播放*******************************************************************//



//*******************************************************************播放速率*******************************************************************//
void UCleanSoftTissueUnitVisualComponent::SetPlaybackRate(float InPlaybackRate)
{
	PlaybackRate = FMath::Max(MinimumPlaybackRate, InPlaybackRate);
	SyncDriverTimeScale();
}

float UCleanSoftTissueUnitVisualComponent::GetPlaybackRate() const
{
	return PlaybackRate;
}

void UCleanSoftTissueUnitVisualComponent::SetAnimationPaused(bool bInPaused)
{
	bAnimationPaused = bInPaused;
	SyncDriverTimeScale();
}
//*******************************************************************播放速率*******************************************************************//



//*******************************************************************Spine驱动器*******************************************************************//
FCleanSoftTissueSpineVisualDriver& UCleanSoftTissueUnitVisualComponent::GetOrCreateSpineDriver()
{
	if (!SpineDriver.IsValid())
	{
		SpineDriver = MakePimpl<FCleanSoftTissueSpineVisualDriver>();
		SpineDriver->GetOnTrackFinished().BindUObject(this, &UCleanSoftTissueUnitVisualComponent::HandleDriverTrackFinished);
		SpineDriver->GetOnTrackEvent().BindUObject(this, &UCleanSoftTissueUnitVisualComponent::HandleDriverTrackEvent);
	}
	return *SpineDriver;
}

void UCleanSoftTissueUnitVisualComponent::SyncDriverTimeScale()
{
	if (SpineDriver.IsValid())
	{
		SpineDriver->SetTimeScale(bAnimationPaused ? 0.0f : PlaybackRate);
	}
}

void UCleanSoftTissueUnitVisualComponent::PlayIdleAnimationLoop()
{
	if (HasLoadedSpineAsset() && HasAnimationName(IdleAnimationName))
	{
		PlayAnimationByName(IdleAnimationName, true);
	}
}

void UCleanSoftTissueUnitVisualComponent::HandleDriverTrackFinished(FName AnimationName, bool bInterrupted, bool bHoldEndFrame)
{
	if (!bInterrupted && !bHoldEndFrame)
	{
		PlayIdleAnimationLoop();
	}
	OnAnimationFinished.Broadcast(AnimationName);
}

void UCleanSoftTissueUnitVisualComponent::HandleDriverTrackEvent(FName EventName)
{
	if (EventName.IsNone())
	{
		return;
	}
	OnAnimationEvent.Broadcast(EventName);
}
//*******************************************************************Spine驱动器*******************************************************************//


//*******************************************************************状态查询*******************************************************************//
bool UCleanSoftTissueUnitVisualComponent::HasLoadedSpineAsset() const
{
	return SpineDriver.IsValid() && SpineDriver->HasAppliedAsset();
}

//判断骨骼内是否存在指定动画
bool UCleanSoftTissueUnitVisualComponent::HasAnimationName(FName AnimationName) const
{
	return SpineDriver.IsValid() && SpineDriver->HasAnimationName(AnimationName);
}

//查询当前已加载Spine骨骼内的全部动画名称
void UCleanSoftTissueUnitVisualComponent::GetAvailableAnimationNames(TArray<FName>& OutAnimationNames) const
{
	if (SpineDriver.IsValid())
	{
		SpineDriver->GetAvailableAnimationNames(OutAnimationNames);
	}
	else
	{
		OutAnimationNames.Reset();
	}
}
//*******************************************************************状态查询*******************************************************************//
