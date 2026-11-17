// Emberlune - camera view strategies (Strategy pattern). A new view is added by adding a class here;
// UEmberCameraComponent's switching/blending code stays untouched (OCP).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "UObject/Object.h"
#include "Core/EmberTypes.h"
#include "CameraMode.generated.h"

class ACharacter;

/** Result of a camera mode for one frame. */
struct FEmberCameraView
{
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	float FOV = 90.f;
};

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UCameraMode : public UInterface
{
	GENERATED_BODY()
};

class ICameraMode
{
	GENERATED_BODY()

public:
	virtual void ComputeView(const ACharacter* Owner, FEmberCameraView& OutView) const = 0;
	virtual void OnEnter(ACharacter* Owner) {}
	virtual void OnExit(ACharacter* Owner) {}
	virtual ECameraModeId GetModeId() const = 0;
};

UCLASS(DefaultToInstanced, EditInlineNew)
class UFirstPersonCameraMode : public UObject, public ICameraMode
{
	GENERATED_BODY()

public:
	virtual void ComputeView(const ACharacter* Owner, FEmberCameraView& OutView) const override;
	virtual void OnEnter(ACharacter* Owner) override;
	virtual void OnExit(ACharacter* Owner) override;
	virtual ECameraModeId GetModeId() const override { return ECameraModeId::FirstPerson; }

private:
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float FOV = 95.f;

	/** Hides the character mesh from its own camera so it does not block the view. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	bool bHideOwnerMesh = true;

	/** Pushes the eye slightly forward of the capsule centre. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float EyeForwardOffset = 10.f;
};

UCLASS(DefaultToInstanced, EditInlineNew)
class UThirdPersonCameraMode : public UObject, public ICameraMode
{
	GENERATED_BODY()

public:
	virtual void ComputeView(const ACharacter* Owner, FEmberCameraView& OutView) const override;
	virtual void OnEnter(ACharacter* Owner) override;
	virtual ECameraModeId GetModeId() const override { return ECameraModeId::ThirdPerson; }

private:
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float ArmLength = 400.f;

	/** Radius of the sweep that keeps the camera out of walls. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float ProbeRadius = 12.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float PivotHeight = 60.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float FOV = 90.f;
};
