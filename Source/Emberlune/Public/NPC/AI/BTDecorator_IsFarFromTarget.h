// Emberlune - Gameplay 계층. BT_NPC의 "목적지에서 멀다" 조건 (Control이 Task를 고르는 기준).
// NPC가 TargetLocation에서 활동 반경 + ArriveTolerance보다 멀리 있으면 통과함.
// TargetLocation / ActivityTag 값이 바뀌면(새 일정 항목) 다시 평가해서, 배회 중이던 NPC를 이동 가지로 돌리거나
// 이동 중이던 가지를 새 목적지로 다시 시작함.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Decorators/BTDecorator_BlackboardBase.h"
#include "BTDecorator_IsFarFromTarget.generated.h"

UCLASS(meta = (DisplayName = "Is Far From Schedule Target"))
class UBTDecorator_IsFarFromTarget : public UBTDecorator_BlackboardBase
{
	GENERATED_BODY()

public:
	UBTDecorator_IsFarFromTarget();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual EBlackboardNotificationResult OnBlackboardKeyValueChange(const UBlackboardComponent& Blackboard, FBlackboard::FKey ChangedKeyID) override;

private:
	/** 반경을 고르는 활동 (BB_NPC.ActivityTag). BlackboardKey는 TargetLocation. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI")
	FBlackboardKeySelector ActivityTagKey;

	/** 활동 반경 밖으로 이만큼(cm) 더 나가야 "멀다". 이동 Task의 도착 거리(AcceptanceRadius x2)보다 커야
	 *  도착 직후 다시 이동 가지로 들어가지 않음. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|AI", meta = (ClampMin = "0"))
	float ArriveTolerance = 300.f;
};
