#include "Interaction/InteractionComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	GetWorld()->GetTimerManager().SetTimer(UpdateTimer, this, &UInteractionComponent::UpdateFocus, UpdateInterval, true);
}

void UInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimer);
	}

	Super::EndPlay(EndPlayReason);
}

AActor* UInteractionComponent::GetFocusedActor() const
{
	return Cast<AActor>(FocusedTarget.GetObject());
}

void UInteractionComponent::UpdateFocus()
{
	AActor* OwnerActor = GetOwner();
	UWorld* World = GetWorld();
	if (!OwnerActor || !World)
	{
		return;
	}

	const FVector Origin = OwnerActor->GetActorLocation();

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EmberInteractionFocus), false, OwnerActor);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects),
		FCollisionShape::MakeSphere(TraceRadius), Params);

	// Nearest actor that implements the contract.
	AActor* BestActor = nullptr;
	double BestDistSq = FMath::Square(static_cast<double>(MaxDistance));
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		if (!Candidate || Candidate == BestActor || !Candidate->Implements<UInteractable>())
		{
			continue;
		}

		const double DistSq = FVector::DistSquared(Origin, Candidate->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			BestActor = Candidate;
		}
	}

	FText Prompt;
	bool bCanInteract = false;
	if (BestActor)
	{
		if (const IInteractable* Interactable = Cast<IInteractable>(BestActor))
		{
			FText Reason;
			bCanInteract = Interactable->CanInteract(OwnerActor, Reason);
			// When it cannot be used the reason is shown in place of the prompt.
			Prompt = bCanInteract ? Interactable->GetPrompt() : Reason;
		}
	}

	const FString PromptString = Prompt.ToString();
	if (BestActor == GetFocusedActor() && PromptString == LastPrompt && bCanInteract == bLastCanInteract)
	{
		return;
	}

	FocusedTarget = TScriptInterface<IInteractable>(BestActor);
	LastPrompt = PromptString;
	bLastCanInteract = bCanInteract;

	OnFocusChanged.Broadcast(BestActor, Prompt, bCanInteract);
}

bool UInteractionComponent::TryInteract()
{
	// Use what is in range right now, not what was focused a moment ago.
	UpdateFocus();

	AActor* Target = GetFocusedActor();
	IInteractable* Interactable = Cast<IInteractable>(Target);
	if (!IsValid(Target) || !Interactable)
	{
		return false;
	}

	FText Reason;
	if (!Interactable->CanInteract(GetOwner(), Reason))
	{
		OnInteractFailed.Broadcast(Reason);
		return false;
	}

	Interactable->Interact(GetOwner());

	// The prompt may have changed (door open/closed, one-shot used).
	UpdateFocus();
	return true;
}
