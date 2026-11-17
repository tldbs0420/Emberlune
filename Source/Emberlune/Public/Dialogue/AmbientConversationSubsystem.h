// Emberlune - Service layer. Mediator of NPC-to-NPC conversations: checks the start conditions, reserves the
// participants, advances the speaking order and cleans up on end/interrupt. NPCs never talk to each other directly.
// It is also a knowledge source of the NPC blackboard (writes bInConversation through the AI controller).

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "AmbientConversationSubsystem.generated.h"

class ANPCCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnSubtitle, const FText&, Speaker, const FText&, Line, float, Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSubtitleCleared);

/** One line as used at runtime (from FAmbientLineRow). */
struct FAmbientLineDef
{
	FName Speaker;
	FText Text;
};

/** A conversation as used at runtime (FAmbientConversationRow + its lines in order). */
struct FAmbientConversationDef
{
	FName ConversationId;
	TArray<FName> ParticipantIds;
	TArray<FString> Conditions;
	float MaxParticipantDistance = 400.f;
	TArray<FAmbientLineDef> Lines;
};

/** A conversation that is currently running. Participants are in the same order as ParticipantIds. */
struct FActiveConversation
{
	FName ConversationId;
	TArray<TWeakObjectPtr<ANPCCharacter>> Participants;
	TArray<FAmbientLineDef> Lines;
	int32 LineIndex = INDEX_NONE;
	FTimerHandle LineTimer;
};

UCLASS()
class UAmbientConversationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** NPCs announce themselves when they enter/leave the world (cell load/unload). */
	void RegisterNPC(ANPCCharacter* NPC);
	void UnregisterNPC(ANPCCharacter* NPC);
	ANPCCharacter* FindNPC(FName NPCId) const;

	/** Starts the conversation when every start condition holds. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Conversation")
	bool TryStart(FName ConversationId);

	/** Winds up the conversation NPC takes part in (e.g. the player starts talking to it). */
	void Interrupt(ANPCCharacter* NPC);

	/** A line the player is close enough to hear. */
	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Conversation")
	FOnSubtitle OnSubtitle;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Conversation")
	FOnSubtitleCleared OnSubtitleCleared;

private:
	/** Reads the Conversation / ConversationLine tables and logs broken references. */
	void LoadContent();

	void ScanConversations();
	void AdvanceLine(FName ConversationId);
	void EndConversation(FName ConversationId, bool bInterrupted);

	FActiveConversation* FindActive(FName ConversationId);
	bool IsPlayerWithin(const FVector& Location, float Range) const;

	TArray<FAmbientConversationDef> Conversations;
	TMap<FName, int32> ConversationIndexById;

	TMap<FName, TWeakObjectPtr<ANPCCharacter>> NPCsById;

	/** An NPC can be in only one conversation at a time. */
	TSet<TWeakObjectPtr<ANPCCharacter>> ReservedNPCs;

	TArray<FActiveConversation> Active;

	/** World time (seconds) at which each conversation last ended. */
	TMap<FName, double> LastEndTimes;

	FTimerHandle ScanTimer;

	/** Subtitles are shown only within this distance of the speaker. */
	float SubtitleRange = 1200.f;

	/** Conversations start only when the player is this close, so they are not spent unheard. */
	float ActivationRange = 2500.f;

	/** Seconds before the same conversation may start again. */
	float CooldownSeconds = 120.f;

	float ScanInterval = 3.f;
};
