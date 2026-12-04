#include "Base/Core/Unit/CleanSoftTissueUnit.h"
#include "AbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueAbilitySystemComponent.h"
#include "Base/Core/Unit/Ability/CleanSoftTissueUnitAttributeSet.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

//*******************************************************************初始化*******************************************************************//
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

void ACleanSoftTissueUnit::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	EnsureAbilitySystemReady();
}
//*******************************************************************初始化*******************************************************************//


//*******************************************************************GamePlayTag*******************************************************************//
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
//*******************************************************************GamePlayTag*******************************************************************//


//*******************************************************************ASC与面板属性集*******************************************************************//
UAbilitySystemComponent* ACleanSoftTissueUnit::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

UCleanSoftTissueAbilitySystemComponent* ACleanSoftTissueUnit::GetUnitAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

UCleanSoftTissueUnitAttributeSet* ACleanSoftTissueUnit::GetUnitAttributeSet() const
{
	return UnitAttributeSet;
}
//*******************************************************************ASC与面板属性集*******************************************************************//


//*******************************************************************Spine*******************************************************************//
UCleanSoftTissueUnitVisualComponent* ACleanSoftTissueUnit::GetVisualComponent() const
{
	return VisualComponent;
}
//*******************************************************************Spine*******************************************************************//


//*******************************************************************DisplayName*******************************************************************//
void ACleanSoftTissueUnit::SetUnitDisplayName(const FString& InDisplayName)
{
	UnitDisplayName = InDisplayName;
}

const FString& ACleanSoftTissueUnit::GetUnitDisplayName() const
{
	return UnitDisplayName;
}
//*******************************************************************DisplayName*******************************************************************//


//*******************************************************************ASC就绪*******************************************************************//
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
//*******************************************************************ASC就绪*******************************************************************//
