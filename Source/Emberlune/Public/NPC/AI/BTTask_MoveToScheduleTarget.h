// Emberlune - Gameplay 계층. BT_NPC의 "일정 목적지로 이동" Task (Knowledge Source).
// BB_NPC의 TargetLocation까지 걸어감. 내비메시는 내비게이션 인보커 주변에만 생기므로
// 목적지 주변에 아직 내비메시가 없으면 WaypointStepDistance씩 끊어서 가고,
// 부분 경로 끝에 닿으면 잠시 멈춰 앞쪽 타일이 만들어지게 한 뒤 이어서 감.
// 경로를 찾지 못하거나 막히면 Failed → BT가 RetryDelay만큼 기다렸다가 다시 시도함.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "NPC/AI/BTTask_NPCMoveBase.h"
#include "BTTask_MoveToScheduleTarget.generated.h"

UCLASS(meta = (DisplayName = "Move To Schedule Target"))
class UBTTask_MoveToScheduleTarget : public UBTTask_NPCMoveBase
{
	GENERATED_BODY()

public:
	UBTTask_MoveToScheduleTarget();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual void OnMoveFinished(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory, bool bSuccess) override;

private:
	/** 다음 구간(목적지 또는 웨이포인트)으로 이동을 요청함. */
	EBTNodeResult::Type StartLeg(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory) const;

	/** 내비메시 위의 목표. 목적지 주변에 아직 내비메시가 없으면 그쪽으로 한 걸음. */
	bool FindMoveGoal(const UBehaviorTreeComponent& OwnerComp, const FVector& Target, FVector& OutGoal, bool& bOutGoalIsTarget) const;

	bool IsAtTarget(const UBehaviorTreeComponent& OwnerComp, const FVector& Target) const;

	/** 일정 목적지 (BB_NPC.TargetLocation). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI")
	FBlackboardKeySelector TargetLocationKey;

	/** 아직 내비메시가 없는 목적지로 한 번에 가는 거리 (cm. 인보커 반경보다 작게). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI", meta = (ClampMin = "100"))
	float WaypointStepDistance = 4000.f;

	/** 부분 경로 끝에서 잠시 멈춰 앞쪽 내비메시가 생성되게 함 (인보커). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI", meta = (ClampMin = "0"))
	float PartialPathContinueDelay = 0.5f;
};
