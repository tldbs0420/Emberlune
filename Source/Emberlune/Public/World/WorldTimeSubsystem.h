// Emberlune - Service 계층. 월드 시간의 유일한 출처. 시간을 계산하고 알리기만 함 (Observer).
// 조명과 NPC 행동은 구독자 쪽에 있음.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/EmberTypes.h"
#include "Save/SaveInterfaces.h"
#include "WorldTimeSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHourChanged, int32, Hour);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDayPhaseChanged, EDayPhase, Phase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDayChanged, int32, Day);

UCLASS()
class UWorldTimeSubsystem : public UTickableWorldSubsystem, public ISaveParticipant
{
	GENERATED_BODY()

public:
	//~ UTickableWorldSubsystem
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** 특정 시각으로 건너뛰고(불러오기 / 디버그) 구독자에게 알려 조명과 일정이 따라오게 함. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Time")
	void SetTime(float Hour, int32 InDay);

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Time")
	void SetTimeScale(float InTimeScale) { TimeScale = FMath::Max(0.f, InTimeScale); }

	UFUNCTION(BlueprintPure, Category = "Emberlune|Time")
	float GetTimeScale() const { return TimeScale; }

	UFUNCTION(BlueprintPure, Category = "Emberlune|Time")
	bool IsPaused() const { return bPaused; }

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Time")
	void SetPaused(bool bInPaused) { bPaused = bInPaused; }

	UFUNCTION(BlueprintPure, Category = "Emberlune|Time")
	float GetCurrentHour() const { return CurrentHour; }

	UFUNCTION(BlueprintPure, Category = "Emberlune|Time")
	int32 GetDay() const { return Day; }

	UFUNCTION(BlueprintPure, Category = "Emberlune|Time")
	EDayPhase GetDayPhase() const { return Phase; }

	/** Hour가 [Start, End) 안이면 true. Start > End면 자정을 넘어감. */
	static bool IsHourInRange(float Hour, float Start, float End);

	/** 게임 내 한 시간마다 한 번 발생 (매 프레임 아님). */
	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Time")
	FOnHourChanged OnHourChanged;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Time")
	FOnDayPhaseChanged OnDayPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Time")
	FOnDayChanged OnDayChanged;

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

private:
	EDayPhase ComputePhase(float Hour) const;

	/** 현재 하루 중 시각 (시간 단위) [0, 24). */
	float CurrentHour = 8.f;

	int32 Day = 1;

	/** 실제 1초당 게임 내 초. 기본값은 Project Settings > Game > Emberlune > Time에서 가져옴. */
	float TimeScale = 120.f;

	float DayStartHour = 6.f;
	float NightStartHour = 20.f;

	EDayPhase Phase = EDayPhase::Day;

	bool bPaused = false;
};
