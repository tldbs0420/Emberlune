#include "World/WorldTimeSubsystem.h"
#include "Emberlune.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Core/EmberDataSettings.h"
#include "Save/EmberSaveGame.h"
#include "Save/SaveSubsystem.h"

// ---------------------------------------------------------------- Debug console commands
// Typed in the in-game console (` key) during PIE; they act on the world they are typed in.

namespace
{
	UWorldTimeSubsystem* GetTime(UWorld* World)
	{
		UWorldTimeSubsystem* Time = World ? World->GetSubsystem<UWorldTimeSubsystem>() : nullptr;
		if (!Time)
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Time] No world time here (run the command during play)."));
		}
		return Time;
	}

	void LogTime(const UWorldTimeSubsystem& Time)
	{
		const float Hour = Time.GetCurrentHour();
		UE_LOG(LogEmberlune, Display, TEXT("[Time] Day %d %02d:%02d, scale %.0f%s"),
			Time.GetDay(), FMath::FloorToInt(Hour), FMath::FloorToInt(FMath::Frac(Hour) * 60.f),
			Time.GetTimeScale(), Time.IsPaused() ? TEXT(" (paused)") : TEXT(""));
	}

	FAutoConsoleCommandWithWorldAndArgs TimeScaleCommand(
		TEXT("Ember.TimeScale"),
		TEXT("Ember.TimeScale <InGameSecondsPerRealSecond>  e.g. 120 (default), 1200 (one hour every 3 s), 0 (stop)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UWorldTimeSubsystem* Time = GetTime(World))
			{
				if (Args.Num() > 0)
				{
					Time->SetTimeScale(FCString::Atof(*Args[0]));
				}
				LogTime(*Time);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs SetHourCommand(
		TEXT("Ember.SetHour"),
		TEXT("Ember.SetHour <Hour>  Jumps to an hour of the current day, e.g. 18 or 21.5."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWorldTimeSubsystem* Time = GetTime(World);
			if (Time && Args.Num() > 0)
			{
				Time->SetTime(FCString::Atof(*Args[0]), Time->GetDay());
				LogTime(*Time);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs PauseTimeCommand(
		TEXT("Ember.PauseTime"),
		TEXT("Ember.PauseTime [0|1]  Stops or resumes the clock (toggles without an argument)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UWorldTimeSubsystem* Time = GetTime(World))
			{
				Time->SetPaused(Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !Time->IsPaused());
				LogTime(*Time);
			}
		}));

	FAutoConsoleCommandWithWorld ShowTimeCommand(
		TEXT("Ember.Time"),
		TEXT("Ember.Time  Prints the current day, hour and time scale."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UWorldTimeSubsystem* Time = GetTime(World))
			{
				LogTime(*Time);
			}
		}));
}

bool UWorldTimeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UWorldTimeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const UEmberDataSettings* Settings = UEmberDataSettings::Get();
	TimeScale = FMath::Max(0.f, Settings->TimeScale);
	DayStartHour = Settings->DayStartHour;
	NightStartHour = Settings->NightStartHour;

	Phase = ComputePhase(CurrentHour);

	if (UGameInstance* GameInstance = InWorld.GetGameInstance())
	{
		if (USaveSubsystem* Save = GameInstance->GetSubsystem<USaveSubsystem>())
		{
			Save->RegisterParticipant(this);
		}
	}
}

void UWorldTimeSubsystem::Deinitialize()
{
	if (const UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (USaveSubsystem* Save = GameInstance->GetSubsystem<USaveSubsystem>())
			{
				Save->UnregisterParticipant(this);
			}
		}
	}

	Super::Deinitialize();
}

TStatId UWorldTimeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UWorldTimeSubsystem, STATGROUP_Tickables);
}

void UWorldTimeSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bPaused || TimeScale <= 0.f)
	{
		return;
	}

	const int32 PreviousHour = FMath::FloorToInt(CurrentHour);

	CurrentHour += DeltaTime * TimeScale / 3600.f;

	bool bDayChanged = false;
	while (CurrentHour >= 24.f)
	{
		CurrentHour -= 24.f;
		++Day;
		bDayChanged = true;
	}

	const int32 NewHour = FMath::FloorToInt(CurrentHour);
	if (NewHour == PreviousHour && !bDayChanged)
	{
		return;
	}

	if (bDayChanged)
	{
		OnDayChanged.Broadcast(Day);
	}

	OnHourChanged.Broadcast(NewHour);

	const EDayPhase NewPhase = ComputePhase(CurrentHour);
	if (NewPhase != Phase)
	{
		Phase = NewPhase;
		OnDayPhaseChanged.Broadcast(Phase);
	}
}

void UWorldTimeSubsystem::SetTime(float Hour, int32 InDay)
{
	CurrentHour = FMath::Fmod(FMath::Max(0.f, Hour), 24.f);
	Day = FMath::Max(1, InDay);
	Phase = ComputePhase(CurrentHour);

	// Everything that follows time re-reads it, whether or not the values actually changed.
	OnDayChanged.Broadcast(Day);
	OnHourChanged.Broadcast(FMath::FloorToInt(CurrentHour));
	OnDayPhaseChanged.Broadcast(Phase);
}

bool UWorldTimeSubsystem::IsHourInRange(float Hour, float Start, float End)
{
	if (FMath::IsNearlyEqual(Start, End))
	{
		return true;
	}
	return Start < End ? (Hour >= Start && Hour < End) : (Hour >= Start || Hour < End);
}

EDayPhase UWorldTimeSubsystem::ComputePhase(float Hour) const
{
	return IsHourInRange(Hour, DayStartHour, NightStartHour) ? EDayPhase::Day : EDayPhase::Night;
}

void UWorldTimeSubsystem::WriteTo(UEmberSaveGame& Out)
{
	Out.WorldHour = CurrentHour;
	Out.Day = Day;
}

void UWorldTimeSubsystem::ReadFrom(const UEmberSaveGame& In)
{
	SetTime(In.WorldHour, In.Day);
}
