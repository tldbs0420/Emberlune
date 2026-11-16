// Emberlune - interaction contract shared by doors, buttons and NPCs (Polymorphism, ISP).
// UInteractionComponent only knows this interface, never the concrete type.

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
	/** Returns false and fills OutReason when the interaction is not possible right now. */
	virtual bool CanInteract(AActor* Interactor, FText& OutReason) const = 0;

	virtual void Interact(AActor* Interactor) = 0;

	/** Text shown to the player while this object is focused. */
	virtual FText GetPrompt() const = 0;
};
