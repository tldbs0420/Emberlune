// Emberlune - Gameplay 계층. BT_NPC의 "대화 중 정지" Task.
// 이동을 멈추고 대화가 끝날 때까지(BB_NPC.bInConversation이 false가 되어 데코레이터가 중단할 때까지) 머무름.
// 대화 상대를 바라보는 것은 대화 서브시스템이 ANPCAIController::FocusOn으로 정함.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_HoldForConversation.generated.h"

UCLASS(meta = (DisplayName = "Hold For Conversation"))
class UBTTask_HoldForConversation : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HoldForConversation();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};
