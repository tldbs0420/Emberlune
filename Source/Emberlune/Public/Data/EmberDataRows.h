// Emberlune - Data layer. DataTable row structures (content definitions).
// Authored in Excel, exported as CSV and imported as DataTable assets. Runtime progress never lives here.
//
// Every cell holds ONE plain value so the sheets can be written by hand:
//   - the first column (row name) is the id of the row;
//   - lists that belong to a row (dialogue lines, quest objectives, conversation lines) are separate
//     tables with one row per entry, linked by id and sorted by Order;
//   - short lists (conditions, choice topics, participants) are a single text cell separated by ';' or ','.
// The Service-layer subsystems group and validate the rows when they load them.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "EmberDataRows.generated.h"

/** One time slot of one NPC's daily schedule. Row name: any unique name (e.g. Elder_Day). */
USTRUCT(BlueprintType)
struct FNPCScheduleRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Schedule")
	FName NPCId;

	/** Inclusive start hour [0,24). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Schedule")
	float StartHour = 0.f;

	/** Exclusive end hour. May be smaller than StartHour to wrap over midnight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Schedule")
	float EndHour = 24.f;

	/** ALocationMarker::LocationId to walk to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Schedule")
	FName LocationTag;

	/** What the NPC does there (Blackboard key ActivityTag), e.g. Work, Sleep, Idle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Schedule")
	FName ActivityTag;
};

/** A topic the player can pick when talking to an NPC. Row name = TopicId. */
USTRUCT(BlueprintType)
struct FDialogueTopicRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName NPCId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FText PromptText;

	/** Higher values are listed first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	int32 Priority = 0;

	/** TopicIds that replace the list after this topic's response, e.g. "T_Accept; T_Decline". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FString Choices;

	/** True for topics that only appear as a choice of another topic. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	bool bChoiceOnly = false;
};

/** A possible response to a topic. Row name = InfoId. Its lines are in the DialogueLine table. */
USTRUCT(BlueprintType)
struct FDialogueInfoRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName TopicId;

	/** All must pass, e.g. "QuestActive:Q_Cave; HourBetween:18-22". See EmberConditions.h. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FString Conditions;

	/** Among passing rows the highest priority wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	int32 Priority = 0;

	/** Never selected again once said. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	bool bSayOnce = false;

	/** Ends the dialogue after the last line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	bool bGoodbye = false;

	/** Gameplay tag published after the last line, e.g. "Event.Quest.Accept". Empty for none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName EventTag;

	/** TargetId of that event (e.g. the QuestId). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName EventTargetId;
};

/** One line of a response. Row name: any unique name (e.g. I_Elder_Greet_1). */
USTRUCT(BlueprintType)
struct FDialogueLineRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName InfoId;

	/** Lines of one response are spoken in ascending order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	int32 Order = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FText Text;
};

UENUM(BlueprintType)
enum class EQuestObjectiveType : uint8
{
	VisitLocation,
	Interact,
	TalkToNPC
};

/** A quest. Row name = QuestId. Its objectives are in the QuestObjective table. */
USTRUCT(BlueprintType)
struct FQuestRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName GiverNPC;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName ReportNPC;
};

/** One objective of a quest. Row name: any unique name (e.g. Q_Cave_1). */
USTRUCT(BlueprintType)
struct FQuestObjectiveRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName QuestId;

	/** Objectives are listed and saved in ascending order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 Order = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	EQuestObjectiveType ObjectiveType = EQuestObjectiveType::VisitLocation;

	/** LocationId / interactable TargetId / NPCId depending on the type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName TargetId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 RequiredCount = 1;

	/** One-shot objectives are satisfied by the first matching event, whatever RequiredCount says. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	bool bOneShot = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FText Description;
};

/** Runtime definition of one objective, built from FQuestObjectiveRow (not a table row). */
USTRUCT(BlueprintType)
struct FQuestObjectiveDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	EQuestObjectiveType ObjectiveType = EQuestObjectiveType::VisitLocation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName TargetId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 RequiredCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	bool bOneShot = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FText Description;
};

/** A conversation between NPCs that the player can overhear. Row name = ConversationId. */
USTRUCT(BlueprintType)
struct FAmbientConversationRow : public FTableRowBase
{
	GENERATED_BODY()

	/** NPCIds of the participants, e.g. "Elder; Smith". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	FString Participants;

	/** All must pass. See EmberConditions.h. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	FString Conditions;

	/** Participants must be within this distance of each other to start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	float MaxParticipantDistance = 400.f;
};

/** One line of an NPC-to-NPC conversation. Row name: any unique name (e.g. C_Evening_1). */
USTRUCT(BlueprintType)
struct FAmbientLineRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	FName ConversationId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	int32 Order = 0;

	/** NPCId of the speaker; must be one of the conversation's participants. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	FName Speaker;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	FText Text;
};

namespace EmberData
{
	/** Splits a list cell ("A; B, C") into trimmed, non-empty entries. */
	inline TArray<FString> SplitList(const FString& Cell)
	{
		TArray<FString> Parts;
		Cell.Replace(TEXT(","), TEXT(";")).ParseIntoArray(Parts, TEXT(";"), true);
		for (FString& Part : Parts)
		{
			Part.TrimStartAndEndInline();
		}
		Parts.RemoveAll([](const FString& Part) { return Part.IsEmpty(); });
		return Parts;
	}

	inline TArray<FName> SplitNames(const FString& Cell)
	{
		TArray<FName> Names;
		for (const FString& Part : SplitList(Cell))
		{
			Names.Add(FName(*Part));
		}
		return Names;
	}
}
