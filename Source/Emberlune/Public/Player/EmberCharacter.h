// Emberlune - Gameplay 계층. 이동을 수행하고 현재 이동 상태에서 가능한 것을 판단함
// (Information Expert). 카메라와 상호작용 컴포넌트를 소유함.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EmberCharacter.generated.h"

class UEmberCameraComponent;
class UInteractionComponent;
class UFootstepComponent;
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

	/** Input.X = 오른쪽, Input.Y = 앞쪽 (시선 요 기준). */
	void Move(FVector2D Input);
	void Look(FVector2D Input);
	void SetSprint(bool bOn);

	/** 땅에서만, 이동이 허용될 때만 점프함. */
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

	/** 플레이어 주변에 내비메시를 생성해 근처 NPC와 몬스터가 경로를 찾을 수 있게 함. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Emberlune|Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNavigationInvokerComponent> NavigationInvoker;

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UFootstepComponent> FootstepComponent;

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
