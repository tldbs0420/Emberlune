// Emberlune - Gameplay layer. Base class of world objects the player can use (Template Method):
// Interact() fixes the order "check -> DoInteract -> record state -> publish event"; subclasses only implement DoInteract().

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Core/EmberTypes.h"
#include "Interaction/Interactable.h"
#include "InteractableActor.generated.h"

class UPersistentStateComponent;
class USceneComponent;
class UStaticMeshComponent;

UCLASS(Abstract)
class AInteractableActor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AInteractableActor();

	//~ IInteractable
	virtual bool CanInteract(AActor* Interactor, FText& OutReason) const override;
	virtual void Interact(AActor* Interactor) override final;
	virtual FText GetPrompt() const override;

	/** Activation coming from another object (e.g. a button opening a door). Does nothing by default. */
	virtual void ReceiveActivation(AActor* Source) {}

	bool IsActivated() const { return bIsActivated; }

protected:
	virtual void PostInitializeComponents() override;

	/** The actual effect of the interaction. */
	virtual void DoInteract(AActor* Interactor) PURE_VIRTUAL(AInteractableActor::DoInteract, );

	/** State kept across region reloads and saves. Extend in subclasses that have more than bIsActivated. */
	virtual FObjectStateRecord CaptureState() const;
	virtual void ApplyState(const FObjectStateRecord& Record);

	/** Records the current state in the world state. */
	void CommitState();

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UPersistentStateComponent> StateComponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	bool bIsActivated = false;

	/** A one-shot object can be used only once; later attempts are refused. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	bool bOneShot = false;

	/** Event published after a successful interaction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FGameplayTag EventTag;

	/** TargetId of that event; quest objectives match on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FName TargetId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FText InteractionPrompt;

	/** Optional condition (see EmberConditions.h), e.g. "QuestActive:Q_Cave". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FString RequiredCondition;

	/** Shown when RequiredCondition fails. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FText ConditionFailedText;

private:
	void PublishEvent(AActor* Interactor);
};

/** A door that swings open and closed. Its open state persists. */
UCLASS()
class ADoorActor : public AInteractableActor
{
	GENERATED_BODY()

public:
	ADoorActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void ReceiveActivation(AActor* Source) override;

protected:
	virtual void DoInteract(AActor* Interactor) override;
	virtual FObjectStateRecord CaptureState() const override;
	virtual void ApplyState(const FObjectStateRecord& Record) override;

private:
	void SetOpen(bool bInOpen, bool bInstant);

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UStaticMeshComponent> DoorMesh;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Door")
	float OpenAngle = 90.f;

	/** Degrees per second. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Door")
	float OpenSpeed = 180.f;

	bool bOpen = false;
	float CurrentAngle = 0.f;
};

/** A button/lever that activates other objects. */
UCLASS()
class AButtonActor : public AInteractableActor
{
	GENERATED_BODY()

public:
	AButtonActor();

protected:
	virtual void DoInteract(AActor* Interactor) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UStaticMeshComponent> ButtonMesh;

	/** Objects that receive ReceiveActivation() when the button is used. */
	UPROPERTY(EditInstanceOnly, Category = "Emberlune|Button")
	TArray<TObjectPtr<AActor>> LinkedTargets;
};
