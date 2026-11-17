// Emberlune - Service layer / MVC Model. Manages accepting, progressing and completing quests.
// Reacts to game events (knowledge source of the world-state blackboard) and tells the UI/dialogue what changed.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/EmberTypes.h"
#include "Core/GameEventSubsystem.h"
#include "Data/EmberDataRows.h"
#include "Save/SaveInterfaces.h"
#include "QuestSubsystem.generated.h"

class UDataTable;
class UQuestInstance;

/** One objective as shown by the quest log. */
USTRUCT(BlueprintType)
struct FQuestObjectiveView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Quest")
	FText Description;

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 CurrentCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 RequiredCount = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Quest")
	bool bCompleted = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestUpdated, FName, QuestId);

UCLASS()
class UQuestSubsystem : public UGameInstanceSubsystem, public ISaveParticipant
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Adds the quest to the active list. False when unknown, already active or already completed. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Quest")
	bool AcceptQuest(FName QuestId);

	/** Completes the quest when all objectives are done. Repeating a completed report changes nothing. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Quest")
	EQuestResult TryComplete(FName QuestId);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	bool IsQuestActive(FName QuestId) const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	bool IsQuestCompleted(FName QuestId) const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	bool AreObjectivesDone(FName QuestId) const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	TArray<FName> GetActiveQuestIds() const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	TArray<FName> GetCompletedQuestIds() const;

	/** Content definition of a quest (title, description, ...). */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	bool GetQuestRow(FName QuestId, FQuestRow& OutRow) const;

	/** Current progress of an active quest's objectives. */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	TArray<FQuestObjectiveView> GetObjectiveViews(FName QuestId) const;

	/** Forgets everything (new game). */
	void ResetAll();

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Quest")
	FOnQuestUpdated OnQuestUpdated;

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

private:
	UFUNCTION()
	void HandleGameEvent(const FGameEvent& Event);

	/** Reads the Quest / QuestObjective tables, groups objectives by quest and logs broken references. */
	void LoadContent();

	UQuestInstance* CreateInstance(FName QuestId);

	/** Content grouped at load time (row name = QuestId). */
	TMap<FName, FQuestRow> QuestsById;
	TMap<FName, TArray<FQuestObjectiveDef>> ObjectivesByQuest;

	UPROPERTY()
	TMap<FName, TObjectPtr<UQuestInstance>> ActiveQuests;

	UPROPERTY()
	TSet<FName> CompletedQuestIds;
};
