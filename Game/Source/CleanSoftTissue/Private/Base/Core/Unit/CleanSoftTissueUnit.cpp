#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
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
		UnitCapsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (USkeletalMeshComponent* UnitMesh = GetMesh())
	{
		UnitMesh->SetHiddenInGame(true);
		UnitMesh->SetComponentTickEnabled(false);
	}

	if (UCharacterMovementComponent* UnitMovement = GetCharacterMovement())
	{
		UnitMovement->SetPlaneConstraintEnabled(true);
		UnitMovement->SetPlaneConstraintNormal(FVector(0.0f, 1.0f, 0.0f));
		UnitMovement->GravityScale = 0.0f;
		UnitMovement->DefaultLandMovementMode = MOVE_None;
		UnitMovement->SetMovementMode(MOVE_None);
		UnitMovement->SetComponentTickEnabled(false);
	}
}

//应用单位GameplayTag并同步加载对应Spine骨骼
void ACleanSoftTissueUnit::ApplyGamePlayTag(const FGameplayTag& InGamePlayTag)
{
	GamePlayTag = InGamePlayTag;
	if (!VisualComponent)
	{
		print(Core, Error, TEXT("ACleanSoftTissueUnit::ApplyGamePlayTag missing visual component unit=%s"), *UnitDisplayName);
		return;
	}
	VisualComponent->FindOneSpineByTag(GamePlayTag);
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

//获取2D视觉表现组件
UCleanSoftTissueUnitVisualComponent* ACleanSoftTissueUnit::GetVisualComponent() const
{
	return VisualComponent;
}
