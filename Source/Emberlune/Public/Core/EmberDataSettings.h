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
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UDataTable> TopicTable;

	/** Row type: FDialogueInfoRow */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UDataTable> InfoTable;

	/** Row type: FDialogueLineRow (lines of the responses in InfoTable) */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UDataTable> DialogueLineTable;

	/** Row type: FQuestRow */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UDataTable> QuestTable;

	/** Row type: FQuestObjectiveRow (objectives of the quests in QuestTable) */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UDataTable> QuestObjectiveTable;

	/** Row type: FNPCScheduleRow. Used by UNPCScheduleComponent when it has no table of its own. */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UDataTable> ScheduleTable;

	/** Row type: FAmbientConversationRow */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UDataTable> ConversationTable;

	/** Row type: FAmbientLineRow (lines of the conversations in ConversationTable) */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UDataTable> ConversationLineTable;

	/** Widget Blueprint derived from UEmberPrimaryLayout (holds the three layer stacks). */
	UPROPERTY(Config, EditAnywhere, Category = "UI")
	TSoftClassPtr<UEmberPrimaryLayout> PrimaryLayoutClass;

	/** Widget Blueprint for each logical screen. */
	UPROPERTY(Config, EditAnywhere, Category = "UI")
	TMap<EEmberScreen, TSoftClassPtr<UCommonActivatableWidget>> ScreenClasses;

	/** Shown while a map loads and until the new world is ready (tips only, no progress bar). */
	UPROPERTY(Config, EditAnywhere, Category = "UI")
	TSoftClassPtr<UUserWidget> LoadingScreenClass;

	/** Level with the title screen (AEmberMenuGameMode). */
	UPROPERTY(Config, EditAnywhere, Category = "Maps")
	TSoftObjectPtr<UWorld> MainMenuMap;

	/** Open world level that new game / continue travel to. */
	UPROPERTY(Config, EditAnywhere, Category = "Maps")
	TSoftObjectPtr<UWorld> GameMap;

	/** Save slot used by quick save / continue. */
	UPROPERTY(Config, EditAnywhere, Category = "Save")
	FString DefaultSaveSlot = TEXT("EmberSlot0");
};
