#include "Player/CameraMode.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

// ---------------------------------------------------------------- First person

void UFirstPersonCameraMode::ComputeView(const ACharacter* Owner, FEmberCameraView& OutView) const
{
	const FRotator ControlRotation = Owner->GetControlRotation();
	const FRotator YawRotation(0.f, ControlRotation.Yaw, 0.f);

	OutView.Location = Owner->GetPawnViewLocation() + YawRotation.Vector() * EyeForwardOffset;
	OutView.Rotation = ControlRotation;
	OutView.FOV = FOV;
}

void UFirstPersonCameraMode::OnEnter(ACharacter* Owner)
{
	if (bHideOwnerMesh && Owner->GetMesh())
	{
		Owner->GetMesh()->SetOwnerNoSee(true);
	}

	// The body follows the view direction in first person.
	Owner->bUseControllerRotationYaw = true;
	if (UCharacterMovementComponent* Movement = Owner->GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = false;
	}
}

void UFirstPersonCameraMode::OnExit(ACharacter* Owner)
{
	if (Owner->GetMesh())
	{
		Owner->GetMesh()->SetOwnerNoSee(false);
	}
}

// ---------------------------------------------------------------- Third person

void UThirdPersonCameraMode::ComputeView(const ACharacter* Owner, FEmberCameraView& OutView) const
{
	const FRotator ControlRotation = Owner->GetControlRotation();
	const FVector Pivot = Owner->GetActorLocation() + FVector(0.f, 0.f, PivotHeight);
	const FVector Desired = Pivot - ControlRotation.Vector() * ArmLength;

	FVector Location = Desired;

	// Pull the camera in front of anything between the character and the desired position.
	if (const UWorld* World = Owner->GetWorld())
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(EmberCameraProbe), false, Owner);
		if (World->SweepSingleByChannel(Hit, Pivot, Desired, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(ProbeRadius), Params))
		{
			Location = Hit.Location;
		}
	}

	OutView.Location = Location;
	OutView.Rotation = ControlRotation;
	OutView.FOV = FOV;
}

void UThirdPersonCameraMode::OnEnter(ACharacter* Owner)
{
	// The body turns toward the movement direction and the camera orbits freely.
	Owner->bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* Movement = Owner->GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = true;
	}
}
