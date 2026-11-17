// Emberlune - Gameplay layer. Runs the NPC behaviour tree (BT_NPC = Control) on the NPC blackboard (BB_NPC).
// Knowledge sources (schedule component, conversation subsystem) write the keys below; they never call each other.
//
// BB_NPC keys:  TargetLocation (Vector), ActivityTag (Name), bInConversation (Bool), RetryDelay (Float)
//
// When no behaviour tree asset is assigned the controller falls back to moving straight to the schedule target,
// so NPCs already follow their schedule before BT_NPC exists.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "AIController.h"
#include "NPCAIController.generated.h"

class UBehaviorTree;

UCLASS()
class ANPCAIController : public AAIController
{
	GENERATED_BODY()

public:
	/** Destination and activity of the current schedule entry. */
	void SetScheduleTarget(const FVector& Location, FName Activity);

	/** Stops moving while in a dialogue/conversation and resumes the schedule afterwards. */
	void PauseForConversation(bool bPause);

	/** Looks at Target; pass nullptr to stop. */
	void FocusOn(AActor* Target);

	bool IsPausedForConversation() const { return bPausedForConversation; }

	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

	static const FName Key_TargetLocation;
	static const FName Key_ActivityTag;
	static const FName Key_InConversation;
	static const FName Key_RetryDelay;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

private:
	void MoveToScheduleTarget();

	/** Destination on the navmesh, or a step towards it when its area has no navmesh yet. */
	bool FindMoveGoal(FVector& OutGoal) const;

	/** Calls MoveToScheduleTarget after Delay seconds (RetryDelay when negative). */
	void ScheduleRetry(float Delay = -1.f);

	/** BT_NPC. Its blackboard asset must contain the keys listed above. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeAsset;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	float AcceptanceRadius = 80.f;

	/** Seconds to wait before trying again when no path is found. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	float RetryDelay = 3.f;

	/** Length of one step towards a destination that has no navmesh yet (cm; keep below the invoker radius). */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	float WaypointStepDistance = 4000.f;

	/** Pause at the end of a partial path so the navmesh ahead can be generated (invokers). */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	float PartialPathContinueDelay = 0.5f;

	FVector ScheduleLocation = FVector::ZeroVector;
	FName ScheduleActivity;
	bool bHasScheduleTarget = false;
	bool bPausedForConversation = false;

	FTimerHandle RetryTimer;
};
