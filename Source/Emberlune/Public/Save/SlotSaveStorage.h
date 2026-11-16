// Emberlune - Data layer. Slot-file implementation of ISaveStorage using the engine's async save API.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Save/SaveInterfaces.h"
#include "SlotSaveStorage.generated.h"

UCLASS()
class USlotSaveStorage : public UObject, public ISaveStorage
{
	GENERATED_BODY()

public:
	//~ ISaveStorage
	virtual void SaveAsync(UEmberSaveGame* Data, const FString& Slot, FOnSaveStorageDone OnDone) override;
	virtual UEmberSaveGame* Load(const FString& Slot) override;
	virtual bool Exists(const FString& Slot) const override;

private:
	void HandleTempSaved(const FString& TempSlot, const int32 InUserIndex, bool bSuccess, FString FinalSlot, FOnSaveStorageDone OnDone);

	/** The data is first written to "<Slot><TempSlotSuffix>" and only replaces the real slot when that succeeded. */
	UPROPERTY()
	FString TempSlotSuffix = TEXT("_tmp");

	UPROPERTY()
	int32 UserIndex = 0;
};
