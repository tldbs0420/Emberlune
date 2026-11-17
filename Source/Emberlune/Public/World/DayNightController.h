// Emberlune - Gameplay layer. Subscribes to world time and drives the sun, the moon, sky light and night lights.
// Place one in the level (not spatially loaded) and assign the directional lights (Mobility: Movable).
//
// The visible moon and the moonlight are separate on purpose:
//   - MoonDisc: an unlit disc kept far away in the moon's direction. It rises and sets like the sun
//     and costs no shadows.
//   - MoonLight: a directional light that follows the visible moon but never goes lower than
//     MinMoonLightElevation and turns only in MoonLightStepDegrees steps, so night shadows stay stable
//     (virtual shadow map caches survive) and never stretch across the whole map.
// Sun and moon light cross-fade around dusk and dawn, so there is no moment with neither.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DayNightController.generated.h"

class ADirectionalLight;
class UCurveFloat;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class ADayNightController : public AActor
{
	GENERATED_BODY()

public:
	ADayNightController();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	UFUNCTION()
	void HandleHourChanged(int32 Hour);

	/** Applies sun, moon light and moon disc for a (fractional) hour. */
	void ApplyTime(float Hour);

	/** Unit vector from the ground towards the sun at Hour (tilted sun path, see SunPathTilt). */
	FVector ComputeSunDirection(float Hour) const;

	/** Keeps the moon disc in the moon's direction around the camera. */
	void UpdateMoonDisc(const FVector& MoonDirection);

	/** Points the light so that it shines along -DirectionToSource (only if it moved more than StepDegrees). */
	static void AimLight(ADirectionalLight* Light, const FVector& DirectionToSource, float StepDegrees, FVector& InOutLastDirection);

	/** Sets the intensity and hides the light when it is off, which also skips its shadow maps. */
	static void SetLightIntensity(ADirectionalLight* Light, float Intensity);

	// ---- Sun

	UPROPERTY(EditInstanceOnly, Category = "Emberlune|DayNight|Sun")
	TObjectPtr<ADirectionalLight> SunLight;

	/** Used when no LightCurve is assigned. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Sun")
	float MaxSunIntensity = 8.f;

	/** X = hour (0-24), Y = sun intensity. Overrides MaxSunIntensity when set. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Sun")
	TObjectPtr<UCurveFloat> LightCurve;

	/**
	 * Yaw of the sunlight at sunrise (the light shines away from the sunrise point).
	 * -90 = sun rises at +Y; with +X = north that is the east.
	 */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Sun")
	float SunYaw = -90.f;

	/**
	 * Degrees the sun path leans towards the south (like a latitude): 0 = straight overhead at noon,
	 * 30 = noon sun 60 degrees high in the south, so midday shadows point north instead of straight down.
	 */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Sun", meta = (ClampMin = "0", ClampMax = "80"))
	float SunPathTilt = 30.f;

	/** The sun turns only after moving this much; fewer shadow-cache rebuilds. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Sun", meta = (ClampMin = "0"))
	float SunStepDegrees = 0.2f;

	// ---- Moon

	/** Directional light for the night (Movable, bluish, Atmosphere Sun Light off - the disc is the moon). */
	UPROPERTY(EditInstanceOnly, Category = "Emberlune|DayNight|Moon")
	TObjectPtr<ADirectionalLight> MoonLight;

	/** Moon light intensity in the middle of the night. Keep it far below the sun. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon")
	float MaxMoonIntensity = 0.5f;

	/** The moonlight never comes from lower than this, even when the visible moon is near the horizon. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon", meta = (ClampMin = "5", ClampMax = "90"))
	float MinMoonLightElevation = 25.f;

	/** The moonlight turns only after the moon moved this much. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon", meta = (ClampMin = "0"))
	float MoonLightStepDegrees = 1.f;

	/**
	 * Width of the dusk/dawn cross-fade, as sun height (sine of the sun angle).
	 * 0.26 = the moonlight starts fading in about an hour before sunset and is full an hour after it.
	 */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon", meta = (ClampMin = "0.01", ClampMax = "1"))
	float TwilightBlend = 0.26f;

	/** Mesh of the visible moon: a plane facing +Z (e.g. /Engine/BasicShapes/Plane). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon")
	TObjectPtr<UStaticMesh> MoonMesh;

	/** Unlit material of the visible moon (fog off, so it is not washed out). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon")
	TObjectPtr<UMaterialInterface> MoonMaterial;

	/** Apparent size of the moon disc in degrees (the real moon is 0.5; games use 2-4). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon", meta = (ClampMin = "0.1", ClampMax = "20"))
	float MoonAngularSize = 3.f;

	/** How far from the camera the disc is drawn (cm). Must stay inside the far clip distance. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon", meta = (ClampMin = "10000"))
	float MoonDistance = 1000000.f;

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|DayNight|Moon")
	TObjectPtr<UStaticMeshComponent> MoonDisc;

	// ---- Night lights

	/** Actors whose light components are on only at night (lamps, windows). */
	UPROPERTY(EditInstanceOnly, Category = "Emberlune|DayNight|NightLights")
	TArray<TObjectPtr<AActor>> NightLights;

	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|NightLights")
	float NightLightsOnHour = 19.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|NightLights")
	float NightLightsOffHour = 6.f;

	/** Last directions actually applied (zero = never). */
	FVector LastSunDirection = FVector::ZeroVector;
	FVector LastMoonLightDirection = FVector::ZeroVector;
};
