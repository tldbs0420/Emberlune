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
	// 하늘은 매 프레임이 아니라 부드럽게만 움직이면 됨.
	PrimaryActorTick.TickInterval = 0.05f;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// 보이는 달: 매 틱 월드 공간에 배치되며, 그림자를 만들거나 받지 않음.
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

		// 시작할 때(불러온 게임 포함) 현재 시각의 환경을 바로 보여 줌.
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

	// NPC 일정과 같은 월드 시간을 읽음. 여기서는 시각 사이의 보간만 함.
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
	// SunYaw로부터 방위 축을 구함: 빛은 해 뜨는 지점의 반대 방향으로 비춤.
	const FVector East = -FRotator(0.f, SunYaw, 0.f).Vector();
	const FVector South = FRotator(0.f, 90.f, 0.f).RotateVector(East);
	const FVector Up = FVector::UpVector;

	// 해는 하루에 한 바퀴 돎: 06:00 동쪽 지평선, 12:00 가장 높음(SunPathTilt만큼 남쪽으로 기울어짐),
	// 18:00 서쪽 지평선, 00:00 땅 아래 가장 낮음.
	const float Angle = FMath::DegreesToRadians((Hour - 6.f) / 24.f * 360.f);
	const float Tilt = FMath::DegreesToRadians(SunPathTilt);
	const FVector Zenith = Up * FMath::Cos(Tilt) + South * FMath::Sin(Tilt);

	return (East * FMath::Cos(Angle) + Zenith * FMath::Sin(Angle)).GetSafeNormal();
}

void ADayNightController::ApplyTime(float Hour)
{
	const FVector SunDirection = ComputeSunDirection(Hour);

	// 해의 경로가 가장 높을 때 1, 일출/일몰 때 0, 밤에는 음수.
	const float SunHeight = FMath::Sin(FMath::DegreesToRadians((Hour - 6.f) / 24.f * 360.f));

	// 해.
	const float SunIntensity = LightCurve
		? LightCurve->GetFloatValue(Hour)
		: FMath::Max(0.f, SunHeight) * MaxSunIntensity;
	if (SunIntensity > KINDA_SMALL_NUMBER)
	{
		AimLight(SunLight, SunDirection, SunStepDegrees, LastSunDirection);
	}
	SetLightIntensity(SunLight, SunIntensity);

	// 달(항상 보름달)은 12시간 뒤 해가 있을 자리에 있음: 해 질 녘 동쪽에서 떠서
	// 자정에 남쪽 하늘을 지나 새벽에 서쪽으로 짐.
	const FVector MoonDirection = ComputeSunDirection(Hour + 12.f);
	UpdateMoonDisc(MoonDirection);

	// 달빛: 달의 방위를 따르되 MinMoonLightElevation보다 낮은 곳에서는 비추지 않음.
	const float MinElevation = FMath::DegreesToRadians(MinMoonLightElevation);
	FVector MoonLightDirection = MoonDirection;
	if (FMath::Asin(FMath::Clamp(MoonLightDirection.Z, -1.f, 1.f)) < MinElevation)
	{
		FVector Horizontal(MoonDirection.X, MoonDirection.Y, 0.f);
		Horizontal = Horizontal.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		MoonLightDirection = Horizontal * FMath::Cos(MinElevation) + FVector::UpVector * FMath::Sin(MinElevation);
	}

	// 크로스페이드: 해가 아직 떠 있을 때 달빛이 서서히 들어오므로 해 질 녘이 새까맣지 않음.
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

	// 지평선 아래에서는 어차피 지형이 가림. 숨겨서 틈 사이로 보이는 것을 막음.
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

	// 100 cm 평면을 MoonDistance에서 MoonAngularSize도를 덮도록 스케일함.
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

	// 디렉셔널 라이트를 움직이면 캐시된 그림자가 무효화되므로 작은 움직임은 건너뜀.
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
