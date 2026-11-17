#include "NPC/NPCAIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Engine/World.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "NPC/NPCCharacter.h"
#include "NPC/NPCScheduleComponent.h"

const FName ANPCAIController::Key_TargetLocation(TEXT("TargetLocation"));
const FName ANPCAIController::Key_ActivityTag(TEXT("ActivityTag"));
const FName ANPCAIController::Key_InConversation(TEXT("bInConversation"));
const FName ANPCAIController::Key_RetryDelay(TEXT("RetryDelay"));

void ANPCAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (BehaviorTreeAsset)
	{
		RunBehaviorTree(BehaviorTreeAsset);

		if (UBlackboardComponent* BB = GetBlackboardComponent())
		{
			BB->SetValueAsFloat(Key_RetryDelay, RetryDelay);
			BB->SetValueAsBool(Key_InConversation, false);
		}
	}

	// The schedule may have been evaluated before this controller existed.
	if (const ANPCCharacter* NPC = Cast<ANPCCharacter>(InPawn))
	{
		NPC->GetSchedule()->ApplyCurrentSchedule();
	}
}

void ANPCAIController::OnUnPossess()
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RetryTimer);
	}

	Super::OnUnPossess();
}

void ANPCAIController::SetScheduleTarget(const FVector& Location, FName Activity)
{
	// An unchanged destination keeps the current path instead of requesting a new one.
	const bool bSameTarget = bHasScheduleTarget && ScheduleLocation.Equals(Location, 1.f);

	ScheduleLocation = Location;
	ScheduleActivity = Activity;
	bHasScheduleTarget = true;

	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->SetValueAsVector(Key_TargetLocation, Location);
		BB->SetValueAsName(Key_ActivityTag, Activity);
	}

	if (!BehaviorTreeAsset && !(bSameTarget && GetMoveStatus() == EPathFollowingStatus::Moving))
	{
		MoveToScheduleTarget();
	}
}

void ANPCAIController::PauseForConversation(bool bPause)
{
	bPausedForConversation = bPause;

	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->SetValueAsBool(Key_InConversation, bPause);
	}

	if (bPause)
	{
		GetWorld()->GetTimerManager().ClearTimer(RetryTimer);
		StopMovement();
	}
	else if (!BehaviorTreeAsset)
	{
		MoveToScheduleTarget();
	}
}

void ANPCAIController::FocusOn(AActor* Target)
{
	if (Target)
	{
		SetFocus(Target, EAIFocusPriority::Gameplay);
	}
	else
	{
		ClearFocus(EAIFocusPriority::Gameplay);
	}
}

void ANPCAIController::MoveToScheduleTarget()
{
	if (!bHasScheduleTarget || bPausedForConversation || !GetPawn())
	{
		return;
	}

	FVector Goal;
	if (!FindMoveGoal(Goal))
	{
		ScheduleRetry();
		return;
	}

	// The goal is already on the navmesh, so it is not projected again.
	const EPathFollowingRequestResult::Type Result = MoveToLocation(Goal, AcceptanceRadius, true, true, false);
	if (Result == EPathFollowingRequestResult::Failed)
	{
		ScheduleRetry();
	}
}

bool ANPCAIController::FindMoveGoal(FVector& OutGoal) const
{
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const APawn* MyPawn = GetPawn();
	if (!Nav || !MyPawn)
	{
		return false;
	}

	// Normal case: the destination area already has navmesh.
	FNavLocation Projected;
	if (Nav->ProjectPointToNavigation(ScheduleLocation, Projected, FVector(200.f, 200.f, 500.f)))
	{
		OutGoal = Projected.Location;
		return true;
	}

	// Navmesh exists only around navigation invokers. When nobody is near the destination yet,
	// walk a step towards it inside our own generated area; the navmesh then follows us there.
	const FVector From = MyPawn->GetActorLocation();
	FVector Direction = ScheduleLocation - From;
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
		return true;
	}
	return false;
}

void ANPCAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);

	if (BehaviorTreeAsset || bPausedForConversation)
	{
		return;
	}

	// Blocked / off path / invalid: wait and try again. Aborted means we stopped or re-targeted on purpose.
	if (Result.Code != EPathFollowingResult::Success && Result.Code != EPathFollowingResult::Aborted)
	{
		ScheduleRetry();
		return;
	}

	// Navmesh exists only around navigation invokers, so a far target yields a partial path that ends
	// at the edge of the generated area. Arriving there is "success" but not the destination: continue
	// once the tiles around the new position are built.
	if (Result.Code == EPathFollowingResult::Success && GetPawn()
		&& FVector::Dist2D(GetPawn()->GetActorLocation(), ScheduleLocation) > AcceptanceRadius * 2.f)
	{
		ScheduleRetry(PartialPathContinueDelay);
	}
}

void ANPCAIController::ScheduleRetry(float Delay)
{
	GetWorld()->GetTimerManager().SetTimer(RetryTimer, this, &ANPCAIController::MoveToScheduleTarget,
		Delay >= 0.f ? Delay : RetryDelay, false);
}
