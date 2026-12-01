// Emberlune - Gameplay 계층. BT_NPC의 "일정 목적지로 이동" Task (Knowledge Source).
// BB_NPC의 TargetLocation까지 걸어감.
//  - 먼 목적지는 먼저 마을 길(URoadNetworkSubsystem의 도로 노드)을 따라가고, 마지막 노드에서 목적지로 감.
//    NPC마다 길 안에서 좌우로 조금씩 비켜 걸어서 한 줄로 서지 않음.
//  - 내비메시는 내비게이션 인보커 주변에만 생기므로, 구간 끝 주변에 아직 내비메시가 없으면
//    WaypointStepDistance씩 끊어서 가고, 부분 경로 끝에서는 잠시 멈춰 앞쪽 타일이 만들어지게 한 뒤 이어서 감.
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
	/** 다음 구간(길 위 지점 또는 최종 목적지)으로 이동을 요청함. */
	EBTNodeResult::Type StartLeg(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory) const;

	/** 길 위 다음 지점으로 넘어가서 바로 이동을 요청함. 태스크가 끝나면 FinishLatentTask까지 함. */
	void AdvanceRoute(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory) const;

	/** 내비메시 위의 목표. Dest 주변에 아직 내비메시가 없으면 그쪽으로 한 걸음. */
	bool FindMoveGoal(const UBehaviorTreeComponent& OwnerComp, const FVector& Dest, FVector& OutGoal, bool& bOutGoalIsDest) const;

	bool GetTarget(const UBehaviorTreeComponent& OwnerComp, FVector& OutTarget) const;
	float DistToPawn2D(const UBehaviorTreeComponent& OwnerComp, const FVector& Location) const;

	/** 일정 목적지 (BB_NPC.TargetLocation). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI")
	FBlackboardKeySelector TargetLocationKey;

	/** 목적지에서 이 거리(cm) 안이면 도착. Is Far From Schedule Target의 ArriveTolerance보다 작아야 함. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI", meta = (ClampMin = "0"))
	float ArriveDistance = 250.f;

	/** 먼 목적지는 마을 길을 따라감 (도로 노드가 있을 때). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI|Road")
	bool bFollowRoads = true;

	/** 이보다 가까운 목적지는 길을 따르지 않고 바로 감 (cm). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI|Road", meta = (ClampMin = "0"))
	float MinRoadDistance = 1500.f;

	/** 길 위 지점에 이만큼(cm) 다가가면 멈추지 않고 다음 지점으로 방향을 틂. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI|Road", meta = (ClampMin = "0"))
	float RoadPointSwitchDistance = 250.f;

	/** 길 반폭 중 NPC가 좌우로 비켜 걷는 비율 (0 = 모두 가운데, 1 = 길 끝까지). 이동마다 무작위. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI|Road", meta = (ClampMin = "0", ClampMax = "1"))
	float RoadLateralSpread = 0.8f;

	/** 아직 내비메시가 없는 지점으로 한 번에 가는 거리 (cm. 인보커 반경보다 작게). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI", meta = (ClampMin = "100"))
	float WaypointStepDistance = 4000.f;

	/** 부분 경로 끝에서 잠시 멈춰 앞쪽 내비메시가 생성되게 함 (인보커). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI", meta = (ClampMin = "0"))
	float PartialPathContinueDelay = 0.5f;
};
