// Emberlune - 대화 행, NPC 간 대화, 상호작용 액터에서 쓰는 데이터 기반 조건.
// 조건은 엑셀/CSV에 바로 입력할 수 있도록 "Key:Value" 문자열임.
//
//   QuestNotStarted:<QuestId>   퀘스트가 진행 중도 완료도 아님
//   QuestActive:<QuestId>       퀘스트를 수락했고 아직 완료하지 않음
//   QuestReady:<QuestId>        퀘스트가 진행 중이고 모든 목표를 달성함
//   QuestCompleted:<QuestId>    퀘스트 완료
//   Said:<InfoId> / NotSaid:<InfoId>
//   Phase:Day / Phase:Night
//   HourBetween:<Start>-<End>   예: HourBetween:20-6 (자정을 넘어감)

#pragma once

#include "CoreMinimal.h"

class UGameInstance;

struct FEmberConditions
{
	static bool Evaluate(const UGameInstance* GameInstance, const FString& Condition);

	/** 모든 조건을 통과하면 true (빈 목록은 통과). */
	static bool EvaluateAll(const UGameInstance* GameInstance, const TArray<FString>& Conditions);
};
