#include "Save/SaveSubsystem.h"
#include "Emberlune.h"
#include "Save/EmberSaveGame.h"
#include "Save/SlotSaveStorage.h"
#include "Core/EmberDataSettings.h"

#define LOCTEXT_NAMESPACE "EmberSave"

void USaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Storage = NewObject<USlotSaveStorage>(this);
}

void USaveSubsystem::RegisterParticipant(UObject* Participant)
{
	if (!Participant || !Participant->Implements<USaveParticipant>())
	{
		return;
	}

	PruneParticipants();

	for (const TWeakInterfacePtr<ISaveParticipant>& Existing : Participants)
	{
		if (Existing.GetObject() == Participant)
		{
			return;
		}
	}

	Participants.Add(TWeakInterfacePtr<ISaveParticipant>(Participant));
}

void USaveSubsystem::UnregisterParticipant(UObject* Participant)
{
	Participants.RemoveAll([Participant](const TWeakInterfacePtr<ISaveParticipant>& Existing)
	{
		return !Existing.IsValid() || Existing.GetObject() == Participant;
	});
}

void USaveSubsystem::PruneParticipants()
{
	Participants.RemoveAll([](const TWeakInterfacePtr<ISaveParticipant>& Existing)
	{
		return !Existing.IsValid();
	});
}

bool USaveSubsystem::SaveGame(const FString& Slot)
{
	// Duplicate requests are rejected while a write is in flight.
	if (bIsSaving || !Storage || Slot.IsEmpty())
	{
		return false;
	}

	UEmberSaveGame* Data = NewObject<UEmberSaveGame>(this);
	Data->SaveVersion = CurrentSaveVersion;

	PruneParticipants();
	for (const TWeakInterfacePtr<ISaveParticipant>& Participant : Participants)
	{
		if (ISaveParticipant* Interface = Participant.Get())
		{
			Interface->WriteTo(*Data);
		}
	}

	bIsSaving = true;
	Storage->SaveAsync(Data, Slot, FOnSaveStorageDone::CreateUObject(this, &USaveSubsystem::HandleSaveDone));
	return true;
}

void USaveSubsystem::HandleSaveDone(bool bSuccess)
{
	bIsSaving = false;
	OnSaveFinished.Broadcast(bSuccess);
}

bool USaveSubsystem::HasSave(const FString& Slot) const
{
	return Storage && Storage->Exists(Slot);
}

bool USaveSubsystem::ConsumeLoadOnNextWorld(FString& OutSlot)
{
	if (LoadOnNextWorld.IsEmpty())
	{
		return false;
	}

	OutSlot = MoveTemp(LoadOnNextWorld);
	LoadOnNextWorld.Reset();
	return true;
}

bool USaveSubsystem::HasDefaultSave() const
{
	return HasSave(UEmberDataSettings::Get()->DefaultSaveSlot);
}

bool USaveSubsystem::LoadGame(const FString& Slot)
{
	if (bIsSaving || !Storage)
	{
		OnLoadFinished.Broadcast(false, LOCTEXT("Busy", "A save is in progress."));
		return false;
	}

	if (!Storage->Exists(Slot))
	{
		OnLoadFinished.Broadcast(false, LOCTEXT("NoFile", "There is no save file."));
		return false;
	}

	UEmberSaveGame* Data = Storage->Load(Slot);
	if (!Data)
	{
		// Never start from a half-read state.
		OnLoadFinished.Broadcast(false, LOCTEXT("Corrupt", "The save file is damaged."));
		return false;
	}

	if (Data->SaveVersion > CurrentSaveVersion || (Data->SaveVersion < CurrentSaveVersion && !MigrateSave(*Data)))
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Save] Slot '%s' has version %d, current is %d."), *Slot, Data->SaveVersion, CurrentSaveVersion);
		OnLoadFinished.Broadcast(false, LOCTEXT("Version", "The save file was made by an incompatible version."));
		return false;
	}

	PruneParticipants();
	for (const TWeakInterfacePtr<ISaveParticipant>& Participant : Participants)
	{
		if (ISaveParticipant* Interface = Participant.Get())
		{
			Interface->ReadFrom(*Data);
		}
	}

	OnLoadFinished.Broadcast(true, FText::GetEmpty());
	return true;
}

bool USaveSubsystem::MigrateSave(UEmberSaveGame& Data) const
{
	// Version 1 is the first format, so there is nothing older to convert yet.
	// When the format changes: upgrade Data step by step here and set Data.SaveVersion = CurrentSaveVersion.
	return false;
}

#undef LOCTEXT_NAMESPACE
