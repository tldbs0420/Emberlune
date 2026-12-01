#include "NPC/AI/BTDecorator_IsFarFromTarget.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Name.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "GameFramework/Pawn.h"
#include "NPC/NPCAIController.h"

UBTDecorator_IsFarFromTarget::UBTDecorator_IsFarFromTarget()
{
	NodeName = TEXT("Is Far From Schedule Target");
	INIT_DECORATOR_NODE_NOTIFY_FLAGS();

	// 새 목적지가 오면 낮은 우선순위(배회)를 끊고, 진행 중인 이동도 새 목적지로 다시 시작함.
	FlowAbortMode = EBTFlowAbortMode::Both;

	BlackboardKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_IsFarFromTarget, BlackboardKey));
	BlackboardKey.SelectedKeyName = ANPCAIController::Key_TargetLocation;
	ActivityTagKey.AddNameFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_IsFarFromTarget, ActivityTagKey));
	ActivityTagKey.SelectedKeyName = ANPCAIController::Key_ActivityTag;
}

void UBTDecorator_IsFarFromTarget::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		ActivityTagKey.ResolveSelectedKey(*BBAsset);
	}
}

FString UBTDecorator_IsFarFromTarget::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s: %s outside %s radius + %.0f cm"), *Super::GetStaticDescription(),
		*BlackboardKey.SelectedKeyName.ToString(), *ActivityTagKey.SelectedKeyName.ToString(), ArriveTolerance);
}

bool UBTDecorator_IsFarFromTarget::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	const ANPCAIController* AI = Cast<ANPCAIController>(OwnerComp.GetAIOwner());
	const APawn* Pawn = AI ? AI->GetPawn() : nullptr;
	if (!BB || !Pawn || !BB->IsVectorValueSet(BlackboardKey.GetSelectedKeyID()))
	{
		return false;
	}

	const FVector Target = BB->GetValue<UBlackboardKeyType_Vector>(BlackboardKey.GetSelectedKeyID());
	const FName Activity = BB->GetValue<UBlackboardKeyType_Name>(ActivityTagKey.GetSelectedKeyID());
	return FVector::Dist2D(Pawn->GetActorLocation(), Target) > AI->GetWanderRadius(Activity) + ArriveTolerance;
}

void UBTDecorator_IsFarFromTarget::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);

	// 부모는 BlackboardKey(TargetLocation)만 구독함. 활동이 바뀌어도 반경이 달라지므로 함께 구독.
	if (UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent())
	{
		BB->RegisterObserver(ActivityTagKey.GetSelectedKeyID(), this,
			FOnBlackboardChangeNotification::CreateUObject(this, &UBTDecorator_IsFarFromTarget::OnBlackboardKeyValueChange));
	}
}

EBlackboardNotificationResult UBTDecorator_IsFarFromTarget::OnBlackboardKeyValueChange(const UBlackboardComponent& Blackboard, FBlackboard::FKey ChangedKeyID)
{
	UBehaviorTreeComponent* BehaviorComp = Cast<UBehaviorTreeComponent>(Blackboard.GetBrainComponent());
	if (!BehaviorComp)
	{
		return EBlackboardNotificationResult::RemoveObserver;
	}

	if (ChangedKeyID == BlackboardKey.GetSelectedKeyID() || ChangedKeyID == ActivityTagKey.GetSelectedKeyID())
	{
		// 값이 바뀔 때마다(조건 결과가 그대로여도) 다시 평가: 멀면 이 가지를 (다시) 시작, 가까우면 이동 중단.
		ConditionalFlowAbort(*BehaviorComp, EBTDecoratorAbortRequest::ConditionPassing);
	}
	return EBlackboardNotificationResult::ContinueObserving;
}
