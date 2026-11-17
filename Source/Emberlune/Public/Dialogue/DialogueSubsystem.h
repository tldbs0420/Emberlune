// Emberlune - Service layer / MVC Model. Runs a player-NPC dialogue from the Topic/Info DataTables:
// lists the topics whose conditions pass, picks the matching response and emits its lines in order.
// The rules live in data and the presentation in the UI; screens, subtitles and the input lock only
// listen to the delegates below. GameInstance lifetime keeps the "already said" record across maps.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Data/EmberDataRows.h"
#include "Save/SaveInterfaces.h"
#include "DialogueSubsystem.generated.h"

class ANPCCharacter;

/** A topic as used at runtime (built from FDialogueTopicRow). */
struct FDialogueTopicDef
{
	FName TopicId;
	FName NPCId;
	FText PromptText;
	int32 Priority = 0;
	TArray<FName> ChoiceTopicIds;
	bool bChoiceOnly = false;
};

/** A response as used at runtime (FDialogueInfoRow + its FDialogueLineRow lines in order). */
struct FDialogueInfoDef
{
	FName InfoId;
	FName TopicId;
	TArray<FString> Conditions;
	TArray<FText> Lines;
	int32 Priority = 0;
	bool bSayOnce = false;
	bool bGoodbye = false;
	FGameplayTag EventTag;
	FName EventTargetId;
};

/** One selectable topic as shown by the dialogue screen. */
USTRUCT(BlueprintType)
struct FDialogueTopicView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName TopicId;

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FText PromptText;

	/** The response this topic would give has been heard before (drawn dimmed). */
	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Dialogue")
	bool bAlreadySaid = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDialogueStarted, ANPCCharacter*, NPC);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTopicsChanged, const TArray<FDialogueTopicView>&, Topics);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnResponseLine, const FText&, Speaker, const FText&, Line, float, Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDialogueEnded, ANPCCharacter*, NPC);

UCLASS()
class UDialogueSubsystem : public UGameInstanceSubsystem, public ISaveParticipant
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Starts talking to NPC. An NPC-to-NPC conversation it was part of is wound up first. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Dialogue")
	bool StartDialogue(ANPCCharacter* NPC, AActor* Interactor = nullptr);

	/** Plays the response of a topic from the current list. Ignored while a response is being spoken. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Dialogue")
	void SelectTopic(FName TopicId);

	/** Skips to the next line of the current response. Lines also advance on their own. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Dialogue")
	void AdvanceLine();

	/** Ends the dialogue (Goodbye / back / target left) and restores the NPC. Safe to call at any time. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Dialogue")
	void EndDialogue();

	UFUNCTION(BlueprintPure, Category = "Emberlune|Dialogue")
	bool IsDialogueActive() const { return ActiveNPC.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Emberlune|Dialogue")
	ANPCCharacter* GetActiveNPC() const { return ActiveNPC.Get(); }

	/** Topic list as last broadcast; lets a screen that opens late catch up. */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Dialogue")
	TArray<FDialogueTopicView> GetCurrentTopics() const { return CurrentTopics; }

	/** True when the NPC has at least one topic the player could pick now. */
	bool HasAnyTopic(const ANPCCharacter* NPC) const;

	bool HasSaid(FName InfoId) const { return SaidInfoIds.Contains(InfoId); }

	/** Forgets everything (new game). */
	void ResetAll();

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Dialogue")
	FOnDialogueStarted OnDialogueStarted;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Dialogue")
	FOnTopicsChanged OnTopicsChanged;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Dialogue")
	FOnResponseLine OnResponseLine;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Dialogue")
	FOnDialogueEnded OnDialogueEnded;

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

private:
	/** Reads the Topic / Info / Line tables, groups them by id and logs broken references. */
	void LoadContent();

	/** Best response for a topic right now: conditions pass, not an exhausted say-once row, highest priority. */
	bool PickInfo(FName TopicId, FDialogueInfoDef& OutInfo) const;

	const FDialogueTopicDef* FindTopic(FName TopicId) const;

	/** Topics of an NPC that currently have a response. Choices replaces the root list when not empty. */
	TArray<FDialogueTopicView> BuildTopicViews(FName NPCId, const TArray<FName>& Choices) const;

	void RefreshTopics();
	void FinishResponse();
	void CheckRange();

	UFUNCTION()
	void HandleQuestUpdated(FName QuestId);

	/** Content grouped at load time (table order kept). */
	TArray<FDialogueTopicDef> Topics;
	TMap<FName, int32> TopicIndexById;
	TMap<FName, TArray<FDialogueInfoDef>> InfosByTopic;

	TWeakObjectPtr<ANPCCharacter> ActiveNPC;
	TWeakObjectPtr<AActor> ActiveInteractor;

	/** Ids of responses the player has already heard. Saved. */
	UPROPERTY()
	TSet<FName> SaidInfoIds;

	TArray<FDialogueTopicView> CurrentTopics;

	/** Sub-choices offered by the last response; empty = root topic list. */
	TArray<FName> ChoiceTopicIds;

	/** Response being spoken. */
	FDialogueInfoDef CurrentInfo;
	FName CurrentTopicId;
	int32 LineIndex = INDEX_NONE;
	bool bIsSpeaking = false;

	FTimerHandle LineTimer;
	FTimerHandle RangeTimer;

	/** The dialogue ends when the player moves farther away than this. */
	float MaxDialogueDistance = 500.f;

	float MinLineSeconds = 1.5f;
	float SecondsPerCharacter = 0.06f;
};
