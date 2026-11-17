// Emberlune - Service layer. Blackboard "Control" / Observer: routes game events to subscribers
// so that publishers (door, button, dialogue) never know who reacts (quest, UI).

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameEventSubsystem.generated.h"

class AActor;

USTRUCT(BlueprintType)
struct FGameEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Emberlune|Event")
	FGameplayTag EventTag;

	UPROPERTY(BlueprintReadWrite, Category = "Emberlune|Event")
	FName TargetId;

	/** Not exposed to Blueprint: weak pointers are not a Blueprint type. */
	UPROPERTY()
	TWeakObjectPtr<AActor> Instigator;

	FGameEvent() = default;

	FGameEvent(const FGameplayTag& InTag, FName InTargetId, AActor* InInstigator)
		: EventTag(InTag)
		, TargetId(InTargetId)
		, Instigator(InInstigator)
	{
	}
};

DECLARE_DYNAMIC_DELEGATE_OneParam(FGameEventListener, const FGameEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGameEvent, const FGameEvent&, Event);

UCLASS()
class UGameEventSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Delivers the event to listeners of its tag and of every parent tag. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Event")
	void Publish(const FGameEvent& Event);

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Event")
	void Subscribe(FGameplayTag Tag, const FGameEventListener& Delegate);

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Event")
	void Unsubscribe(FGameplayTag Tag, const FGameEventListener& Delegate);

private:
	/** Listeners per event tag. Dynamic delegates hold weak references, so dead subscribers are skipped. */
	TMap<FGameplayTag, FOnGameEvent> Listeners;
};
