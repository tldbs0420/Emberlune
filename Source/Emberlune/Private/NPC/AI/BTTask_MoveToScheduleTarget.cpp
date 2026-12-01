#include "NPC/AI/BTTask_MoveToScheduleTarget.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "GameFramework/Pawn.h"
#include "NavigationSystem.h"
#include "NPC/NPCAIController.h"
#include "World/RoadNetworkSubsystem.h"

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
	return FString::Printf(TEXT("%s: %s\n%s, waypoint step %.0f cm"), *Super::GetStaticDescription(),
		*TargetLocationKey.SelectedKeyName.ToString(), bFollowRoads ? TEXT("follows roads") : TEXT("direct"), WaypointStepDistance);
}

bool UBTTask_MoveToScheduleTarget::GetTarget(const UBehaviorTreeComponent& OwnerComp, FVector& OutTarget) const
{
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!BB || !BB->IsVectorValueSet(TargetLocationKey.GetSelectedKeyID()))
	{
		return false;
	}
	OutTarget = BB->GetValue<UBlackboardKeyType_Vector>(TargetLocationKey.GetSelectedKeyID());
	return true;
}

float UBTTask_MoveToScheduleTarget::DistToPawn2D(const UBehaviorTreeComponent& OwnerComp, const FVector& Location) const
{
	const AAIController* AI = OwnerComp.GetAIOwner();
	const APawn* Pawn = AI ? AI->GetPawn() : nullptr;
	return Pawn ? FVector::Dist2D(Pawn->GetActorLocation(), Location) : TNumericLimits<float>::Max();
}

EBTNodeResult::Type UBTTask_MoveToScheduleTarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FBTNPCMoveMemory* Memory = CastInstanceNodeMemory<FBTNPCMoveMemory>(NodeMemory);
	Memory->ContinueDelay = 0.f;
	Memory->MoveRequestID = FAIRequestID::InvalidRequest;
	Memory->Route.Reset();
	Memory->RouteIndex = 0;

	FVector Target;
	const AAIController* AI = OwnerComp.GetAIOwner();
	if (!GetTarget(OwnerComp, Target) || !AI || !AI->GetPawn())
	{
		return EBTNodeResult::Failed;
	}
	if (DistToPawn2D(OwnerComp, Target) <= ArriveDistance)
	{
		return EBTNodeResult::Succeeded;
	}

	// 먼 목적지: 마을 길을 따라가는 지점 목록. 노드가 없거나 길이 너무 돌아가면 바로 감.
	if (bFollowRoads && DistToPawn2D(OwnerComp, Target) > MinRoadDistance)
	{
		if (const URoadNetworkSubsystem* Roads = OwnerComp.GetWorld()->GetSubsystem<URoadNetworkSubsystem>())
		{
			Roads->FindRoute(AI->GetPawn()->GetActorLocation(), Target,
				FMath::FRandRange(-RoadLateralSpread, RoadLateralSpread), Memory->Route);
		}
	}

	return StartLeg(OwnerComp, *Memory);
}

EBTNodeResult::Type UBTTask_MoveToScheduleTarget::StartLeg(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory) const
{
	FVector Target;
	if (!GetTarget(OwnerComp, Target))
	{
		return EBTNodeResult::Failed;
	}

	const bool bRouteLeg = Memory.RouteIndex < Memory.Route.Num();
	if (!bRouteLeg && DistToPawn2D(OwnerComp, Target) <= ArriveDistance)
	{
		return EBTNodeResult::Succeeded;
	}

	const FVector Dest = bRouteLeg ? Memory.Route[Memory.RouteIndex] : Target;
	FVector Goal;
	if (!FindMoveGoal(OwnerComp, Dest, Goal, Memory.bGoalIsTarget))
	{
		return EBTNodeResult::Failed;
	}

	const EBTNodeResult::Type Result = RequestMove(OwnerComp, Memory, Goal);
	if (Result != EBTNodeResult::Succeeded)
	{
		return Result;
	}

	// 이미 구간 목표에 서 있음.
	if (!Memory.bGoalIsTarget)
	{
		// 중간 지점: 앞쪽 내비메시가 생기길 기다렸다가 다시 시도.
		Memory.ContinueDelay = FMath::Max(PartialPathContinueDelay, 0.1f);
		return EBTNodeResult::InProgress;
	}
	if (bRouteLeg)
	{
		++Memory.RouteIndex;
		return StartLeg(OwnerComp, Memory);
	}
	return EBTNodeResult::Succeeded;
}

