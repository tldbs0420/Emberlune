#include "World/WorldTimeSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Save/EmberSaveGame.h"
#include "Save/SaveSubsystem.h"

bool UWorldTimeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UWorldTimeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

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
