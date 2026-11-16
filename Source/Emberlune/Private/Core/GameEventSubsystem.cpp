#include "Core/GameEventSubsystem.h"
#include "Emberlune.h"
#include "GameFramework/Actor.h"

void UGameEventSubsystem::Publish(const FGameEvent& Event)
{
	if (!Event.EventTag.IsValid())
	{
		return;
	}

#if !UE_BUILD_SHIPPING
	// Development builds log every event so the Blackboard-style flow can be traced.
	UE_LOG(LogEmberlune, Log, TEXT("[GameEvent] %s Target=%s Instigator=%s"),
		*Event.EventTag.ToString(), *Event.TargetId.ToString(), *GetNameSafe(Event.Instigator.Get()));
#endif

	// GetGameplayTagParents contains the tag itself plus all of its parents.
	TArray<FGameplayTag> Tags;
	Event.EventTag.GetGameplayTagParents().GetGameplayTagArray(Tags);

	for (const FGameplayTag& Tag : Tags)
	{
		if (const FOnGameEvent* Found = Listeners.Find(Tag))
		{
			// Copy: a listener may subscribe/unsubscribe while being notified.
			FOnGameEvent Copy = *Found;
			Copy.Broadcast(Event);
		}
	}
}

void UGameEventSubsystem::Subscribe(FGameplayTag Tag, const FGameEventListener& Delegate)
{
	if (Tag.IsValid() && Delegate.IsBound())
	{
		Listeners.FindOrAdd(Tag).AddUnique(Delegate);
	}
}

void UGameEventSubsystem::Unsubscribe(FGameplayTag Tag, const FGameEventListener& Delegate)
{
	if (FOnGameEvent* Found = Listeners.Find(Tag))
	{
		Found->Remove(Delegate);
	}
}
