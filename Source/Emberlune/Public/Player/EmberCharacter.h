// Emberlune - Gameplay layer. Performs movement and decides what is possible in the current movement state
// (Information Expert). Owns the camera and interaction components.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EmberCharacter.generated.h"

class UEmberCameraComponent;
class UInteractionComponent;
class UNavigationInvokerComponent;

UENUM(BlueprintType)
enum class EEmberMovementState : uint8
{
	Walk,
	Sprint,
	Falling
};

UCLASS()
class AEmberCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEmberCharacter();

	/** Input.X = right, Input.Y = forward, relative to the view yaw. */
	void Move(FVector2D Input);
	void Look(FVector2D Input);
	void SetSprint(bool bOn);

	/** Jumps only from the ground and only when movement is allowed. */
	void TryJump();
	void StopJump();

	UFUNCTION(BlueprintPure, Category = "Emberlune|Character")
	bool CanMove() const { return bCanMove; }

	void SetCanMove(bool bInCanMove);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Character")
	EEmberMovementState GetMovementState() const { return MovementState; }

	UEmberCameraComponent* GetEmberCamera() const { return CameraComponent; }
	UInteractionComponent* GetInteraction() const { return InteractionComponent; }

protected:
	virtual void BeginPlay() override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

private:
	void RefreshMovementState();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Emberlune|Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEmberCameraComponent> CameraComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Emberlune|Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInteractionComponent> InteractionComponent;

	/** Navmesh is generated around the player so NPCs and monsters near them can path. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Emberlune|Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNavigationInvokerComponent> NavigationInvoker;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Movement")
	float WalkSpeed = 300.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Movement")
	float SprintSpeed = 600.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Movement")
	float JumpZVelocity = 500.f;

	bool bCanMove = true;
	bool bWantsSprint = false;

	EEmberMovementState MovementState = EEmberMovementState::Walk;
};
