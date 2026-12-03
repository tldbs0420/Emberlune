#include "Audio/FootstepComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "LandscapeHeightfieldCollisionComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Audio/EmberSoundSubsystem.h"
#include "Core/EmberDataSettings.h"

void UFootstepComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->LandedDelegate.AddDynamic(this, &UFootstepComponent::HandleLanded);
	}
}

void UFootstepComponent::HandleStep()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (Movement && Movement->IsMovingOnGround() && GetWorld()->GetTimeSeconds() - LastStepTime >= MinStepInterval)
	{
		PlayFootstep(Movement->Velocity.Size2D() > RunSoundSpeed ? TEXT("_Run") : TEXT(""));
	}
}

void UFootstepComponent::HandleLanded(const FHitResult& Hit)
{
	PlayFootstep(TEXT("_Land"));
}

void UFootstepComponent::PlayFootstep(const TCHAR* Suffix)
{
	LastStepTime = GetWorld()->GetTimeSeconds();

	FVector Location;
	const FName SoundId = FindSurfaceSound(Location);
	const UGameInstance* GameInstance = GetWorld()->GetGameInstance();
	UEmberSoundSubsystem* Sounds = GameInstance ? GameInstance->GetSubsystem<UEmberSoundSubsystem>() : nullptr;
	if (Sounds && !SoundId.IsNone())
	{
		Sounds->PlaySoundAt(FName(SoundId.ToString() + Suffix), GetWorld(), Location);
	}
}

FName UFootstepComponent::FindSurfaceSound(FVector& OutLocation) const
{
	const ACharacter* Character = CastChecked<ACharacter>(GetOwner());
	const FVector Start = Character->GetActorLocation();
	const float Depth = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 50.f;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(Footstep), false, Character);
	Params.bReturnPhysicalMaterial = true;
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, Start - FVector(0.f, 0.f, Depth), ECC_Pawn, Params))
	{
		return NAME_None;
	}
	OutLocation = Hit.ImpactPoint;

	if (const UPhysicalMaterial* Material = Hit.PhysMaterial.Get())
	{
		if (const FName* SoundId = UEmberDataSettings::Get()->FootstepSounds.Find(TSoftObjectPtr<UPhysicalMaterial>(FSoftObjectPath(Material))))
		{
			return *SoundId;
		}
	}

	// 재질 정보가 없는 바닥: 지형은 풀, 건물/사원 같은 메시는 돌.
	return Cast<ULandscapeHeightfieldCollisionComponent>(Hit.GetComponent()) ? EmberSounds::FootstepGrass : EmberSounds::FootstepStone;
}
