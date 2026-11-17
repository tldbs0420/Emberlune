// Emberlune - Gameplay layer. An NPC's identity and appearance. Uses the same interaction contract as
// doors and buttons (Polymorphism) and turns the player's interaction into a dialogue request.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Interaction/Interactable.h"
#include "NPCCharacter.generated.h"

class UNPCScheduleComponent;
class UNavigationInvokerComponent;

UCLASS()
class ANPCCharacter : public ACharacter, public IInteractable
{
	GENERATED_BODY()

public:
	ANPCCharacter();

	//~ IInteractable
	virtual bool CanInteract(AActor* Interactor, FText& OutReason) const override;
	virtual void Interact(AActor* Interactor) override;
	virtual FText GetPrompt() const override;

	/** True while talking with the player. */
	void SetTalking(bool bOn) { bIsTalking = bOn; }

	UFUNCTION(BlueprintPure, Category = "Emberlune|NPC")
	bool IsTalking() const { return bIsTalking; }

	/** True while taking part in an NPC-to-NPC conversation. */
	void SetInAmbientConversation(bool bOn) { bInAmbientConversation = bOn; }

	UFUNCTION(BlueprintPure, Category = "Emberlune|NPC")
	bool IsInAmbientConversation() const { return bInAmbientConversation; }

	FName GetNPCId() const { return NPCId; }
	const FText& GetDisplayName() const { return DisplayName; }
	UNPCScheduleComponent* GetSchedule() const { return ScheduleComponent; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Key used by the schedule, dialogue, conversation and quest tables. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|NPC")
	FName NPCId;

	UPROPERTY(EditAnywhere, Category = "Emberlune|NPC")
	FText DisplayName;

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UNPCScheduleComponent> ScheduleComponent;

	/** Navmesh is generated only around invokers (Project Settings > Navigation System). */
	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UNavigationInvokerComponent> NavigationInvoker;

	bool bIsTalking = false;
	bool bInAmbientConversation = false;
};
