#include "NPC/NPCAIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Engine/World.h"
#include "Navigation/PathFollowingComponent.h"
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

	const EPathFollowingRequestResult::Type Result = MoveToLocation(ScheduleLocation, AcceptanceRadius, true, true, true);
	if (Result == EPathFollowingRequestResult::Failed)
	{
		ScheduleRetry();
	}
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
	}
}

void ANPCAIController::ScheduleRetry()
{
	GetWorld()->GetTimerManager().SetTimer(RetryTimer, this, &ANPCAIController::MoveToScheduleTarget, RetryDelay, false);
}
