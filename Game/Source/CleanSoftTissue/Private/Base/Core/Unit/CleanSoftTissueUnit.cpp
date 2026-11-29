#include "Base/Core/Unit/CleanSoftTissueUnit.h"

#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/Component/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Component/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Core/Unit/Component/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueSpineRegistryAsset.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

//构造无Tick的2D通用单位, 默认ASC, 视觉组件与XZ平面约束
ACleanSoftTissueUnit::ACleanSoftTissueUnit()
{
	PrimaryActorTick.bCanEverTick = false;

	AbilitySystemComponent = CreateDefaultSubobject<UCleanSoftTissueAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	UnitAttributeSet = CreateDefaultSubobject<UCleanSoftTissueUnitAttributeSet>(TEXT("UnitAttributeSet"));

	VisualComponent = CreateDefaultSubobject<UCleanSoftTissueUnitVisualComponent>(TEXT("VisualComponent"));
	if (VisualComponent && GetCapsuleComponent())
	{
		VisualComponent->SetupAttachment(GetCapsuleComponent());
	}

	if (UCapsuleComponent* UnitCapsule = GetCapsuleComponent())
	{
		//2D纯视觉单位不依赖3D胶囊体碰撞, 关闭碰撞防止无地板或重叠生成时被推开
		UnitCapsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (USkeletalMeshComponent* UnitMesh = GetMesh())
	{
		//2D单位由Spine渲染, 隐藏并停用继承自ACharacter的3D骨骼空壳以节省开销
		UnitMesh->SetHiddenInGame(true);
		UnitMesh->SetComponentTickEnabled(false);
	}

	if (UCharacterMovementComponent* UnitMovement = GetCharacterMovement())
	{
		//2D横版单位只在XZ平面展示, 关闭重力与默认物理下落防止空场景中掉出镜头
		UnitMovement->SetPlaneConstraintEnabled(true);
		UnitMovement->SetPlaneConstraintNormal(FVector(0.0f, 1.0f, 0.0f));
		UnitMovement->GravityScale = 0.0f;
		UnitMovement->DefaultLandMovementMode = MOVE_None;
		UnitMovement->SetMovementMode(MOVE_None);
		UnitMovement->SetComponentTickEnabled(false);
	}
}

//生成后立即确保ASC宿主信息与默认面板属性集就绪
void ACleanSoftTissueUnit::PostActorCreated()
{
	Super::PostActorCreated();
	EnsureAbilitySystemReady();
}

//组件初始化完成后立即绑定ASC宿主信息并确保面板属性集已注册
void ACleanSoftTissueUnit::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	EnsureAbilitySystemReady();
}

//确保通用ASC宿主信息与默认面板属性集已完成注册
void ACleanSoftTissueUnit::EnsureAbilitySystemReady()
{
	if (!AbilitySystemComponent)
	{
		return;
	}
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	if (UnitAttributeSet && !AbilitySystemComponent->GetSet<UCleanSoftTissueUnitAttributeSet>())
	{
		AbilitySystemComponent->AddAttributeSetSubobject(UnitAttributeSet.Get());
	}
}

UAbilitySystemComponent* ACleanSoftTissueUnit::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

UCleanSoftTissueAbilitySystemComponent* ACleanSoftTissueUnit::GetUnitAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

//返回通用面板属性集
UCleanSoftTissueUnitAttributeSet* ACleanSoftTissueUnit::GetUnitAttributeSet() const
{
	return UnitAttributeSet;
}

