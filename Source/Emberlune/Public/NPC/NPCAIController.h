// Emberlune - Gameplay 계층. NPC 블랙보드(BB_NPC) 위에서 NPC 비헤이비어 트리(BT_NPC = Control)를 실행함.
// Blackboard 아키텍처 스타일:
//  - Blackboard      : BB_NPC
//  - Knowledge Source: UNPCScheduleComponent(TargetLocation/ActivityTag), UDialogueSubsystem·
//                      UAmbientConversationSubsystem(bInConversation)는 이 컨트롤러를 통해 키를 씀.
//                      BT Task(NPC/AI/BTTask_*)는 키를 읽고 이동/배회/정지를 수행함.
//  - Control         : BT_NPC (키 값에 따라 대화 정지 / 일정 이동 / 활동 배회 가지를 고름)
// 지식 소스끼리는 서로 직접 호출하지 않음.
//
// BB_NPC 키:  TargetLocation (Vector), ActivityTag (Name), bInConversation (Bool), RetryDelay (Float)
// 트리 구조와 에디터 작업 순서는 Docs/NPC_BehaviorTree_Guide.md 참고.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "NPCAIController.generated.h"

class UBehaviorTree;

UCLASS()
class ANPCAIController : public AAIController
{
	GENERATED_BODY()

public:
	/** 경로 추종을 Detour Crowd로 바꿔 NPC끼리 서로 비켜 걷게 함. */
	ANPCAIController(const FObjectInitializer& ObjectInitializer);

	/** 현재 일정 항목의 목적지와 활동을 블랙보드에 씀. 값이 같으면 BT는 지금 경로를 유지함. */
	void SetScheduleTarget(const FVector& Location, FName Activity);

	/** 대화/NPC 간 대화 중이면 bInConversation을 켬 → BT가 이동을 멈추고, 끄면 일정을 이어감. */
	void PauseForConversation(bool bPause);

	/** Target을 바라봄. 멈추려면 nullptr 전달. */
	void FocusOn(AActor* Target);

	bool IsPausedForConversation() const { return bPausedForConversation; }

	/** 활동별 배회 반경(cm). 목록에 없으면 0 (제자리). BT Task/데코레이터가 씀. */
	float GetWanderRadius(FName Activity) const;

	static const FName Key_TargetLocation;
	static const FName Key_ActivityTag;
	static const FName Key_InConversation;
	static const FName Key_RetryDelay;

protected:
	virtual void OnPossess(APawn* InPawn) override;

private:
	/** BT_NPC. 블랙보드 에셋(BB_NPC)에 위에 나열한 키가 있어야 함. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeAsset;

	/** 경로를 찾지 못했을 때 다시 시도하기 전까지 기다리는 초 (BB_NPC.RetryDelay로 들어감). */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	float RetryDelay = 3.f;

	/** 도착한 뒤 NPC는 ActivityTag별 이 반경(cm) 안에서 일정 목적지 주변을 배회함.
	 *  목록에 없거나 0인 활동(예: Sleep)은 제자리에 있음. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI")
	TMap<FName, float> WanderRadiusByActivity;

	/** 다른 NPC와 간격을 벌리는 힘 (Detour Crowd 분리). 클수록 멀찍이 떨어져 걸음. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|AI", meta = (ClampMin = "0"))
	float CrowdSeparationWeight = 3.f;

	bool bPausedForConversation = false;
};
