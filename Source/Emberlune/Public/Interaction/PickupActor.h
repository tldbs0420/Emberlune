// Emberlune - Gameplay 계층. 주울 수 있는 아이템 (AInteractableActor의 Template Method를 그대로 씀).
// 주우면 Event.Item.Grant(TargetId = ItemId)를 발행하고 사라짐. 1회용이라 주운 상태가 저장/재진입 후에도 유지됨.
// 인벤토리를 직접 부르지 않음: 아이템을 넣는 일은 이벤트를 받은 UInventorySubsystem이 함.

#pragma once

#include "CoreMinimal.h"
#include "Interaction/InteractableActor.h"
#include "PickupActor.generated.h"

class USphereComponent;
class UStaticMeshComponent;

UCLASS()
class APickupActor : public AInteractableActor
{
	GENERATED_BODY()

public:
	APickupActor();

	/** 이름 칸을 비워 두면 DT_Item의 표시 이름을 씀. */
	virtual FText GetInteractionName() const override;

protected:
	virtual void DoInteract(AActor* Interactor) override;
	virtual void ApplyState(const FObjectStateRecord& Record) override;
	virtual int32 GetEventCount() const override { return FMath::Max(1, Count); }

private:
	void UpdateVisibility();

	/** 보이기만 함. 풀 같은 메시는 충돌이 없으므로 상호작용은 InteractSphere로 찾음. */
	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UStaticMeshComponent> ItemMesh;

	/** 상호작용 대상 판정용 구. 플레이어 이동은 막지 않음. */
	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<USphereComponent> InteractSphere;

	/** 얻는 개수. 아이템 종류는 TargetId (= DT_Item의 ItemId). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Pickup", meta = (ClampMin = "1"))
	int32 Count = 1;

	/** 주울 때 낼 소리 (DT_Sound의 SoundId). 없으면 비움. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Pickup")
	FName PickupSoundId;
};
