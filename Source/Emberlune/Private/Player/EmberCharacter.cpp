#include "Player/EmberCharacter.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Interaction/InteractionComponent.h"
#include "NavigationInvokerComponent.h"
#include "Player/EmberCameraComponent.h"

AEmberCharacter::AEmberCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	// The camera modes decide whether the body follows the view yaw.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = true;
	MoveComp->RotationRate = FRotator(0.f, 500.f, 0.f);
	MoveComp->MaxWalkSpeed = WalkSpeed;
	MoveComp->JumpZVelocity = JumpZVelocity;
	MoveComp->AirControl = 0.35f;
	MoveComp->MinAnalogWalkSpeed = 20.f;
	// Releasing the input decelerates to a stop instead of sliding.
	MoveComp->BrakingDecelerationWalking = 2000.f;
	MoveComp->BrakingDecelerationFalling = 1500.f;

	CameraComponent = CreateDefaultSubobject<UEmberCameraComponent>(TEXT("CameraComponent"));
	CameraComponent->SetupAttachment(RootComponent);

	InteractionComponent = CreateDefaultSubobject<UInteractionComponent>(TEXT("InteractionComponent"));

	// Radius in cm: build within 60 m of the player, drop beyond 80 m.
	NavigationInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavigationInvoker"));
	NavigationInvoker->SetGenerationRadii(6000.f, 8000.f);
}

void AEmberCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Values edited on the Blueprint subclass.
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->MaxWalkSpeed = bWantsSprint ? SprintSpeed : WalkSpeed;
	MoveComp->JumpZVelocity = JumpZVelocity;

	RefreshMovementState();
}

void AEmberCharacter::Move(FVector2D Input)
{
	if (!CanMove() || !Controller)
	{
		return;
	}

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FRotationMatrix YawMatrix(YawRotation);

	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), Input.Y);
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), Input.X);
}

void AEmberCharacter::Look(FVector2D Input)
{
	AddControllerYawInput(Input.X);
	AddControllerPitchInput(Input.Y);
}

void AEmberCharacter::SetSprint(bool bOn)
{
	bWantsSprint = bOn && CanMove();
	GetCharacterMovement()->MaxWalkSpeed = bWantsSprint ? SprintSpeed : WalkSpeed;
	RefreshMovementState();
}

void AEmberCharacter::TryJump()
{
	// CanJump() is false in the air, so there is no double jump.
	if (CanMove() && MovementState != EEmberMovementState::Falling && CanJump())
	{
		Jump();
	}
}

void AEmberCharacter::StopJump()
{
	StopJumping();
}

void AEmberCharacter::SetCanMove(bool bInCanMove)
{
	bCanMove = bInCanMove;
	if (!bCanMove)
	{
		SetSprint(false);
		StopJumping();
	}
}

void AEmberCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);

	// Landing switches the mode back to walking, so no airborne state is left behind.
	RefreshMovementState();
}

void AEmberCharacter::RefreshMovementState()
{
	if (GetCharacterMovement()->IsFalling())
	{
		MovementState = EEmberMovementState::Falling;
	}
	else
	{
		MovementState = bWantsSprint ? EEmberMovementState::Sprint : EEmberMovementState::Walk;
	}
}
