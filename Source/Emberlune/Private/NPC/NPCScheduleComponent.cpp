#include "NPC/NPCScheduleComponent.h"
#include "Emberlune.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Core/EmberDataSettings.h"
#include "NPC/NPCAIController.h"
#include "NPC/NPCCharacter.h"
#include "World/LocationMarker.h"
#include "World/WorldTimeSubsystem.h"

UNPCScheduleComponent::UNPCScheduleComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UNPCScheduleComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!ScheduleTable)
	{
		ScheduleTable = UEmberDataSettings::Get()->ScheduleTable.LoadSynchronous();
	}

	if (UWorldTimeSubsystem* Time = GetWorld()->GetSubsystem<UWorldTimeSubsystem>())
	{
		Time->OnHourChanged.AddDynamic(this, &UNPCScheduleComponent::HandleHourChanged);
	}

	// Re-entering a region: the NPC resumes whatever the current time dictates.
	ApplyCurrentSchedule();
}

void UNPCScheduleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		if (UWorldTimeSubsystem* Time = World->GetSubsystem<UWorldTimeSubsystem>())
		{
			Time->OnHourChanged.RemoveDynamic(this, &UNPCScheduleComponent::HandleHourChanged);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UNPCScheduleComponent::HandleHourChanged(int32 Hour)
{
	ApplyCurrentSchedule();
}

bool UNPCScheduleComponent::FindEntry(FName NPCId, float Hour, FNPCScheduleRow& OutEntry) const
{
	if (!ScheduleTable || NPCId.IsNone())
	{
		return false;
	}

	bool bFound = false;
	ScheduleTable->ForeachRow<FNPCScheduleRow>(TEXT("NPCSchedule"), [&](const FName& Key, const FNPCScheduleRow& Row)
	{
		if (!bFound && Row.NPCId == NPCId && UWorldTimeSubsystem::IsHourInRange(Hour, Row.StartHour, Row.EndHour))
		{
			OutEntry = Row;
			bFound = true;
		}
	});
	return bFound;
}

void UNPCScheduleComponent::ApplyCurrentSchedule()
{
	const ANPCCharacter* NPC = Cast<ANPCCharacter>(GetOwner());
	const UWorld* World = GetWorld();
	const UWorldTimeSubsystem* Time = World ? World->GetSubsystem<UWorldTimeSubsystem>() : nullptr;
	if (!NPC || !Time)
	{
		return;
	}

	FNPCScheduleRow Entry;
	bHasEntry = FindEntry(NPC->GetNPCId(), Time->GetCurrentHour(), Entry);
	if (!bHasEntry)
	{
		return;
	}
	CurrentEntry = Entry;

	ANPCAIController* AI = Cast<ANPCAIController>(NPC->GetController());
	if (!AI)
	{
		// Not possessed yet; the controller asks again from OnPossess.
		return;
	}

	const ALocationMarker* Marker = ALocationMarker::Find(this, Entry.LocationTag);
	if (!Marker)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Schedule] %s: no loaded ALocationMarker with id '%s'."),
			*NPC->GetNPCId().ToString(), *Entry.LocationTag.ToString());
		return;
	}

	AI->SetScheduleTarget(Marker->GetActorLocation(), Entry.ActivityTag);
}
