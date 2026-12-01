#include "NPC/AI/BTTask_WanderAroundTarget.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Name.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "NavigationSystem.h"
#include "NPC/NPCAIController.h"

UBTTask_WanderAroundTarget::UBTTask_WanderAroundTarget()
{
	NodeName = TEXT("Wander Around Target");
	INIT_TASK_NODE_NOTIFY_FLAGS();

	TargetLocationKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_WanderAroundTarget, TargetLocationKey));
	TargetLocationKey.SelectedKeyName = ANPCAIController::Key_TargetLocation;
	ActivityTagKey.AddNameFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_WanderAroundTarget, ActivityTagKey));
	ActivityTagKey.SelectedKeyName = ANPCAIController::Key_ActivityTag;
}

void UBTTask_WanderAroundTarget::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);
	ResolveKey(TargetLocationKey, Asset);
	ResolveKey(ActivityTagKey, Asset);
}

FString UBTTask_WanderAroundTarget::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s: around %s\nradius by %s"), *Super::GetStaticDescription(),
		*TargetLocationKey.SelectedKeyName.ToString(), *ActivityTagKey.SelectedKeyName.ToString());
}

EBTNodeResult::Type UBTTask_WanderAroundTarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FBTNPCMoveMemory* Memory = CastInstanceNodeMemory<FBTNPCMoveMemory>(NodeMemory);
	Memory->ContinueDelay = 0.f;
	Memory->MoveRequestID = FAIRequestID::InvalidRequest;

	const ANPCAIController* AI = GetNPCController(OwnerComp);
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!AI || !BB || !BB->IsVectorValueSet(TargetLocationKey.GetSelectedKeyID()))
	{
		return EBTNodeResult::Failed;
	}

	const FName Activity = BB->GetValue<UBlackboardKeyType_Name>(ActivityTagKey.GetSelectedKeyID());
	const float Radius = AI->GetWanderRadius(Activity);
	if (Radius <= 0.f)
	{
		return EBTNodeResult::Failed;
	}

	const FVector Center = BB->GetValue<UBlackboardKeyType_Vector>(TargetLocationKey.GetSelectedKeyID());
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(OwnerComp.GetWorld());
	FNavLocation Spot;
	if (!Nav || !Nav->GetRandomReachablePointInRadius(Center, Radius, Spot))
	{
		return EBTNodeResult::Failed;
	}

	Memory->bGoalIsTarget = true;
	return RequestMove(OwnerComp, *Memory, Spot.Location);
}

void UBTTask_WanderAroundTarget::OnMoveFinished(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory, bool bSuccess)
{
	// 배회 이동 종료 (도착 여부와 무관): 잠시 서 있다가 다음 지점을 고름 (BT의 Wait).
	FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
}
