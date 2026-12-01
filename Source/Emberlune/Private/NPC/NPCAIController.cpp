#include "NPC/NPCAIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Emberlune.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "NPC/NPCCharacter.h"
#include "NPC/NPCScheduleComponent.h"

const FName ANPCAIController::Key_TargetLocation(TEXT("TargetLocation"));
const FName ANPCAIController::Key_ActivityTag(TEXT("ActivityTag"));
const FName ANPCAIController::Key_InConversation(TEXT("bInConversation"));
const FName ANPCAIController::Key_RetryDelay(TEXT("RetryDelay"));

ANPCAIController::ANPCAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCrowdFollowingComponent>(TEXT("PathFollowingComponent")))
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

	// 같은 길을 가는 NPC들이 한 줄로 겹치지 않게 서로 비킴.
	if (UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent()))
	{
		Crowd->SetCrowdSeparation(true);
		Crowd->SetCrowdSeparationWeight(CrowdSeparationWeight);
	}

	if (!BehaviorTreeAsset || !RunBehaviorTree(BehaviorTreeAsset))
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[NPC] %s: no BehaviorTreeAsset (BT_NPC) - NPC will not move."), *GetName());
	}
	else if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->SetValueAsFloat(Key_RetryDelay, RetryDelay);
		BB->SetValueAsBool(Key_InConversation, bPausedForConversation);
	}

	// 이 컨트롤러가 생기기 전에 일정이 계산됐을 수 있음.
	if (const ANPCCharacter* NPC = Cast<ANPCCharacter>(InPawn))
	{
		NPC->GetSchedule()->ApplyCurrentSchedule();
	}
}

void ANPCAIController::SetScheduleTarget(const FVector& Location, FName Activity)
{
	// 블랙보드는 값이 바뀔 때만 관찰자(BT 데코레이터)에 알리므로, 같은 목적지면 지금 경로를 유지함.
	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->SetValueAsVector(Key_TargetLocation, Location);
		BB->SetValueAsName(Key_ActivityTag, Activity);
	}
}

void ANPCAIController::PauseForConversation(bool bPause)
{
	bPausedForConversation = bPause;

	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->SetValueAsBool(Key_InConversation, bPause);
	}

	// BT는 다음 틱에 가지를 바꾸므로, 대화가 시작되는 즉시 멈춤.
	if (bPause)
	{
		StopMovement();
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

float ANPCAIController::GetWanderRadius(FName Activity) const
{
	const float* Radius = WanderRadiusByActivity.Find(Activity);
	return Radius ? FMath::Max(0.f, *Radius) : 0.f;
}
