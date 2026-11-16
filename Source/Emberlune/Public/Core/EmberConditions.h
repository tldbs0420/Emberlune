// Emberlune - data-driven conditions used by dialogue rows, ambient conversations and interactables.
// A condition is a "Key:Value" string so it can be typed directly in Excel/CSV.
//
//   QuestNotStarted:<QuestId>   quest is neither active nor completed
//   QuestActive:<QuestId>       quest is accepted and not completed
//   QuestReady:<QuestId>        quest is active and all objectives are done
//   QuestCompleted:<QuestId>    quest is completed
//   Said:<InfoId> / NotSaid:<InfoId>
//   Phase:Day / Phase:Night
//   HourBetween:<Start>-<End>   e.g. HourBetween:20-6 (wraps over midnight)

#pragma once

#include "CoreMinimal.h"

class UGameInstance;

struct FEmberConditions
{
	static bool Evaluate(const UGameInstance* GameInstance, const FString& Condition);

	/** True when every condition passes (an empty list passes). */
	static bool EvaluateAll(const UGameInstance* GameInstance, const TArray<FString>& Conditions);
};
