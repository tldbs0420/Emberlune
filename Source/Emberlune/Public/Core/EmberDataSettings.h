// Emberlune - project settings that point the Service layer at its content (DataTables, widget classes).
// Edit in Project Settings > Game > Emberlune. Stored in Config/DefaultGame.ini.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Core/EmberTypes.h"
#include "EmberDataSettings.generated.h"

class UDataTable;
class UEmberPrimaryLayout;
class UCommonActivatableWidget;
class UUserWidget;
class UWorld;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Emberlune"))
class UEmberDataSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UEmberDataSettings* Get() { return GetDefault<UEmberDataSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Row type: FDialogueTopicRow */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> TopicTable;

	/** Row type: FDialogueInfoRow */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> InfoTable;

	/** Row type: FDialogueLineRow (lines of the responses in InfoTable) */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> DialogueLineTable;

	/** Row type: FQuestRow */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> QuestTable;

	/** Row type: FQuestObjectiveRow (objectives of the quests in QuestTable) */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> QuestObjectiveTable;

	/** Row type: FNPCScheduleRow. Used by UNPCScheduleComponent when it has no table of its own. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> ScheduleTable;

	/** Row type: FAmbientConversationRow */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> ConversationTable;

	/** Row type: FAmbientLineRow (lines of the conversations in ConversationTable) */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> ConversationLineTable;

	/** Widget Blueprint derived from UEmberPrimaryLayout (holds the three layer stacks). */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|UI")
	TSoftClassPtr<UEmberPrimaryLayout> PrimaryLayoutClass;

	/** Widget Blueprint for each logical screen. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|UI")
	TMap<EEmberScreen, TSoftClassPtr<UCommonActivatableWidget>> ScreenClasses;

	/** Shown while a map loads and until the new world is ready (tips only, no progress bar). */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|UI")
	TSoftClassPtr<UUserWidget> LoadingScreenClass;

	/** Level with the title screen (AEmberMenuGameMode). */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Maps")
	TSoftObjectPtr<UWorld> MainMenuMap;

	/** Open world level that new game / continue travel to. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Maps")
	TSoftObjectPtr<UWorld> GameMap;

	/** In-game seconds per real second. 120 = one in-game day every 12 real minutes. Console: Ember.TimeScale */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Time", meta = (ClampMin = "0"))
	float TimeScale = 120.f;

	/** Hour at which EDayPhase switches to Day (NPC schedules and quests can react to the phase). */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Time", meta = (ClampMin = "0", ClampMax = "24"))
	float DayStartHour = 6.f;

	/** Hour at which EDayPhase switches to Night. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Time", meta = (ClampMin = "0", ClampMax = "24"))
	float NightStartHour = 20.f;

	/** Save slot used by quick save / continue. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Save")
	FString DefaultSaveSlot = TEXT("EmberSlot0");
};
