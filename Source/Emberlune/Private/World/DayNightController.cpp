#include "World/DayNightController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "World/WorldTimeSubsystem.h"

ADayNightController::ADayNightController()
{
	PrimaryActorTick.bCanEverTick = true;
	// The sky only needs to move smoothly, not every frame.
	PrimaryActorTick.TickInterval = 0.05f;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// The visible moon: placed in world space every tick, never casts or receives anything.
	MoonDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MoonDisc"));
	MoonDisc->SetupAttachment(RootComponent);
	MoonDisc->SetUsingAbsoluteLocation(true);
	MoonDisc->SetUsingAbsoluteRotation(true);
	MoonDisc->SetUsingAbsoluteScale(true);
	MoonDisc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MoonDisc->SetGenerateOverlapEvents(false);
	MoonDisc->SetCanEverAffectNavigation(false);
	MoonDisc->SetCastShadow(false);
	MoonDisc->bReceivesDecals = false;
	MoonDisc->bAffectDynamicIndirectLighting = false;
	MoonDisc->bAffectDistanceFieldLighting = false;
	MoonDisc->bVisibleInRayTracing = false;
	MoonDisc->SetHiddenInGame(true);
}

void ADayNightController::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (MoonDisc)
	{
		MoonDisc->SetStaticMesh(MoonMesh);
		MoonDisc->SetMaterial(0, MoonMaterial);
	}
}

void ADayNightController::BeginPlay()
{
	Super::BeginPlay();

	if (MoonDisc)
	{
		MoonDisc->SetHiddenInGame(!MoonMesh);
	}

	if (UWorldTimeSubsystem* Time = GetWorld()->GetSubsystem<UWorldTimeSubsystem>())
	{
		Time->OnHourChanged.AddDynamic(this, &ADayNightController::HandleHourChanged);

		// Start (and loaded games) immediately show the environment of the current time.
		ApplyTime(Time->GetCurrentHour());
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
		ApplyTime(Time->GetCurrentHour());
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

FVector ADayNightController::ComputeSunDirection(float Hour) const
{
	// Compass axes derived from SunYaw: the light shines away from the sunrise point.
	const FVector East = -FRotator(0.f, SunYaw, 0.f).Vector();
	const FVector South = FRotator(0.f, 90.f, 0.f).RotateVector(East);
	const FVector Up = FVector::UpVector;

	// The sun circles once a day: 06:00 east horizon, 12:00 highest (leaning south by SunPathTilt),
	// 18:00 west horizon, 00:00 lowest below the ground.
	const float Angle = FMath::DegreesToRadians((Hour - 6.f) / 24.f * 360.f);
	const float Tilt = FMath::DegreesToRadians(SunPathTilt);
	const FVector Zenith = Up * FMath::Cos(Tilt) + South * FMath::Sin(Tilt);

	return (East * FMath::Cos(Angle) + Zenith * FMath::Sin(Angle)).GetSafeNormal();
}

void ADayNightController::ApplyTime(float Hour)
{
	const FVector SunDirection = ComputeSunDirection(Hour);

	// 1 when the sun path is highest, 0 at sunrise/sunset, negative at night.
	const float SunHeight = FMath::Sin(FMath::DegreesToRadians((Hour - 6.f) / 24.f * 360.f));

	// Sun.
	const float SunIntensity = LightCurve
		? LightCurve->GetFloatValue(Hour)
		: FMath::Max(0.f, SunHeight) * MaxSunIntensity;
	if (SunIntensity > KINDA_SMALL_NUMBER)
	{
		AimLight(SunLight, SunDirection, SunStepDegrees, LastSunDirection);
	}
	SetLightIntensity(SunLight, SunIntensity);

	// The moon (always full) is where the sun is 12 hours later: it rises in the east at dusk,
	// crosses the southern sky at midnight and sets in the west at dawn.
	const FVector MoonDirection = ComputeSunDirection(Hour + 12.f);
	UpdateMoonDisc(MoonDirection);

	// Moonlight: the moon's compass direction, but never from lower than MinMoonLightElevation.
	const float MinElevation = FMath::DegreesToRadians(MinMoonLightElevation);
	FVector MoonLightDirection = MoonDirection;
	if (FMath::Asin(FMath::Clamp(MoonLightDirection.Z, -1.f, 1.f)) < MinElevation)
	{
		FVector Horizontal(MoonDirection.X, MoonDirection.Y, 0.f);
		Horizontal = Horizontal.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		MoonLightDirection = Horizontal * FMath::Cos(MinElevation) + FVector::UpVector * FMath::Sin(MinElevation);
	}

	// Cross-fade: the moonlight is fading in while the sun is still up, so dusk is never black.
	const float MoonWeight = 1.f - FMath::SmoothStep(-TwilightBlend, TwilightBlend, SunHeight);
	const float MoonIntensity = MoonWeight * MaxMoonIntensity;
	if (MoonIntensity > KINDA_SMALL_NUMBER)
	{
		AimLight(MoonLight, MoonLightDirection, MoonLightStepDegrees, LastMoonLightDirection);
	}
	SetLightIntensity(MoonLight, MoonIntensity);
}

void ADayNightController::UpdateMoonDisc(const FVector& MoonDirection)
{
	if (!MoonDisc || !MoonMesh)
	{
		return;
	}

	// Below the horizon the terrain hides it anyway; hiding it avoids seeing it through gaps.
	const bool bAboveHorizon = MoonDirection.Z > -0.05f;
	MoonDisc->SetHiddenInGame(!bAboveHorizon);
	if (!bAboveHorizon)
	{
		return;
	}

	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return;
	}

	// A plane of 100 cm, scaled so that it covers MoonAngularSize degrees at MoonDistance.
	const float Diameter = 2.f * MoonDistance * FMath::Tan(FMath::DegreesToRadians(MoonAngularSize * 0.5f));
	const float Scale = Diameter / 100.f;

	MoonDisc->SetWorldLocationAndRotation(
		Camera->GetCameraLocation() + MoonDirection * MoonDistance,
		FRotationMatrix::MakeFromZ(-MoonDirection).Rotator());
	MoonDisc->SetWorldScale3D(FVector(Scale));
}

void ADayNightController::AimLight(ADirectionalLight* Light, const FVector& DirectionToSource, float StepDegrees, FVector& InOutLastDirection)
{
	if (!Light)
	{
		return;
	}

	// Moving a directional light invalidates its cached shadows, so small moves are skipped.
	const bool bFirst = InOutLastDirection.IsNearlyZero();
	const float CosStep = FMath::Cos(FMath::DegreesToRadians(StepDegrees));
	if (!bFirst && FVector::DotProduct(InOutLastDirection, DirectionToSource) > CosStep)
	{
		return;
	}

	InOutLastDirection = DirectionToSource;
	Light->SetActorRotation(FRotationMatrix::MakeFromX(-DirectionToSource).Rotator());
}

void ADayNightController::SetLightIntensity(ADirectionalLight* Light, float Intensity)
{
	ULightComponent* Component = Light ? Light->GetLightComponent() : nullptr;
	if (!Component)
	{
		return;
	}

	Component->SetIntensity(Intensity);

	const bool bVisible = Intensity > KINDA_SMALL_NUMBER;
	if (Component->IsVisible() != bVisible)
	{
		Component->SetVisibility(bVisible);
	}
}
