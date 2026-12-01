// Emberlune - Gameplay 계층. NPC 이동 BT Task들의 공통 부분 (Blackboard 스타일의 Knowledge Source).
// 이동 요청을 보내고, 경로 추종이 끝났다는 AI 메시지(MoveFinished)를 기다렸다가 OnMoveFinished로 넘김.
// 상태는 노드 메모리에 두므로 노드 인스턴스 하나를 여러 NPC가 같이 씀.

#pragma once

#include "CoreMinimal.h"
#include "AITypes.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_NPCMoveBase.generated.h"

class AAIController;
class ANPCAIController;
struct FBlackboardKeySelector;

struct FBTNPCMoveMemory
{
	/** 지금 기다리는 이동 요청. */
	FAIRequestID MoveRequestID;

	/** 0보다 크면 이 초만큼 기다린 뒤 다음 구간을 요청함 (TickTask에서 줄어듦). */
	float ContinueDelay = 0.f;

	/** 현재 구간의 목표가 그 구간의 목적지 자체임 (내비메시가 없어 끊어 가는 중간 지점이 아님). */
	bool bGoalIsTarget = false;

	/** 길을 따라 들르는 지점 (URoadNetworkSubsystem). 다 들르면 최종 목적지로 감. */
	TArray<FVector> Route;
	int32 RouteIndex = 0;
};

UCLASS(Abstract)
class UBTTask_NPCMoveBase : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_NPCMoveBase();

	virtual uint16 GetInstanceMemorySize() const override { return sizeof(FBTNPCMoveMemory); }
	virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;
	virtual void CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const override;

	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void OnMessage(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, FName Message, int32 RequestID, bool bSuccess) override;

protected:
	/** 목표가 이미 내비메시 위에 있다고 보고 이동을 요청함.
	 *  InProgress(메시지 대기) / Succeeded(이미 도착) / Failed 중 하나를 돌려줌. */
	EBTNodeResult::Type RequestMove(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory, const FVector& Goal) const;

	/** 요청한 이동이 끝남. 태스크가 아직 실행 중일 때만 불림. */
	virtual void OnMoveFinished(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory, bool bSuccess) {}

	static ANPCAIController* GetNPCController(const UBehaviorTreeComponent& OwnerComp);
	static void ResolveKey(FBlackboardKeySelector& Key, const UBehaviorTree& Asset);

	/** 목표 지점에서 이 거리(cm) 안이면 이동 완료. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI", meta = (ClampMin = "0"))
	float AcceptanceRadius = 80.f;
};
