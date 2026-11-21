// Emberlune - Gameplay 계층. 월드의 이름 붙은 장소.
//  - NPC 일정이 여기로 걸어감 (FNPCScheduleRow::LocationTag).
//  - 플레이어가 들어오면 Event.Location.Reached를 발행함 (방문 목표).
// NPC가 멀리서 찾아가는 마커는 "Is Spatially Loaded"를 끌 것.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LocationMarker.generated.h"

class USphereComponent;

UCLASS()
class ALocationMarker : public AActor
{
	GENERATED_BODY()

public:
	ALocationMarker();

	FName GetLocationId() const { return LocationId; }

	/** id로 로드된 마커를 찾음. 없으면 nullptr을 반환함. */
	static ALocationMarker* Find(const UObject* WorldContextObject, FName InLocationId);

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(EditInstanceOnly, Category = "Emberlune|Location")
	FName LocationId;

	/** 플레이어가 들어오면 Event.Location.Reached를 발행함. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Location")
	bool bNotifyPlayerArrival = true;
};
