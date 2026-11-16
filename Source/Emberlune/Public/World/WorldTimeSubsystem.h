// Emberlune - Service layer. The single source of world time. Only computes time and notifies (Observer);
// lighting and NPC behaviour live in the subscribers.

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

	/** Jumps to a time (load / debug) and notifies subscribers so lighting and schedules follow. */
	UFUNCTION(BlueprintCallable, Category = "Ember|Time")
	void SetTime(float Hour, int32 InDay);

	UFUNCTION(BlueprintCallable, Category = "Ember|Time")
	void SetTimeScale(float InTimeScale) { TimeScale = FMath::Max(0.f, InTimeScale); }

	UFUNCTION(BlueprintCallable, Category = "Ember|Time")
	void SetPaused(bool bInPaused) { bPaused = bInPaused; }

	UFUNCTION(BlueprintPure, Category = "Ember|Time")
	float GetCurrentHour() const { return CurrentHour; }

	UFUNCTION(BlueprintPure, Category = "Ember|Time")
	int32 GetDay() const { return Day; }

	UFUNCTION(BlueprintPure, Category = "Ember|Time")
	EDayPhase GetDayPhase() const { return Phase; }

	/** True when Hour is in [Start, End). Start > End wraps over midnight. */
	static bool IsHourInRange(float Hour, float Start, float End);

	/** Fired once per in-game hour, never per frame. */
	UPROPERTY(BlueprintAssignable, Category = "Ember|Time")
	FOnHourChanged OnHourChanged;

	UPROPERTY(BlueprintAssignable, Category = "Ember|Time")
	FOnDayPhaseChanged OnDayPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Ember|Time")
	FOnDayChanged OnDayChanged;

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

private:
	EDayPhase ComputePhase(float Hour) const;

	/** Current time of day in hours [0, 24). */
	float CurrentHour = 8.f;

	int32 Day = 1;

	/** In-game seconds per real second. 120 = one in-game hour every 30 real seconds. */
	float TimeScale = 120.f;

	float DayStartHour = 6.f;
	float NightStartHour = 20.f;

	EDayPhase Phase = EDayPhase::Day;

	bool bPaused = false;
};
