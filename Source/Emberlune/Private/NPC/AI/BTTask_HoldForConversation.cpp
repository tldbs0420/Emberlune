#include "NPC/AI/BTTask_HoldForConversation.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

UBTTask_HoldForConversation::UBTTask_HoldForConversation()
{
	NodeName = TEXT("Hold For Conversation");
	INIT_TASK_NODE_NOTIFY_FLAGS();
}

EBTNodeResult::Type UBTTask_HoldForConversation::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (AAIController* AI = OwnerComp.GetAIOwner())
	{
		AI->StopMovement();
	}

	// 끝나지 않음: 대화가 끝나면 위쪽 데코레이터(bInConversation)가 이 가지를 중단함.
	return EBTNodeResult::InProgress;
}

EBTNodeResult::Type UBTTask_HoldForConversation::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	return EBTNodeResult::Aborted;
}
