#include "World/DayNightController.h"
#include "Components/LightComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "World/WorldTimeSubsystem.h"

ADayNightController::ADayNightController()
{
	PrimaryActorTick.bCanEverTick = true;
	// The sun only needs to move smoothly, not every frame.
	PrimaryActorTick.TickInterval = 0.05f;
}

void ADayNightController::BeginPlay()
{
	Super::BeginPlay();

	if (UWorldTimeSubsystem* Time = GetWorld()->GetSubsystem<UWorldTimeSubsystem>())
	{
		Time->OnHourChanged.AddDynamic(this, &ADayNightController::HandleHourChanged);

		// Start (and loaded games) immediately show the environment of the current time.
		ApplySun(Time->GetCurrentHour());
		HandleHourChanged(FMath::FloorToInt(Time->GetCurrentHour()));
	}
}

void ADayNightController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		if (UWorldTimeSubsystem* Time = World->GetSubsystem<UWorldTimeSubsystem>())
		{
			Time->OnHourChanged.RemoveDynamic(this, &ADayNightController::HandleHourChanged);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void ADayNightController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Reads the same world time the NPC schedules use; only the interpolation between hours happens here.
	if (const UWorldTimeSubsystem* Time = GetWorld()->GetSubsystem<UWorldTimeSubsystem>())
	{
		ApplySun(Time->GetCurrentHour());
	}
}

void ADayNightController::HandleHourChanged(int32 Hour)
{
	const bool bNight = UWorldTimeSubsystem::IsHourInRange(static_cast<float>(Hour), NightLightsOnHour, NightLightsOffHour);

	for (AActor* LightActor : NightLights)
	{
		if (!IsValid(LightActor))
		{
			continue;
		}

		TInlineComponentArray<ULightComponent*> LightComponents;
		LightActor->GetComponents(LightComponents);
		for (ULightComponent* Light : LightComponents)
		{
			Light->SetVisibility(bNight);
		}
	}
}

void ADayNightController::ApplySun(float Hour)
{
	if (!SunLight)
	{
		return;
	}

	// 06:00 sunrise (pitch 0), 12:00 overhead (pitch -90), 18:00 sunset (pitch -180).
	const float Angle = (Hour - 6.f) / 24.f * 360.f;
	SunLight->SetActorRotation(FRotator(-Angle, SunYaw, 0.f));

	float Intensity;
	if (LightCurve)
	{
		Intensity = LightCurve->GetFloatValue(Hour);
	}
	else
	{
		Intensity = FMath::Max(0.f, FMath::Sin((Hour - 6.f) / 12.f * UE_PI)) * MaxSunIntensity;
	}

	if (ULightComponent* Light = SunLight->GetLightComponent())
	{
		Light->SetIntensity(Intensity);
	}
}
