// Emberlune - Service layer. Facade of the save feature: collects data from participants and restores it.
// File handling is delegated to ISaveStorage.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/WeakInterfacePtr.h"
#include "Save/SaveInterfaces.h"
#include "SaveSubsystem.generated.h"

class UEmberSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSaveFinished, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLoadFinished, bool, bSuccess, const FText&, Message);

UCLASS()
class USaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Starts an asynchronous save. Returns false when a save is already running. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Save")
	bool SaveGame(const FString& Slot);

	/** Restores every participant from the slot. Nothing is applied when the file is missing, broken or too new. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Save")
	bool LoadGame(const FString& Slot);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Save")
	bool HasSave(const FString& Slot) const;

	/** True when the quick-save / continue slot from the project settings exists (title screen "Continue"). */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Save")
	bool HasDefaultSave() const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Save")
	bool IsSaving() const { return bIsSaving; }

	/**
	 * "Continue" across a level change: the menu reserves the slot, travels, and the game mode of the
	 * next world consumes it. Kept here because this subsystem outlives the map (GameInstance lifetime).
	 */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Save")
	void SetLoadOnNextWorld(const FString& Slot) { LoadOnNextWorld = Slot; }

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Save")
	void ClearLoadOnNextWorld() { LoadOnNextWorld.Reset(); }

	/** Returns the reserved slot once and clears it. False when nothing was reserved (= new game). */
	bool ConsumeLoadOnNextWorld(FString& OutSlot);

	/** Participant must implement ISaveParticipant. */
	void RegisterParticipant(UObject* Participant);
	void UnregisterParticipant(UObject* Participant);

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Save")
	FOnSaveFinished OnSaveFinished;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Save")
	FOnLoadFinished OnLoadFinished;

private:
	void HandleSaveDone(bool bSuccess);
	void PruneParticipants();

	/** Hook for converting older save data. Returns false when the data cannot be used. */
	bool MigrateSave(UEmberSaveGame& Data) const;

	UPROPERTY()
	TScriptInterface<ISaveStorage> Storage;

	/** Weak: participants that died with their map are skipped and pruned. */
	TArray<TWeakInterfacePtr<ISaveParticipant>> Participants;

	bool bIsSaving = false;

	FString LoadOnNextWorld;

	int32 CurrentSaveVersion = 1;
};
