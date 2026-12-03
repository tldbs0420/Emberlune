// Emberlune - Gameplay 계층. 다른 장소로 이어지는 문 (예: 숲 속 사원 입구 <-> 지하 사원 내부).
// 상호작용하면 화면이 어두워지고, DestinationDoorId 문의 ArrivalPoint로 플레이어가 옮겨진 뒤 다시 밝아짐.
// 같은 월드 안에서 옮기므로 시간, NPC 일정, 퀘스트, 저장은 그대로 이어짐.
// 사원 내부는 별도 레벨(Level Instance)로 입구 바로 아래 지하에 두어, 양쪽 문이 함께 스트리밍되게 함.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Interaction/InteractableActor.h"
#include "TravelDoor.generated.h"

class APlayerController;

UCLASS()
class ATravelDoor : public AInteractableActor
{
	GENERATED_BODY()

public:
	ATravelDoor();

	FName GetDoorId() const { return DoorId; }
	FName GetDestinationDoorId() const { return DestinationDoorId; }

	/** 이 문으로 들어온 플레이어가 서는 곳. */
	FTransform GetArrivalTransform() const;

	/** id로 로드된 문을 찾음. 없으면 nullptr. */
	static ATravelDoor* Find(const UObject* WorldContextObject, FName InDoorId);

	virtual bool CanInteract(AActor* Interactor, FText& OutReason) const override;

protected:
	virtual void DoInteract(AActor* Interactor) override;

private:
	void Teleport();
	void PollArrivalStreaming();
	void FinishTravel();

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UStaticMeshComponent> DoorMesh;

	/** 다른 문에서 이 문으로 올 때 도착하는 위치와 방향 (화살표 방향을 바라봄). */
	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<USceneComponent> ArrivalPoint;

	/** 이 문의 id. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Travel")
	FName DoorId;

	/** 들어가면 도착하는 문의 DoorId. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Travel")
	FName DestinationDoorId;

	/** 화면이 어두워지고 밝아지는 데 걸리는 초. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Travel", meta = (ClampMin = "0"))
	float FadeSeconds = 0.6f;

	/** 도착한 곳 주변이 스트리밍되길 기다리는 최대 초. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Travel", meta = (ClampMin = "0"))
	float MaxStreamingWaitSeconds = 5.f;

	TWeakObjectPtr<APlayerController> TravellingController;
	TWeakObjectPtr<ATravelDoor> TravelDestination;
	FVector TravelStart = FVector::ZeroVector;
	FTimerHandle TravelTimer;
	double StreamingWaitStart = 0.0;
};
