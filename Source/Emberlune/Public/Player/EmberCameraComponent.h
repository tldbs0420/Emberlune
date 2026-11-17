// Emberlune - Gameplay layer. Owns the camera modes, switches between them and blends the view.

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

	/** Switches to the next mode. Pressing again during a blend simply retargets it: the last input wins. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Camera")
	void ToggleMode();

	/** bInstant skips the blend (used when restoring a save). */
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

	/** Seconds to blend from one mode to the next. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float BlendTime = 0.35f;

	int32 CurrentModeIndex = INDEX_NONE;
	bool bIsBlending = false;
	float BlendAlpha = 1.f;

	/** View at the moment the blend started / view applied last frame. */
	FEmberCameraView BlendFrom;
	FEmberCameraView LastView;
	bool bHasLastView = false;
};
