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

ANPCAIController::ANPCAIController()
{
	WanderRadiusByActivity.Add(TEXT("Work"), 300.f);
	WanderRadiusByActivity.Add(TEXT("Idle"), 600.f);
	// 광장처럼 붐비는 곳에서 어슬렁거림 (거기서 다른 NPC를 만남, NPC 간 대화 참고).
	WanderRadiusByActivity.Add(TEXT("Roam"), 1200.f);
	WanderRadiusByActivity.Add(TEXT("Patrol"), 1500.f);
}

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

	// 이 컨트롤러가 생기기 전에 일정이 계산됐을 수 있음.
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
		World->GetTimerManager().ClearTimer(WanderTimer);
	}

	Super::OnUnPossess();
}

void ANPCAIController::SetScheduleTarget(const FVector& Location, FName Activity)
{
	// 목적지가 같으면 새 경로를 요청하지 않고 지금 경로를 유지함.
	const bool bSameTarget = bHasScheduleTarget && ScheduleLocation.Equals(Location, 1.f);

	ScheduleLocation = Location;
	ScheduleActivity = Activity;
	bHasScheduleTarget = true;

	// 새 일정 항목은 이전 항목 주변의 배회를 중단함.
	if (!bSameTarget)
	{
		GetWorld()->GetTimerManager().ClearTimer(WanderTimer);
		bWanderMove = false;
	}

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
		GetWorld()->GetTimerManager().ClearTimer(WanderTimer);
		bWanderMove = false;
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

	bWanderMove = false;

	// 이미 도착해 있으면 (예: 대화 후) 정확한 지점까지 가지 않고 주변을 배회함.
	if (FVector::Dist2D(GetPawn()->GetActorLocation(), ScheduleLocation) <= GetWanderRadius() + AcceptanceRadius
		&& GetWanderRadius() > 0.f)
	{
		StartWanderPause();
		return;
	}

	FVector Goal;
	if (!FindMoveGoal(Goal))
	{
		ScheduleRetry();
		return;
	}

	// 목표는 이미 내비메시 위에 있으므로 다시 투영하지 않음.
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

	// 일반적인 경우: 목적지 주변에 이미 내비메시가 있음.
	FNavLocation Projected;
	if (Nav->ProjectPointToNavigation(ScheduleLocation, Projected, FVector(200.f, 200.f, 500.f)))
	{
		OutGoal = Projected.Location;
		return true;
	}

	// 내비메시는 내비게이션 인보커 주변에만 있음. 아직 목적지 근처에 아무도 없으면
	// 우리가 만든 영역 안에서 그쪽으로 한 걸음 걸어감. 그러면 내비메시가 따라옴.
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

	// 배회 이동 종료 (도착 여부와 무관): 잠시 서 있다가 다음 지점을 고름.
	if (bWanderMove)
	{
		bWanderMove = false;
		StartWanderPause();
		return;
	}

	// 막힘 / 경로 이탈 / 잘못된 요청: 기다렸다가 다시 시도. Aborted는 의도적으로 멈추거나 목표를 바꾼 것.
	if (Result.Code != EPathFollowingResult::Success && Result.Code != EPathFollowingResult::Aborted)
	{
		ScheduleRetry();
		return;
	}

	// 내비메시는 인보커 주변에만 있으므로, 먼 목표는 생성된 영역의 가장자리에서 끝나는 부분 경로가 됨.
	// 거기 도착하면 "성공"이지만 목적지는 아님: 새 위치 주변 타일이 만들어지면
	// 이어서 감.
	if (Result.Code == EPathFollowingResult::Success && GetPawn()
		&& FVector::Dist2D(GetPawn()->GetActorLocation(), ScheduleLocation) > AcceptanceRadius * 2.f)
	{
		ScheduleRetry(PartialPathContinueDelay);
		return;
	}

	// 일정 목적지에 도착함.
	if (Result.Code == EPathFollowingResult::Success)
	{
		StartWanderPause();
	}
}

float ANPCAIController::GetWanderRadius() const
{
	const float* Radius = WanderRadiusByActivity.Find(ScheduleActivity);
	return Radius ? FMath::Max(0.f, *Radius) : 0.f;
}

void ANPCAIController::StartWanderPause()
{
	if (GetWanderRadius() <= 0.f || bPausedForConversation)
	{
		return;
	}

	const float Delay = FMath::FRandRange(WanderPauseRange.X, FMath::Max(WanderPauseRange.X, WanderPauseRange.Y));
	GetWorld()->GetTimerManager().SetTimer(WanderTimer, this, &ANPCAIController::WanderStep, Delay, false);
}

void ANPCAIController::WanderStep()
{
	const float Radius = GetWanderRadius();
	if (!bHasScheduleTarget || bPausedForConversation || !GetPawn() || Radius <= 0.f)
	{
		return;
	}

	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Spot;
	if (!Nav || !Nav->GetRandomReachablePointInRadius(ScheduleLocation, Radius, Spot))
	{
		StartWanderPause();
		return;
	}

	bWanderMove = true;
	if (MoveToLocation(Spot.Location, AcceptanceRadius, true, true, false) == EPathFollowingRequestResult::Failed)
	{
		bWanderMove = false;
		StartWanderPause();
	}
}

void ANPCAIController::ScheduleRetry(float Delay)
{
	GetWorld()->GetTimerManager().SetTimer(RetryTimer, this, &ANPCAIController::MoveToScheduleTarget,
		Delay >= 0.f ? Delay : RetryDelay, false);
}
