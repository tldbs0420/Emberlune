// Emberlune - Gameplay 계층. NPC 블랙보드(BB_NPC) 위에서 NPC 비헤이비어 트리(BT_NPC = Control)를 실행함.
// 지식 소스(일정 컴포넌트, 대화 서브시스템)가 아래 키를 쓰며, 서로 직접 호출하지 않음.
//
// BB_NPC 키:  TargetLocation (Vector), ActivityTag (Name), bInConversation (Bool), RetryDelay (Float)
//
// 비헤이비어 트리 에셋이 지정되지 않으면 컨트롤러가 일정 목적지로 바로 이동하므로
// BT_NPC가 없어도 NPC는 일정을 따름.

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
	ANPCAIController();

	/** 현재 일정 항목의 목적지와 활동. */
	void SetScheduleTarget(const FVector& Location, FName Activity);

	/** 대화/NPC 간 대화 중에는 이동을 멈추고, 끝나면 일정을 이어감. */
	void PauseForConversation(bool bPause);

	/** Target을 바라봄. 멈추려면 nullptr 전달. */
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

	/** 내비메시 위의 목적지. 그 영역에 아직 내비메시가 없으면 그쪽으로 한 걸음. */
	bool FindMoveGoal(FVector& OutGoal) const;

	/** Delay초 뒤 MoveToScheduleTarget 호출 (음수면 RetryDelay). */
	void ScheduleRetry(float Delay = -1.f);

	/** 현재 자리에서 무작위 시간만큼 기다린 뒤 일정 목적지 주변의 무작위 지점으로 걸어감. */
	void StartWanderPause();
	void WanderStep();
	float GetWanderRadius() const;

	/** BT_NPC. 블랙보드 에셋에 위에 나열한 키가 있어야 함. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeAsset;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	float AcceptanceRadius = 80.f;

	/** 경로를 찾지 못했을 때 다시 시도하기 전까지 기다리는 초. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	float RetryDelay = 3.f;

	/** 아직 내비메시가 없는 목적지로 한 번에 가는 거리 (cm. 인보커 반경보다 작게). */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	float WaypointStepDistance = 4000.f;

	/** 부분 경로 끝에서 잠시 멈춰 앞쪽 내비메시가 생성되게 함 (인보커). */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	float PartialPathContinueDelay = 0.5f;

	/** 도착한 뒤 NPC는 ActivityTag별 이 반경(cm) 안에서 일정 목적지 주변을 배회함.
	 *  목록에 없거나 0인 활동(예: Sleep)은 제자리에 있음. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	TMap<FName, float> WanderRadiusByActivity;

	/** 두 번의 배회 사이에 서 있는 초. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	FVector2D WanderPauseRange = FVector2D(4.f, 10.f);

	FVector ScheduleLocation = FVector::ZeroVector;
	FName ScheduleActivity;
	bool bHasScheduleTarget = false;
	bool bPausedForConversation = false;

	FTimerHandle RetryTimer;
	FTimerHandle WanderTimer;

	/** 현재 이동이 일정 목적지로 가는 길이 아니라 배회임. */
	bool bWanderMove = false;
};
