// Emberlune - Service layer. The Blackboard (shared data store) of world state:
// keeps the changed state of every persistent object by id, including objects in unloaded regions.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/EmberTypes.h"
#include "Save/SaveInterfaces.h"
#include "WorldStateSubsystem.generated.h"

class UPersistentStateComponent;

UCLASS()
class UWorldStateSubsystem : public UGameInstanceSubsystem, public ISaveParticipant
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Called when a persistent object is (re)loaded. Applies its stored record, if any. */
	void Register(UPersistentStateComponent* Component);
	void Unregister(UPersistentStateComponent* Component);

	void Record(const FGuid& Id, const FObjectStateRecord& State);

	/** Returns nullptr when the object was never changed. */
	const FObjectStateRecord* Find(const FGuid& Id) const;

	/** Forgets everything (new game). Loaded objects go back to their default state. */
	void ResetAll();

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

private:
	void ApplyToLiveComponents();

	/** Only small structs are stored, never actors, so unloaded regions cost almost no memory. */
	UPROPERTY()
	TMap<FGuid, FObjectStateRecord> Records;

	/** Components of currently loaded objects. */
	TMap<FGuid, TWeakObjectPtr<UPersistentStateComponent>> LiveComponents;
};
