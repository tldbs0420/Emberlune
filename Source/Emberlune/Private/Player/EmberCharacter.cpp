#include "Player/EmberCharacter.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Interaction/InteractionComponent.h"
#include "NavigationInvokerComponent.h"
#include "Audio/FootstepComponent.h"
#include "Player/EmberCameraComponent.h"

AEmberCharacter::AEmberCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	// 몸이 시선 요(yaw)를 따라갈지는 카메라 모드가 정함.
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
	// 입력을 떼면 미끄러지지 않고 감속해서 멈춤.
	MoveComp->BrakingDecelerationWalking = 2000.f;
	MoveComp->BrakingDecelerationFalling = 1500.f;

	CameraComponent = CreateDefaultSubobject<UEmberCameraComponent>(TEXT("CameraComponent"));
	CameraComponent->SetupAttachment(RootComponent);

	InteractionComponent = CreateDefaultSubobject<UInteractionComponent>(TEXT("InteractionComponent"));

	// 반경 cm: 플레이어 60 m 이내 생성, 80 m 밖은 제거.
	NavigationInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavigationInvoker"));
	NavigationInvoker->SetGenerationRadii(6000.f, 8000.f);

	FootstepComponent = CreateDefaultSubobject<UFootstepComponent>(TEXT("FootstepComponent"));
}

void AEmberCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 블루프린트 하위 클래스에서 편집한 값.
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
	// 공중에서는 CanJump()가 false라 이단 점프가 없음.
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

	// 착지하면 모드가 걷기로 돌아가므로 공중 상태가 남지 않음.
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
