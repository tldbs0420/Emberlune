// Emberlune - Gameplay 계층. 카메라 모드를 소유하고, 모드 사이를 전환하며 시점을 블렌드함.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Player/CameraMode.h"
#include "EmberCameraComponent.generated.h"

UCLASS(ClassGroup = (Ember), meta = (BlueprintSpawnableComponent))
class UEmberCameraComponent : public UCameraComponent
{
	GENERATED_BODY()

public:
	UEmberCameraComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 다음 모드로 전환함. 블렌드 중에 다시 누르면 목표만 바뀜: 마지막 입력이 이김. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Camera")
	void ToggleMode();

	/** bInstant면 블렌드를 건너뜀 (저장 복원 시 사용). */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Camera")
	void SetModeById(ECameraModeId ModeId, bool bInstant);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Camera")
	ECameraModeId GetCurrentModeId() const;

protected:
	virtual void BeginPlay() override;

private:
	void SwitchTo(int32 ModeIndex, bool bInstant);

	UPROPERTY(VisibleAnywhere, Instanced, Category = "Emberlune|Camera")
	TObjectPtr<UThirdPersonCameraMode> ThirdPersonMode;

	UPROPERTY(VisibleAnywhere, Instanced, Category = "Emberlune|Camera")
	TObjectPtr<UFirstPersonCameraMode> FirstPersonMode;

	UPROPERTY(Transient)
	TArray<TScriptInterface<ICameraMode>> Modes;

	UPROPERTY(Transient)
	TScriptInterface<ICameraMode> CurrentMode;

	/** 한 모드에서 다음 모드로 블렌드하는 초. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float BlendTime = 0.35f;

	int32 CurrentModeIndex = INDEX_NONE;
	bool bIsBlending = false;
	float BlendAlpha = 1.f;

	/** 블렌드를 시작한 순간의 시점 / 지난 프레임에 적용한 시점. */
	FEmberCameraView BlendFrom;
	FEmberCameraView LastView;
	bool bHasLastView = false;
};
