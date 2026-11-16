#include "World/WorldStateSubsystem.h"
#include "Emberlune.h"
#include "Save/EmberSaveGame.h"
#include "Save/SaveSubsystem.h"
#include "World/PersistentStateComponent.h"

void UWorldStateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (USaveSubsystem* Save = Collection.InitializeDependency<USaveSubsystem>())
	{
		Save->RegisterParticipant(this);
	}
}

void UWorldStateSubsystem::Register(UPersistentStateComponent* Component)
{
	if (!Component || !Component->GetPersistentId().IsValid())
	{
		return;
	}

	const FGuid Id = Component->GetPersistentId();

#if !UE_BUILD_SHIPPING
	if (const TWeakObjectPtr<UPersistentStateComponent>* Existing = LiveComponents.Find(Id))
	{
		if (Existing->IsValid() && Existing->Get() != Component)
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[WorldState] Duplicate PersistentId %s on %s and %s."),
				*Id.ToString(), *GetNameSafe(Existing->Get()->GetOwner()), *GetNameSafe(Component->GetOwner()));
		}
	}
#endif

	LiveComponents.Add(Id, Component);

	// Re-entering a region: the reloaded actor gets the state it had when it was unloaded.
	if (const FObjectStateRecord* Stored = Records.Find(Id))
	{
		Component->ApplyState(*Stored);
	}
}

void UWorldStateSubsystem::Unregister(UPersistentStateComponent* Component)
{
	if (!Component)
	{
		return;
	}

	const FGuid Id = Component->GetPersistentId();
	if (const TWeakObjectPtr<UPersistentStateComponent>* Existing = LiveComponents.Find(Id))
	{
		if (Existing->Get() == Component)
		{
			LiveComponents.Remove(Id);
		}
	}
}

void UWorldStateSubsystem::Record(const FGuid& Id, const FObjectStateRecord& State)
{
	if (!Id.IsValid())
	{
		return;
	}

	Records.Add(Id, State);

#if !UE_BUILD_SHIPPING
	UE_LOG(LogEmberlune, Log, TEXT("[WorldState] %s -> Activated=%d Value=%d"), *Id.ToString(), State.bIsActivated ? 1 : 0, State.StateValue);
#endif
}

const FObjectStateRecord* UWorldStateSubsystem::Find(const FGuid& Id) const
{
	return Records.Find(Id);
}

void UWorldStateSubsystem::ResetAll()
{
	Records.Reset();
	ApplyToLiveComponents();
}

void UWorldStateSubsystem::WriteTo(UEmberSaveGame& Out)
{
	Out.ObjectStates = Records;
}

void UWorldStateSubsystem::ReadFrom(const UEmberSaveGame& In)
{
	Records = In.ObjectStates;
	ApplyToLiveComponents();
}

void UWorldStateSubsystem::ApplyToLiveComponents()
{
	// Objects that are loaded right now are updated immediately; the rest pick their record up in Register().
	for (auto It = LiveComponents.CreateIterator(); It; ++It)
	{
		UPersistentStateComponent* Component = It.Value().Get();
		if (!Component)
		{
			It.RemoveCurrent();
			continue;
		}

		const FObjectStateRecord* Stored = Records.Find(It.Key());
		Component->ApplyState(Stored ? *Stored : FObjectStateRecord());
	}
}
