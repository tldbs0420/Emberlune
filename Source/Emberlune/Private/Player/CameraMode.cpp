#include "Player/CameraMode.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

// ---------------------------------------------------------------- 1인칭

void UFirstPersonCameraMode::ComputeView(const ACharacter* Owner, FEmberCameraView& OutView) const
{
	const FRotator ControlRotation = Owner->GetControlRotation();
	const FRotator YawRotation(0.f, ControlRotation.Yaw, 0.f);

	// 달릴 때 앞으로 숙인 가슴이 시야에 들어오지 않게 앞뒤좌우는 머리를 그대로 따라가고, 위아래 흔들림은 줄임.
	FVector Eye = Owner->GetPawnViewLocation();
	const USkeletalMeshComponent* Mesh = Owner->GetMesh();
	if (Mesh && Mesh->DoesSocketExist(HeadBone))
	{
		const FVector Head = Mesh->GetSocketLocation(HeadBone);
		Eye = FVector(Head.X, Head.Y, FMath::Lerp(Eye.Z, Head.Z + EyeUpOffset, HeadBobAmount));
	}

	OutView.Location = Eye + YawRotation.Vector() * EyeForwardOffset;
	OutView.Rotation = ControlRotation;
	OutView.FOV = FOV;
}

void UFirstPersonCameraMode::OnEnter(ACharacter* Owner)
{
	// 1인칭에서는 몸이 시선 방향을 따라감.
	Owner->bUseControllerRotationYaw = true;
	if (UCharacterMovementComponent* Movement = Owner->GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = false;
	}
}

// ---------------------------------------------------------------- 3인칭

void UThirdPersonCameraMode::ComputeView(const ACharacter* Owner, FEmberCameraView& OutView) const
{
	const FRotator ControlRotation = Owner->GetControlRotation();
	const FVector Pivot = Owner->GetActorLocation() + FVector(0.f, 0.f, PivotHeight);
	const FVector Desired = Pivot - ControlRotation.Vector() * ArmLength;

	FVector Location = Desired;

	// 캐릭터와 원하는 위치 사이에 무언가 있으면 카메라를 그 앞으로 당김.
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
	// 몸은 이동 방향으로 돌고 카메라는 자유롭게 공전함.
	Owner->bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* Movement = Owner->GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = true;
	}
}
