// Emberlune - Gameplay layer. Subscribes to world time and drives the sun, sky light and night lights.
// Place one in the level and assign the directional light (its mobility must be Movable).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DayNightController.generated.h"

class ADirectionalLight;
class UCurveFloat;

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

private:
	UFUNCTION()
	void HandleHourChanged(int32 Hour);

	/** Applies sun rotation/intensity for a (fractional) hour. */
	void ApplySun(float Hour);

	UPROPERTY(EditInstanceOnly, Category = "DayNight")
	TObjectPtr<ADirectionalLight> SunLight;

	/** X = hour (0-24), Y = sun intensity. Tune the look by editing this curve asset only. */
	UPROPERTY(EditAnywhere, Category = "DayNight")
	TObjectPtr<UCurveFloat> LightCurve;

	/** Actors whose light components are on only at night (lamps, windows). */
	UPROPERTY(EditInstanceOnly, Category = "DayNight")
	TArray<TObjectPtr<AActor>> NightLights;

	/** Used when no LightCurve is assigned. */
	UPROPERTY(EditAnywhere, Category = "DayNight")
	float MaxSunIntensity = 8.f;

	/** Compass direction of sunrise. */
	UPROPERTY(EditAnywhere, Category = "DayNight")
	float SunYaw = -90.f;

	UPROPERTY(EditAnywhere, Category = "DayNight")
	float NightLightsOnHour = 19.f;

	UPROPERTY(EditAnywhere, Category = "DayNight")
	float NightLightsOffHour = 6.f;
};