void UBTTask_MoveToScheduleTarget::AdvanceRoute(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory) const
{
	++Memory.RouteIndex;
	const EBTNodeResult::Type Result = StartLeg(OwnerComp, Memory);
	if (Result != EBTNodeResult::InProgress)
	{
		FinishLatentTask(OwnerComp, Result);
	}
}

bool UBTTask_MoveToScheduleTarget::FindMoveGoal(const UBehaviorTreeComponent& OwnerComp, const FVector& Dest,
	FVector& OutGoal, bool& bOutGoalIsDest) const
{
	const AAIController* AI = OwnerComp.GetAIOwner();
	const APawn* Pawn = AI ? AI->GetPawn() : nullptr;
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(OwnerComp.GetWorld());
	if (!Pawn || !Nav)
	{
		return false;
	}

	// 일반적인 경우: 목표 주변에 이미 내비메시가 있음.
	FNavLocation Projected;
	if (Nav->ProjectPointToNavigation(Dest, Projected, FVector(200.f, 200.f, 500.f)))
	{
		OutGoal = Projected.Location;
		bOutGoalIsDest = true;
		return true;
	}

	// 내비메시는 내비게이션 인보커 주변에만 있음. 아직 목표 근처에 아무도 없으면
	// 우리가 만든 영역 안에서 그쪽으로 한 걸음 걸어감. 그러면 내비메시가 따라옴.
	const FVector From = Pawn->GetActorLocation();
	FVector Direction = Dest - From;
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
		bOutGoalIsDest = false;
		return true;
	}
	return false;
}

void UBTTask_MoveToScheduleTarget::OnMoveFinished(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory, bool bSuccess)
{
	// 막힘 / 경로 이탈 / 중단: 실패로 끝내면 BT가 RetryDelay만큼 기다렸다가 다시 시도함 (길 경로도 다시 계산).
	if (!bSuccess)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	const bool bRouteLeg = Memory.RouteIndex < Memory.Route.Num();
	if (bRouteLeg && Memory.bGoalIsTarget && DistToPawn2D(OwnerComp, Memory.Route[Memory.RouteIndex]) <= RoadPointSwitchDistance * 2.f)
	{
		AdvanceRoute(OwnerComp, Memory);
		return;
	}

	FVector Target;
	if (!bRouteLeg && GetTarget(OwnerComp, Target) && DistToPawn2D(OwnerComp, Target) <= ArriveDistance)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		return;
	}

	// 웨이포인트 또는 부분 경로의 끝에 도착함 ("성공"이지만 구간 목표는 아님).
	// 새 위치 주변 타일이 만들어지면 같은 구간을 이어서 감.
	Memory.ContinueDelay = FMath::Max(PartialPathContinueDelay, 0.1f);
}

void UBTTask_MoveToScheduleTarget::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	FBTNPCMoveMemory* Memory = CastInstanceNodeMemory<FBTNPCMoveMemory>(NodeMemory);

	// 길 위 지점 근처에 오면 멈추지 않고 다음 지점으로 이어서 걸음.
	if (Memory->ContinueDelay <= 0.f && Memory->MoveRequestID.IsValid() && Memory->bGoalIsTarget
		&& Memory->RouteIndex < Memory->Route.Num()
		&& DistToPawn2D(OwnerComp, Memory->Route[Memory->RouteIndex]) <= RoadPointSwitchDistance)
	{
		AdvanceRoute(OwnerComp, *Memory);
		return;
	}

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
