#include "Player/EmberCameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UEmberCameraComponent::UEmberCameraComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	// After the character has moved this frame.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	bUsePawnControlRotation = false;
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);

	ThirdPersonMode = CreateDefaultSubobject<UThirdPersonCameraMode>(TEXT("ThirdPersonMode"));
	FirstPersonMode = CreateDefaultSubobject<UFirstPersonCameraMode>(TEXT("FirstPersonMode"));
}

void UEmberCameraComponent::BeginPlay()
{
	Super::BeginPlay();

	Modes.Reset();
	Modes.Add(TScriptInterface<ICameraMode>(ThirdPersonMode.Get()));
	Modes.Add(TScriptInterface<ICameraMode>(FirstPersonMode.Get()));

	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			AddTickPrerequisiteComponent(Movement);
		}
	}

	SwitchTo(0, true);
}

ECameraModeId UEmberCameraComponent::GetCurrentModeId() const
{
	return CurrentMode ? CurrentMode->GetModeId() : ECameraModeId::ThirdPerson;
}

void UEmberCameraComponent::ToggleMode()
{
	if (Modes.Num() > 0)
	{
		SwitchTo((CurrentModeIndex + 1) % Modes.Num(), false);
	}
}

void UEmberCameraComponent::SetModeById(ECameraModeId ModeId, bool bInstant)
{
	for (int32 Index = 0; Index < Modes.Num(); ++Index)
	{
		if (Modes[Index] && Modes[Index]->GetModeId() == ModeId)
		{
			SwitchTo(Index, bInstant);
			return;
		}
	}
}

void UEmberCameraComponent::SwitchTo(int32 ModeIndex, bool bInstant)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Modes.IsValidIndex(ModeIndex) || !Modes[ModeIndex])
	{
		return;
	}

	if (ModeIndex == CurrentModeIndex)
	{
		if (bInstant)
		{
			bIsBlending = false;
		}
		return;
	}

	if (CurrentMode)
	{
		CurrentMode->OnExit(Character);
	}

	CurrentModeIndex = ModeIndex;
	CurrentMode = Modes[ModeIndex];
	CurrentMode->OnEnter(Character);

	// Blend from wherever the camera is right now, so repeated input never causes a jump.
	if (bInstant || !bHasLastView || BlendTime <= 0.f)
	{
		bIsBlending = false;
		BlendAlpha = 1.f;
	}
	else
	{
		BlendFrom = LastView;
		BlendAlpha = 0.f;
		bIsBlending = true;
	}
}

void UEmberCameraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !CurrentMode)
	{
		return;
	}

	FEmberCameraView Target;
	CurrentMode->ComputeView(Character, Target);

	FEmberCameraView Final = Target;
	if (bIsBlending)
	{
		BlendAlpha = FMath::Min(1.f, BlendAlpha + DeltaTime / BlendTime);
		const float Alpha = FMath::SmoothStep(0.f, 1.f, BlendAlpha);

		Final.Location = FMath::Lerp(BlendFrom.Location, Target.Location, Alpha);
		Final.Rotation = FQuat::Slerp(BlendFrom.Rotation.Quaternion(), Target.Rotation.Quaternion(), Alpha).Rotator();
		Final.FOV = FMath::Lerp(BlendFrom.FOV, Target.FOV, Alpha);

		if (BlendAlpha >= 1.f)
		{
			bIsBlending = false;
		}
	}

	SetWorldLocationAndRotation(Final.Location, Final.Rotation);
	SetFieldOfView(Final.FOV);

	LastView = Final;
	bHasLastView = true;
}
