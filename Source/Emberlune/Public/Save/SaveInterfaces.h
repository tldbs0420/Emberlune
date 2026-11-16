// Emberlune - contracts of the save feature.
//  ISaveParticipant: an object that owns saved data writes/reads its own values (Information Expert, Memento).
//  ISaveStorage:     hides how the data reaches the disk (DIP, Protected Variations).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SaveInterfaces.generated.h"

class UEmberSaveGame;

/** Called with true when the write finished successfully. */
DECLARE_DELEGATE_OneParam(FOnSaveStorageDone, bool /*bSuccess*/);

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class USaveParticipant : public UInterface
{
	GENERATED_BODY()
};

class ISaveParticipant
{
	GENERATED_BODY()

public:
	virtual void WriteTo(UEmberSaveGame& Out) = 0;
	virtual void ReadFrom(const UEmberSaveGame& In) = 0;
};

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class USaveStorage : public UInterface
{
	GENERATED_BODY()
};

class ISaveStorage
{
	GENERATED_BODY()

public:
	virtual void SaveAsync(UEmberSaveGame* Data, const FString& Slot, FOnSaveStorageDone OnDone) = 0;

	/** Returns nullptr when the slot is missing or unreadable. */
	virtual UEmberSaveGame* Load(const FString& Slot) = 0;

	virtual bool Exists(const FString& Slot) const = 0;
};
