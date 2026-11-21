// Emberlune - 카메라 시점 전략 (Strategy 패턴). 새 시점은 여기에 클래스를 추가하면 되고,
// UEmberCameraComponent의 전환/블렌드 코드는 건드리지 않음 (OCP).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "UObject/Object.h"
#include "Core/EmberTypes.h"
#include "CameraMode.generated.h"

class ACharacter;

/** 한 프레임의 카메라 모드 결과. */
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

	/** 캐릭터 메시가 시야를 가리지 않도록 자기 카메라에서 숨김. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	bool bHideOwnerMesh = true;

	/** 눈 위치를 캡슐 중심보다 살짝 앞으로 밂. */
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

	/** 카메라가 벽 안으로 들어가지 않게 하는 스윕의 반경. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float ProbeRadius = 12.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float PivotHeight = 60.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float FOV = 90.f;
};
