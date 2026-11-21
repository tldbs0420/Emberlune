// Emberlune - 문, 버튼, NPC가 공유하는 상호작용 계약 (Polymorphism, ISP).
// UInteractionComponent는 이 인터페이스만 알고 구체 타입은 모름.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Interactable.generated.h"

class AActor;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UInteractable : public UInterface
{
	GENERATED_BODY()
};

class IInteractable
{
	GENERATED_BODY()

public:
	/** 지금 상호작용할 수 없으면 false를 반환하고 OutReason을 채움.
	 *  OutReason을 비운 채 false를 반환하면 프롬프트 자체를 숨김. */
	virtual bool CanInteract(AActor* Interactor, FText& OutReason) const = 0;

	virtual void Interact(AActor* Interactor) = 0;

	/** 이 오브젝트에 포커스가 있을 때 플레이어에게 보여 줄 행동. 예: "Talk", "Open". */
	virtual FText GetPrompt() const = 0;

	/** 행동 아래에 표시할 오브젝트 이름. 예: NPC 이름. 비우면 그 줄을 숨김. */
	virtual FText GetInteractionName() const { return FText::GetEmpty(); }
};
