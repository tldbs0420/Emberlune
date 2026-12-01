// Emberlune - Gameplay 계층. BT_NPC의 "활동 반경 안에서 배회" Task (Knowledge Source).
// BB_NPC의 TargetLocation 주변, ActivityTag별 반경(ANPCAIController::WanderRadiusByActivity) 안의
// 무작위 지점으로 한 번 걸어감. 반경이 0인 활동(예: Sleep)이면 Failed → BT가 제자리 대기로 넘어감.
// 두 번의 배회 사이의 대기는 BT의 Wait 노드가 맡음.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "NPC/AI/BTTask_NPCMoveBase.h"
#include "BTTask_WanderAroundTarget.generated.h"

UCLASS(meta = (DisplayName = "Wander Around Target"))
class UBTTask_WanderAroundTarget : public UBTTask_NPCMoveBase
{
	GENERATED_BODY()

public:
	UBTTask_WanderAroundTarget();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual void OnMoveFinished(UBehaviorTreeComponent& OwnerComp, FBTNPCMoveMemory& Memory, bool bSuccess) override;

private:
	/** 배회 중심 (BB_NPC.TargetLocation). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI")
	FBlackboardKeySelector TargetLocationKey;

	/** 반경을 고르는 활동 (BB_NPC.ActivityTag). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI")
	FBlackboardKeySelector ActivityTagKey;
};
