#include "NPC/AI/BTTask_MoveToScheduleTarget.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "GameFramework/Pawn.h"
#include "NavigationSystem.h"
#include "NPC/NPCAIController.h"

UBTTask_MoveToScheduleTarget::UBTTask_MoveToScheduleTarget()
{
	NodeName = TEXT("Move To Schedule Target");
	INIT_TASK_NODE_NOTIFY_FLAGS();

	TargetLocationKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_MoveToScheduleTarget, TargetLocationKey));
	TargetLocationKey.SelectedKeyName = ANPCAIController::Key_TargetLocation;
}

void UBTTask_MoveToScheduleTarget::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);
	ResolveKey(TargetLocationKey, Asset);
}

FString UBTTask_MoveToScheduleTarget::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s: %s\nWaypoint step %.0f cm"), *Super::GetStaticDescription(),
		*TargetLocationKey.SelectedKeyName.ToString(), WaypointStepDistance);
}

EBTNodeResult::Type UBTTask_MoveToScheduleTarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FBTNPCMoveMemory* Memory = CastInstanceNodeMemory<FBTNPCMoveMemory>(NodeMemory);
	Memory->ContinueDelay = 0.f;
	Memory->MoveRequestID = FAIRequestID::InvalidRequest;
	return StartLeg(OwnerComp, *Memory);
}

EBTNodeResult::Type UBTTask_MoveToScheduleTarget::StartLeg(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory) const
{
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!BB || !BB->IsVectorValueSet(TargetLocationKey.GetSelectedKeyID()))
	{
		return EBTNodeResult::Failed;
	}
	const FVector Target = BB->GetValue<UBlackboardKeyType_Vector>(TargetLocationKey.GetSelectedKeyID());

	if (IsAtTarget(OwnerComp, Target))
	{
		return EBTNodeResult::Succeeded;
	}

	FVector Goal;
	if (!FindMoveGoal(OwnerComp, Target, Goal, Memory.bGoalIsTarget))
	{
		return EBTNodeResult::Failed;
	}

	const EBTNodeResult::Type Result = RequestMove(OwnerComp, Memory, Goal);
	if (Result == EBTNodeResult::Succeeded && !Memory.bGoalIsTarget)
	{
		// 웨이포인트에 이미 서 있음: 앞쪽 내비메시가 생기길 기다렸다가 다시 시도.
		Memory.ContinueDelay = FMath::Max(PartialPathContinueDelay, 0.1f);
		return EBTNodeResult::InProgress;
	}
	return Result;
}

bool UBTTask_MoveToScheduleTarget::IsAtTarget(const UBehaviorTreeComponent& OwnerComp, const FVector& Target) const
{
	const AAIController* AI = OwnerComp.GetAIOwner();
	const APawn* Pawn = AI ? AI->GetPawn() : nullptr;
	return Pawn && FVector::Dist2D(Pawn->GetActorLocation(), Target) <= AcceptanceRadius * 2.f;
}

bool UBTTask_MoveToScheduleTarget::FindMoveGoal(const UBehaviorTreeComponent& OwnerComp, const FVector& Target,
	FVector& OutGoal, bool& bOutGoalIsTarget) const
{
	const AAIController* AI = OwnerComp.GetAIOwner();
	const APawn* Pawn = AI ? AI->GetPawn() : nullptr;
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(OwnerComp.GetWorld());
	if (!Pawn || !Nav)
	{
		return false;
	}

	// 일반적인 경우: 목적지 주변에 이미 내비메시가 있음.
	FNavLocation Projected;
	if (Nav->ProjectPointToNavigation(Target, Projected, FVector(200.f, 200.f, 500.f)))
	{
		OutGoal = Projected.Location;
		bOutGoalIsTarget = true;
		return true;
	}

	// 내비메시는 내비게이션 인보커 주변에만 있음. 아직 목적지 근처에 아무도 없으면
	// 우리가 만든 영역 안에서 그쪽으로 한 걸음 걸어감. 그러면 내비메시가 따라옴.
	const FVector From = Pawn->GetActorLocation();
	FVector Direction = Target - From;
	Direction.Z = 0.f;
	const float Distance = Direction.Size();
	if (Distance < KINDA_SMALL_NUMBER)
	{
		return false;
	}
	Direction /= Distance;

	const FVector Waypoint = From + Direction * FMath::Min(Distance, WaypointStepDistance);
	if (Nav->ProjectPointToNavigation(Waypoint, Projected, FVector(500.f, 500.f, 2000.f)))
	{
		OutGoal = Projected.Location;
		bOutGoalIsTarget = false;
		return true;
	}
	return false;
}

void UBTTask_MoveToScheduleTarget::OnMoveFinished(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory, bool bSuccess)
{
	// 막힘 / 경로 이탈 / 중단: 실패로 끝내면 BT가 RetryDelay만큼 기다렸다가 다시 시도함.
	if (!bSuccess)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	const FVector Target = BB ? BB->GetValue<UBlackboardKeyType_Vector>(TargetLocationKey.GetSelectedKeyID()) : FVector::ZeroVector;
	if (Memory.bGoalIsTarget || IsAtTarget(OwnerComp, Target))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		return;
	}

	// 웨이포인트 또는 부분 경로의 끝에 도착함 ("성공"이지만 목적지는 아님).
	// 새 위치 주변 타일이 만들어지면 이어서 감.
	Memory.ContinueDelay = FMath::Max(PartialPathContinueDelay, 0.1f);
}

void UBTTask_MoveToScheduleTarget::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	FBTNPCMoveMemory* Memory = CastInstanceNodeMemory<FBTNPCMoveMemory>(NodeMemory);
	if (Memory->ContinueDelay <= 0.f)
	{
		return;
	}

	Memory->ContinueDelay -= DeltaSeconds;
	if (Memory->ContinueDelay <= 0.f)
	{
		Memory->ContinueDelay = 0.f;
		const EBTNodeResult::Type Result = StartLeg(OwnerComp, *Memory);
		if (Result != EBTNodeResult::InProgress)
		{
			FinishLatentTask(OwnerComp, Result);
		}
	}
}
