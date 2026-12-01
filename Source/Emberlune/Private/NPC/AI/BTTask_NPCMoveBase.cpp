#include "NPC/AI/BTTask_NPCMoveBase.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BrainComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "NPC/NPCAIController.h"

UBTTask_NPCMoveBase::UBTTask_NPCMoveBase()
{
	INIT_TASK_NODE_NOTIFY_FLAGS();
}

void UBTTask_NPCMoveBase::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FBTNPCMoveMemory>(NodeMemory, InitType);
}

void UBTTask_NPCMoveBase::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const
{
	CleanupNodeMemory<FBTNPCMoveMemory>(NodeMemory, CleanupType);
}

ANPCAIController* UBTTask_NPCMoveBase::GetNPCController(const UBehaviorTreeComponent& OwnerComp)
{
	return Cast<ANPCAIController>(OwnerComp.GetAIOwner());
}

void UBTTask_NPCMoveBase::ResolveKey(FBlackboardKeySelector& Key, const UBehaviorTree& Asset)
{
	if (const UBlackboardData* BBAsset = Asset.GetBlackboardAsset())
	{
		Key.ResolveSelectedKey(*BBAsset);
	}
}

EBTNodeResult::Type UBTTask_NPCMoveBase::RequestMove(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory, const FVector& Goal) const
{
	AAIController* AI = OwnerComp.GetAIOwner();
	if (!AI)
	{
		return EBTNodeResult::Failed;
	}

	StopWaitingForMessages(OwnerComp);

	// 목표는 이미 내비메시 위에 있으므로 다시 투영하지 않음. 목표가 같으면 엔진이 지금 경로를 재사용함.
	const EPathFollowingRequestResult::Type Result = AI->MoveToLocation(Goal, AcceptanceRadius, true, true, false);
	switch (Result)
	{
	case EPathFollowingRequestResult::AlreadyAtGoal:
		return EBTNodeResult::Succeeded;

	case EPathFollowingRequestResult::RequestSuccessful:
		Memory.MoveRequestID = AI->GetCurrentMoveRequestID();
		WaitForMessage(OwnerComp, UBrainComponent::AIMessage_MoveFinished, Memory.MoveRequestID.GetID());
		return EBTNodeResult::InProgress;

	default:
		return EBTNodeResult::Failed;
	}
}

void UBTTask_NPCMoveBase::OnMessage(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, FName Message, int32 RequestID, bool bSuccess)
{
	FBTNPCMoveMemory* Memory = CastInstanceNodeMemory<FBTNPCMoveMemory>(NodeMemory);
	if (Message == UBrainComponent::AIMessage_MoveFinished && OwnerComp.GetTaskStatus(this) == EBTTaskStatus::Active)
	{
		// 다음 구간을 이미 요청해서 끝난(중단된) 이전 요청의 메시지는 무시.
		if (Memory->MoveRequestID.IsEquivalent(RequestID))
		{
			Memory->MoveRequestID = FAIRequestID::InvalidRequest;
			OnMoveFinished(OwnerComp, *Memory, bSuccess);
		}
		return;
	}

	Super::OnMessage(OwnerComp, NodeMemory, Message, RequestID, bSuccess);
}

EBTNodeResult::Type UBTTask_NPCMoveBase::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FBTNPCMoveMemory* Memory = CastInstanceNodeMemory<FBTNPCMoveMemory>(NodeMemory);
	AAIController* AI = OwnerComp.GetAIOwner();

	// 우리가 보낸 이동이 아직 진행 중일 때만 멈춤 (다른 노드의 이동은 건드리지 않음).
	if (AI && Memory->MoveRequestID.IsValid() && AI->GetCurrentMoveRequestID() == Memory->MoveRequestID
		&& AI->GetMoveStatus() != EPathFollowingStatus::Idle)
	{
		AI->StopMovement();
	}

	Memory->MoveRequestID = FAIRequestID::InvalidRequest;
	Memory->ContinueDelay = 0.f;
	return EBTNodeResult::Aborted;
}
