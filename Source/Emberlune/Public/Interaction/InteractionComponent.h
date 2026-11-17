// Emberlune - Gameplay layer. Finds the nearest IInteractable around its owner, reports the focus so the HUD
// can show a prompt, and requests the interaction. Works only through the interface (Low Coupling).

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Components/ActorComponent.h"
#include "Interaction/Interactable.h"
#include "InteractionComponent.generated.h"

/** Target is null when nothing is focused. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnInteractionFocusChanged, AActor*, Target, const FText&, Prompt, bool, bCanInteract);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractFailed, const FText&, Reason);

UCLASS(ClassGroup = (Ember), meta = (BlueprintSpawnableComponent))
class UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInteractionComponent();

	/** Re-evaluates which interactable is focused. Runs on a timer, not every frame. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Interaction")
	void UpdateFocus();

	/** Interacts with the focused target. Returns false (and broadcasts the reason) when it is not possible. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Interaction")
	bool TryInteract();

	AActor* GetFocusedActor() const;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Interaction")
	FOnInteractionFocusChanged OnFocusChanged;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Interaction")
	FOnInteractFailed OnInteractFailed;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Radius of the overlap query around the owner. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Interaction")
	float TraceRadius = 220.f;

	/** Targets farther than this are ignored. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Interaction")
	float MaxDistance = 250.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Interaction")
	float UpdateInterval = 0.1f;

	UPROPERTY(Transient)
	TScriptInterface<IInteractable> FocusedTarget;

	FString LastPrompt;
	bool bLastCanInteract = false;

	FTimerHandle UpdateTimer;
};
