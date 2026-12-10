// Emberlune - Service 계층. 퀘스트의 런타임 진행 상황.
//  UQuestObjective: 목표 하나. 자기 조건과 진행을 알고 이벤트가 자기 것인지 판단함
//                   (Information Expert, Polymorphism). 새 목표 종류 = 하위 클래스 하나 추가 (OCP).
//  UQuestInstance:  수락한 퀘스트와 그 목표들.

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
	/** 팩토리: 정의의 타입에 맞는 하위 클래스를 만듦. */
	static UQuestObjective* Create(UObject* Outer, const FQuestObjectiveDef& Def);

	/** 이벤트가 이 목표의 진행을 바꿨으면 true. */
	virtual bool HandleEvent(const FGameEvent& Event) PURE_VIRTUAL(UQuestObjective::HandleEvent, return false;);

	bool IsSatisfied() const { return CurrentCount >= GetRequiredCount(); }

	int32 GetCurrentCount() const { return CurrentCount; }
	int32 GetRequiredCount() const { return bOneShot ? 1 : FMath::Max(1, RequiredCount); }
	const FText& GetDescription() const { return Description; }

	/** 저장을 복원할 때 사용. */
	void SetCurrentCount(int32 InCount) { CurrentCount = FMath::Clamp(InCount, 0, GetRequiredCount()); }

protected:
	/** 기대한 태그이고 이 목표를 대상으로 하면 이벤트를 셈. */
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

/** ALocationMarker에 도착. */
UCLASS()
class UVisitLocationObjective : public UQuestObjective
{
	GENERATED_BODY()

public:
	virtual bool HandleEvent(const FGameEvent& Event) override;
};

/** AInteractableActor 사용. */
UCLASS()
class UInteractObjective : public UQuestObjective
{
	GENERATED_BODY()

public:
	virtual bool HandleEvent(const FGameEvent& Event) override;
};

/** NPC와 대화. */
UCLASS()
class UTalkToNPCObjective : public UQuestObjective
{
	GENERATED_BODY()

public:
	virtual bool HandleEvent(const FGameEvent& Event) override;
};

/** 아이템 모으기. 얻은 개수만큼 진행함 (예: 약초 3개). */
UCLASS()
class UCollectItemObjective : public UQuestObjective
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
