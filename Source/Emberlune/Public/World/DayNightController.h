// Emberlune - Gameplay 계층. 월드 시간을 구독해 해, 달, 스카이 라이트, 밤 조명을 움직임.
// 레벨에 하나 배치하고(공간 로드 끔) 디렉셔널 라이트를 지정할 것 (Mobility: Movable).
//
// 보이는 달과 달빛은 일부러 분리함:
//   - MoonDisc: 달 방향으로 멀리 둔 언릿 원반. 해처럼 뜨고 지며
//     그림자 비용이 없음.
//   - MoonLight: 보이는 달을 따라가는 디렉셔널 라이트. 단 MinMoonLightElevation보다
//     낮아지지 않고 MoonLightStepDegrees 단위로만 돌아서 밤 그림자가 안정적이고
//     (가상 섀도 맵 캐시 유지) 맵 전체로 길게 늘어지지 않음.
// 해 질 녘과 새벽에 햇빛과 달빛이 크로스페이드되므로 둘 다 없는 순간이 없음.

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

	/** (소수점) 시각에 맞춰 해, 달빛, 달 원반을 적용함. */
	void ApplyTime(float Hour);

	/** Hour에 땅에서 해를 향하는 단위 벡터 (기울어진 해 경로, SunPathTilt 참고). */
	FVector ComputeSunDirection(float Hour) const;

	/** 달 원반을 카메라 주변의 달 방향에 유지함. */
	void UpdateMoonDisc(const FVector& MoonDirection);

	/** 빛이 -DirectionToSource 방향으로 비추게 돌림 (StepDegrees보다 많이 움직였을 때만). */
	static void AimLight(ADirectionalLight* Light, const FVector& DirectionToSource, float StepDegrees, FVector& InOutLastDirection);

	/** 세기를 설정하고, 꺼지면 라이트를 숨겨 섀도 맵도 건너뜀. */
	static void SetLightIntensity(ADirectionalLight* Light, float Intensity);

	// ---- 해

	UPROPERTY(EditInstanceOnly, Category = "Emberlune|DayNight|Sun")
	TObjectPtr<ADirectionalLight> SunLight;

	/** LightCurve가 지정되지 않았을 때 사용. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Sun")
	float MaxSunIntensity = 8.f;

	/** X = 시각(0-24), Y = 햇빛 세기. 지정하면 MaxSunIntensity 대신 사용. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Sun")
	TObjectPtr<UCurveFloat> LightCurve;

	/**
	 * 해 뜰 때 햇빛의 요 (빛은 해 뜨는 지점의 반대 방향으로 비춤).
	 * -90 = 해가 +Y에서 뜸. +X = 북쪽이면 그게 동쪽.
	 */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Sun")
	float SunYaw = -90.f;

	/**
	 * 해 경로가 남쪽으로 기울어진 각도 (위도처럼): 0 = 정오에 바로 머리 위,
	 * 30 = 정오의 해가 남쪽 60도 높이라 한낮 그림자가 바로 아래가 아니라 북쪽을 향함.
	 */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Sun", meta = (ClampMin = "0", ClampMax = "80"))
	float SunPathTilt = 30.f;

	/** 해는 이만큼 움직인 뒤에만 돌아감. 섀도 캐시 재생성이 줄어듦. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Sun", meta = (ClampMin = "0"))
	float SunStepDegrees = 0.2f;

	// ---- 달

	/** 밤용 디렉셔널 라이트 (Movable, 푸르스름하게, Atmosphere Sun Light 끔 - 원반이 달 역할). */
	UPROPERTY(EditInstanceOnly, Category = "Emberlune|DayNight|Moon")
	TObjectPtr<ADirectionalLight> MoonLight;

	/** 한밤중의 달빛 세기. 햇빛보다 훨씬 낮게 둘 것. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon")
	float MaxMoonIntensity = 0.5f;

	/** 보이는 달이 지평선 근처에 있어도 달빛은 이보다 낮은 곳에서 오지 않음. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon", meta = (ClampMin = "5", ClampMax = "90"))
	float MinMoonLightElevation = 25.f;

	/** 달빛은 달이 이만큼 움직인 뒤에만 돌아감. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon", meta = (ClampMin = "0"))
	float MoonLightStepDegrees = 1.f;

	/**
	 * 해 질 녘/새벽 크로스페이드의 폭 (해의 높이 = 해 각도의 사인).
	 * 0.26 = 달빛이 해 지기 약 한 시간 전부터 들어오기 시작해 한 시간 뒤에 최대가 됨.
	 */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon", meta = (ClampMin = "0.01", ClampMax = "1"))
	float TwilightBlend = 0.26f;

	/** 보이는 달의 메시: +Z를 향하는 평면 (예: /Engine/BasicShapes/Plane). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon")
	TObjectPtr<UStaticMesh> MoonMesh;

	/** 보이는 달의 언릿 머티리얼 (포그 끔, 뿌옇게 바래지 않게). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon")
	TObjectPtr<UMaterialInterface> MoonMaterial;

	/** 달 원반의 겉보기 크기(도) (실제 달은 0.5, 게임은 보통 2-4). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon", meta = (ClampMin = "0.1", ClampMax = "20"))
	float MoonAngularSize = 3.f;

	/** 원반을 카메라에서 얼마나 멀리 그릴지(cm). 원거리 클립 거리 안이어야 함. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|Moon", meta = (ClampMin = "10000"))
	float MoonDistance = 1000000.f;

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|DayNight|Moon")
	TObjectPtr<UStaticMeshComponent> MoonDisc;

	// ---- 밤 조명

	/** 라이트 컴포넌트가 밤에만 켜지는 액터들 (가로등, 창문). */
	UPROPERTY(EditInstanceOnly, Category = "Emberlune|DayNight|NightLights")
	TArray<TObjectPtr<AActor>> NightLights;

	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|NightLights")
	float NightLightsOnHour = 19.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|DayNight|NightLights")
	float NightLightsOffHour = 6.f;

	/** 실제로 마지막에 적용한 방향 (0 = 적용한 적 없음). */
	FVector LastSunDirection = FVector::ZeroVector;
	FVector LastMoonLightDirection = FVector::ZeroVector;
};
