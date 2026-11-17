// Emberlune - shared plain data types used across layers.

#pragma once

#include "CoreMinimal.h"
#include "EmberTypes.generated.h"

/** Camera view mode (Strategy id). Saved in UEmberSaveGame::ViewMode. */
UENUM(BlueprintType)
enum class ECameraModeId : uint8
{
	ThirdPerson,
	FirstPerson
};

UENUM(BlueprintType)
enum class EDayPhase : uint8
{
	Day,
	Night
};

UENUM(BlueprintType)
enum class EQuestState : uint8
{
	Inactive,
	Active,
	Completed
};

/** Result of UQuestSubsystem::TryComplete. */
UENUM(BlueprintType)
enum class EQuestResult : uint8
{
	Completed,
	ObjectivesRemaining,
	NotActive,
	AlreadyCompleted
};

/** CommonUI layer stacks owned by UEmberPrimaryLayout. */
UENUM(BlueprintType)
enum class EEmberUILayer : uint8
{
	Game,
	Menu,
	Modal
};

/** Logical screens. The widget class for each is set in Project Settings > Game > Emberlune. */
UENUM(BlueprintType)
enum class EEmberScreen : uint8
{
	Title,
	Settings,
	Dialogue,
	QuestLog,
	Inventory
};

/** Small record of a persistent object's changed state (Memento). Kept even when the owning cell is unloaded. */
USTRUCT(BlueprintType)
struct FObjectStateRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Emberlune|State")
	bool bIsActivated = false;

	/** Free-form extra state (e.g. door: 0 closed / 1 open). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Emberlune|State")
	int32 StateValue = 0;
};

/** Saved progress of one quest. */
USTRUCT(BlueprintType)
struct FQuestSaveData
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FName QuestId;

	UPROPERTY(SaveGame)
	EQuestState State = EQuestState::Inactive;

	/** CurrentCount of each objective, in the order of FQuestRow::Objectives. */
	UPROPERTY(SaveGame)
	TArray<int32> ObjectiveCounts;
};
