// Emberlune - Data layer. DataTable row structures (content definitions).
// Authored in Excel, exported as CSV and imported as DataTable assets. Runtime progress never lives here.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "EmberDataRows.generated.h"

/** One time slot of one NPC's daily schedule. */
USTRUCT(BlueprintType)
struct FNPCScheduleRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Schedule")
	FName NPCId;

	/** Inclusive start hour [0,24). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Schedule")
	float StartHour = 0.f;

	/** Exclusive end hour. May be smaller than StartHour to wrap over midnight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Schedule")
	float EndHour = 24.f;

	/** ALocationMarker::LocationId to walk to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Schedule")
	FName LocationTag;

	/** What the NPC does there (Blackboard key ActivityTag), e.g. Work, Sleep, Idle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Schedule")
	FName ActivityTag;
};

/** A topic the player can pick when talking to an NPC. */
USTRUCT(BlueprintType)
struct FDialogueTopicRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Defaults to the row name when left empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName TopicId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName NPCId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FText PromptText;

	/** Higher values are listed first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	int32 Priority = 0;

	/** When set, these topics replace the list after this topic's response (e.g. Accept / Decline). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FName> ChoiceTopicIds;

	/** True for topics that only appear as a choice of another topic. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	bool bChoiceOnly = false;
};

/** A response (set of lines) for a topic. The first row whose conditions pass is used. */
USTRUCT(BlueprintType)
struct FDialogueInfoRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Defaults to the row name when left empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName InfoId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName TopicId;

	/** See EmberConditions.h for the syntax. All must pass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FString> Conditions;

	/** Lines spoken by the NPC, in order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FText> Lines;

	/** Among passing rows the highest priority wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	int32 Priority = 0;

	/** Never selected again once said. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	bool bSayOnce = false;

	/** Ends the dialogue after the last line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	bool bGoodbye = false;

	/** Game event published after the last line (e.g. Event.Quest.Accept). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FGameplayTag EventTag;

	/** TargetId of that event (e.g. the QuestId). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName EventTargetId;
};

UENUM(BlueprintType)
enum class EQuestObjectiveType : uint8
{
	VisitLocation,
	Interact,
	TalkToNPC
};

/** Definition of one quest objective. */
USTRUCT(BlueprintType)
struct FQuestObjectiveDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	EQuestObjectiveType ObjectiveType = EQuestObjectiveType::VisitLocation;

	/** LocationId / interactable TargetId / NPCId depending on the type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName TargetId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	int32 RequiredCount = 1;

	/** One-shot objectives are satisfied by the first matching event, whatever RequiredCount says. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	bool bOneShot = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText Description;
};

USTRUCT(BlueprintType)
struct FQuestRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Defaults to the row name when left empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName QuestId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName GiverNPC;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName ReportNPC;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FQuestObjectiveDef> Objectives;
};

/** A conversation between NPCs that the player can overhear. The row name is the ConversationId. */
USTRUCT(BlueprintType)
struct FAmbientConversationRow : public FTableRowBase
{
	GENERATED_BODY()

	/** NPCIds of the participants. Index in this list is the speaker index used by Lines. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
	TArray<FName> ParticipantNPCIds;

	/** "SpeakerIndex|Text", e.g. "0|Morning. Busy day?" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
	TArray<FString> Lines;

	/** See EmberConditions.h for the syntax. All must pass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
	TArray<FString> Conditions;

	/** Participants must be within this distance of each other to start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
	float MaxParticipantDistance = 400.f;
};
