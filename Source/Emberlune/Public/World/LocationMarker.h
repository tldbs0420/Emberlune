// Emberlune - Gameplay layer. A named place in the world.
//  - NPC schedules walk to it (FNPCScheduleRow::LocationTag).
//  - When the player enters it, Event.Location.Reached is published (visit objectives).
// Turn "Is Spatially Loaded" off on markers that NPCs travel to from far away.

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

	/** Finds a loaded marker by id. Returns nullptr when there is none. */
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

	/** Publish Event.Location.Reached when the player walks in. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Location")
	bool bNotifyPlayerArrival = true;
};
