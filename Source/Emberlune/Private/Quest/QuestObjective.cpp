#include "Quest/QuestObjective.h"
#include "Core/EmberGameplayTags.h"
#include "Core/GameEventSubsystem.h"

UQuestObjective* UQuestObjective::Create(UObject* Outer, const FQuestObjectiveDef& Def)
{
	UClass* ObjectiveClass = nullptr;
	switch (Def.ObjectiveType)
	{
	case EQuestObjectiveType::VisitLocation:
		ObjectiveClass = UVisitLocationObjective::StaticClass();
		break;
	case EQuestObjectiveType::Interact:
		ObjectiveClass = UInteractObjective::StaticClass();
		break;
	case EQuestObjectiveType::TalkToNPC:
		ObjectiveClass = UTalkToNPCObjective::StaticClass();
		break;
	case EQuestObjectiveType::CollectItem:
		ObjectiveClass = UCollectItemObjective::StaticClass();
		break;
	}

	if (!ObjectiveClass)
	{
		return nullptr;
	}

	UQuestObjective* Objective = NewObject<UQuestObjective>(Outer, ObjectiveClass);
	Objective->TargetId = Def.TargetId;
	Objective->RequiredCount = Def.RequiredCount;
	Objective->bOneShot = Def.bOneShot;
	Objective->Description = Def.Description;
	return Objective;
}

bool UQuestObjective::CountIfMatching(const FGameEvent& Event, const FGameplayTag& ExpectedTag)
{
	// 끝난(또는 1회성) 목표는 같은 이벤트가 반복돼도 무시함.
	if (IsSatisfied() || !Event.EventTag.MatchesTag(ExpectedTag) || Event.TargetId != TargetId)
	{
		return false;
	}

	++CurrentCount;
	return true;
}

bool UVisitLocationObjective::HandleEvent(const FGameEvent& Event)
{
	return CountIfMatching(Event, EmberTags::Event_Location_Reached);
}

bool UInteractObjective::HandleEvent(const FGameEvent& Event)
{
	return CountIfMatching(Event, EmberTags::Event_Interact);
}

bool UTalkToNPCObjective::HandleEvent(const FGameEvent& Event)
{
	return CountIfMatching(Event, EmberTags::Event_Dialogue_Ended);
}

bool UCollectItemObjective::HandleEvent(const FGameEvent& Event)
{
	if (IsSatisfied() || !Event.EventTag.MatchesTagExact(EmberTags::Event_Item_Acquired) || Event.TargetId != TargetId)
	{
		return false;
	}

	SetCurrentCount(CurrentCount + FMath::Max(1, Event.Count));
	return true;
}

bool UQuestInstance::AreObjectivesDone() const
{
	for (const UQuestObjective* Objective : Objectives)
	{
		if (Objective && !Objective->IsSatisfied())
		{
			return false;
		}
	}
	return true;
}
