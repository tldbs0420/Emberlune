#include "Core/EmberConditions.h"
#include "Emberlune.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Dialogue/DialogueSubsystem.h"
#include "Quest/QuestSubsystem.h"
#include "World/WorldTimeSubsystem.h"

bool FEmberConditions::Evaluate(const UGameInstance* GameInstance, const FString& Condition)
{
	const FString Trimmed = Condition.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return true;
	}
	if (!GameInstance)
	{
		return false;
	}

	FString Key;
	FString Value;
	if (!Trimmed.Split(TEXT(":"), &Key, &Value))
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Condition] '%s' is not in Key:Value form."), *Trimmed);
		return false;
	}
	Key.TrimStartAndEndInline();
	Value.TrimStartAndEndInline();
	const FName Id(*Value);

	const UQuestSubsystem* Quests = GameInstance->GetSubsystem<UQuestSubsystem>();
	const UDialogueSubsystem* Dialogue = GameInstance->GetSubsystem<UDialogueSubsystem>();
	const UWorld* World = GameInstance->GetWorld();
	const UWorldTimeSubsystem* Time = World ? World->GetSubsystem<UWorldTimeSubsystem>() : nullptr;

	if (Key.Equals(TEXT("QuestNotStarted"), ESearchCase::IgnoreCase))
	{
		return Quests && !Quests->IsQuestActive(Id) && !Quests->IsQuestCompleted(Id);
	}
	if (Key.Equals(TEXT("QuestActive"), ESearchCase::IgnoreCase))
	{
		return Quests && Quests->IsQuestActive(Id);
	}
	if (Key.Equals(TEXT("QuestReady"), ESearchCase::IgnoreCase))
	{
		return Quests && Quests->IsQuestActive(Id) && Quests->AreObjectivesDone(Id);
	}
	if (Key.Equals(TEXT("QuestCompleted"), ESearchCase::IgnoreCase))
	{
		return Quests && Quests->IsQuestCompleted(Id);
	}
	if (Key.Equals(TEXT("Said"), ESearchCase::IgnoreCase))
	{
		return Dialogue && Dialogue->HasSaid(Id);
	}
	if (Key.Equals(TEXT("NotSaid"), ESearchCase::IgnoreCase))
	{
		return Dialogue && !Dialogue->HasSaid(Id);
	}
	if (Key.Equals(TEXT("Phase"), ESearchCase::IgnoreCase))
	{
		if (!Time)
		{
			return false;
		}
		const bool bWantNight = Value.Equals(TEXT("Night"), ESearchCase::IgnoreCase);
		return (Time->GetDayPhase() == EDayPhase::Night) == bWantNight;
	}
	if (Key.Equals(TEXT("HourBetween"), ESearchCase::IgnoreCase))
	{
		FString StartStr;
		FString EndStr;
		if (!Time || !Value.Split(TEXT("-"), &StartStr, &EndStr))
		{
			return false;
		}
		return UWorldTimeSubsystem::IsHourInRange(Time->GetCurrentHour(), FCString::Atof(*StartStr), FCString::Atof(*EndStr));
	}

	UE_LOG(LogEmberlune, Warning, TEXT("[Condition] Unknown condition key '%s'."), *Key);
	return false;
}

bool FEmberConditions::EvaluateAll(const UGameInstance* GameInstance, const TArray<FString>& Conditions)
{
	for (const FString& Condition : Conditions)
	{
		if (!Evaluate(GameInstance, Condition))
		{
			return false;
		}
	}
	return true;
}
