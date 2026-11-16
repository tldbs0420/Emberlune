// Emberlune - Service layer. Runtime progress of quests.
//  UQuestObjective: one goal; knows its own condition and progress and decides whether an event is for it
//                   (Information Expert, Polymorphism). A new goal type = one more subclass (OCP).
//  UQuestInstance:  an accepted quest and its objectives.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GameplayTagContainer.h"
#include "Core/EmberTypes.h"
#include "Data/EmberDataRows.h"
#include "QuestObjective.generated.h"

struct FGameEvent;

UCLASS(Abstract)
class UQuestObjective : public UObject
{
	GENERATED_BODY()

public:
	/** Factory: creates the subclass that matches the definition's type. */
	static UQuestObjective* Create(UObject* Outer, const FQuestObjectiveDef& Def);

	/** Returns true when the event changed this objective's progress. */
	virtual bool HandleEvent(const FGameEvent& Event) PURE_VIRTUAL(UQuestObjective::HandleEvent, return false;);

	bool IsSatisfied() const { return CurrentCount >= GetRequiredCount(); }

	int32 GetCurrentCount() const { return CurrentCount; }
	int32 GetRequiredCount() const { return bOneShot ? 1 : FMath::Max(1, RequiredCount); }
	const FText& GetDescription() const { return Description; }

	/** Used when restoring a save. */
	void SetCurrentCount(int32 InCount) { CurrentCount = FMath::Clamp(InCount, 0, GetRequiredCount()); }

protected:
	/** Counts the event when it has the expected tag and targets this objective. */
	bool CountIfMatching(const FGameEvent& Event, const FGameplayTag& ExpectedTag);

	UPROPERTY()
	FName TargetId;

	UPROPERTY()
	int32 RequiredCount = 1;

	UPROPERTY()
	int32 CurrentCount = 0;

	UPROPERTY()
	bool bOneShot = false;

	UPROPERTY()
	FText Description;
};

/** Reach an ALocationMarker. */
UCLASS()
class UVisitLocationObjective : public UQuestObjective
{
	GENERATED_BODY()

public:
	virtual bool HandleEvent(const FGameEvent& Event) override;
};

/** Use an AInteractableActor. */
UCLASS()
class UInteractObjective : public UQuestObjective
{
	GENERATED_BODY()

public:
	virtual bool HandleEvent(const FGameEvent& Event) override;
};

/** Talk to an NPC. */
UCLASS()
class UTalkToNPCObjective : public UQuestObjective
{
	GENERATED_BODY()

public:
	virtual bool HandleEvent(const FGameEvent& Event) override;
};

UCLASS()
class UQuestInstance : public UObject
{
	GENERATED_BODY()

public:
	bool AreObjectivesDone() const;

	UPROPERTY()
	FName QuestId;

	UPROPERTY()
	EQuestState State = EQuestState::Inactive;

	UPROPERTY()
	TArray<TObjectPtr<UQuestObjective>> Objectives;
};
