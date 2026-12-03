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

	/** 매 프레임 ComputeView 전에 호출됨 (줌 보간 등). */
	virtual void UpdateMode(float DeltaTime) {}

	/** 확대/축소 입력. 양수 = 가까이. 줌이 없는 시점은 무시함. */
	virtual void AddZoom(float Amount) {}

	virtual ECameraModeId GetModeId() const = 0;
};

UCLASS(DefaultToInstanced, EditInlineNew)
class UFirstPersonCameraMode : public UObject, public ICameraMode
{
	GENERATED_BODY()

public:
	virtual void ComputeView(const ACharacter* Owner, FEmberCameraView& OutView) const override;
	virtual void OnEnter(ACharacter* Owner) override;
	virtual ECameraModeId GetModeId() const override { return ECameraModeId::FirstPerson; }

private:
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float FOV = 95.f;

	/** 눈이 따라갈 머리 뼈. 몸은 보이고 머리만 UEmberCameraComponent가 숨김. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	FName HeadBone = TEXT("head");

	/** 머리 뼈(목덜미 위)에서 눈까지: 앞쪽 / 위쪽 cm. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float EyeForwardOffset = 14.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float EyeUpOffset = 7.f;

	/** 걸을 때 머리의 위아래 흔들림을 따라가는 정도 (0 = 고정, 1 = 그대로). 크면 멀미가 남. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float HeadBobAmount = 0.3f;
};

UCLASS(DefaultToInstanced, EditInlineNew)
class UThirdPersonCameraMode : public UObject, public ICameraMode
{
	GENERATED_BODY()

public:
	virtual void ComputeView(const ACharacter* Owner, FEmberCameraView& OutView) const override;
	virtual void OnEnter(ACharacter* Owner) override;
	virtual ECameraModeId GetModeId() const override { return ECameraModeId::ThirdPerson; }
	virtual void UpdateMode(float DeltaTime) override;
	virtual void AddZoom(float Amount) override;

private:
	/** 처음 시작할 때의 카메라 거리(cm). 이후에는 휠로 조절한 거리를 유지함. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float ArmLength = 280.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera|Zoom", meta = (ClampMin = "50"))
	float MinArmLength = 90.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera|Zoom", meta = (ClampMin = "50"))
	float MaxArmLength = 400.f;

	/** 휠 한 칸에 거리가 바뀌는 비율. 비율이라 가까울수록 세밀하게 움직임. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera|Zoom", meta = (ClampMin = "0.01", ClampMax = "1"))
	float ZoomStep = 0.12f;

	/** 목표 거리를 뒤따라가는 지연(초). 천천히 출발해 천천히 멈춤. 클수록 느긋함 (0 = 즉시). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera|Zoom", meta = (ClampMin = "0"))
	float ZoomSmoothTime = 0.2f;

	/** 카메라가 벽 안으로 들어가지 않게 하는 스윕의 반경. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float ProbeRadius = 12.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float PivotHeight = 60.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float FOV = 90.f;

	/** 휠로 정한 목표 거리 / 지금 거리. 0이면 아직 시작 전 (OnEnter에서 ArmLength로 채움). */
	float TargetArmLength = 0.f;
	float CurrentArmLength = 0.f;

	/** 거리가 변하는 속도(cm/s). 휠을 이어서 굴려도 끊기지 않게 프레임 사이에 유지함. */
	float ArmLengthVelocity = 0.f;
};