//根据GameplayTag沿总表父级链向上回退解析并加载Spine骨骼
bool ACleanSoftTissueUnit::ApplySpineByTag(const FGameplayTag& InSpineTag)
{
	SpineTag = InSpineTag;
	if (!VisualComponent)
	{
		print(Core, Error, TEXT("ACleanSoftTissueUnit::ApplySpineByTag missing visual component unit=%s"), *UnitDisplayName);
		return false;
	}

	if (!InSpineTag.IsValid())
	{
		print_dev(Core, Display, TEXT("ACleanSoftTissueUnit::ApplySpineByTag empty spine tag skipped unit=%s"), *UnitDisplayName);
		return false;
	}

	if (!SpineRegistry)
	{
		//无头测试直接生成原生C++类时总表为空, 静默跳过表现层而不阻断逻辑
		print_dev(Core, Display, TEXT("ACleanSoftTissueUnit::ApplySpineByTag registry not configured tag=%s"), *InSpineTag.ToString());
		return false;
	}

	FUnitSpineAssetEntry ResolvedEntry;
	FGameplayTag MatchedTag;
	if (!SpineRegistry->ResolveSpineAssetByTag(InSpineTag, ResolvedEntry, MatchedTag))
	{
		print(Core, Warning, TEXT("ACleanSoftTissueUnit::ApplySpineByTag no spine asset matched tag=%s"), *InSpineTag.ToString());
		return false;
	}

	print_dev(Core, Display, TEXT("ACleanSoftTissueUnit::ApplySpineByTag resolved requestTag=%s matchedTag=%s"),
		*InSpineTag.ToString(), *MatchedTag.ToString());
	return VisualComponent->ApplySpineAsset(ResolvedEntry);
}

//转发播放约定名称的2D动作
bool ACleanSoftTissueUnit::PlayAnimationByName(FName AnimationName, bool bLoop)
{
	return VisualComponent ? VisualComponent->PlayAnimationByName(AnimationName, bLoop) : false;
}

//按语义槽位转发播放2D动作
bool ACleanSoftTissueUnit::PlaySemanticAnimation(ECleanSoftTissueUnitAnimSlot AnimationSlot, bool bLoop)
{
	return VisualComponent ? VisualComponent->PlaySemanticAnimation(AnimationSlot, bLoop) : false;
}

//同步战斗倍速到骨骼动画播放速率
void ACleanSoftTissueUnit::SetPlaybackRate(float InPlaybackRate)
{
	if (VisualComponent)
	{
		VisualComponent->SetPlaybackRate(InPlaybackRate);
	}
}

//冻结或恢复骨骼动画时间轴
void ACleanSoftTissueUnit::SetAnimationPaused(bool bInPaused)
{
	if (VisualComponent)
	{
		VisualComponent->SetAnimationPaused(bInPaused);
	}
}

//切换2D视觉朝向
void ACleanSoftTissueUnit::SetFacing(ECleanSoftTissueUnitFacing InFacing)
{
	if (VisualComponent)
	{
		VisualComponent->SetFacing(InFacing);
	}
}

//查询当前2D视觉朝向, 缺少视觉组件时按朝右兜底
ECleanSoftTissueUnitFacing ACleanSoftTissueUnit::GetFacing() const
{
	return VisualComponent ? VisualComponent->GetFacing() : ECleanSoftTissueUnitFacing::Right;
}

//设置单位显示名
void ACleanSoftTissueUnit::SetUnitDisplayName(const FString& InDisplayName)
{
	UnitDisplayName = InDisplayName;
}

//获取单位显示名
const FString& ACleanSoftTissueUnit::GetUnitDisplayName() const
{
	return UnitDisplayName;
}

//获取当前记录的骨骼标签
FGameplayTag ACleanSoftTissueUnit::GetSpineTag() const
{
	return SpineTag;
}

//获取2D视觉表现组件
UCleanSoftTissueUnitVisualComponent* ACleanSoftTissueUnit::GetVisualComponent() const
{
	return VisualComponent;
}

//将行动标签转发给当前玩法绑定的执行回调, Base层不直接依赖任何玩法组件
bool ACleanSoftTissueUnit::ExecuteActionByTag(const FGameplayTag& ActionTag)
{
	if (!ActionTag.IsValid() || !ActionHandler.IsBound())
	{
		print_dev(Core, Warning, TEXT("ACleanSoftTissueUnit::ExecuteActionByTag unbound handler or invalid tag unit=%s tag=%s"),
			*UnitDisplayName, *ActionTag.ToString());
		return false;
	}
	return ActionHandler.Execute(ActionTag);
}

//绑定当前玩法的动作执行回调
void ACleanSoftTissueUnit::SetActionHandler(FCleanSoftTissueUnitActionHandler InActionHandler)
{
	ActionHandler = MoveTemp(InActionHandler);
}

//解绑当前玩法的动作执行回调
void ACleanSoftTissueUnit::ClearActionHandler()
{
	ActionHandler.Unbind();
}
