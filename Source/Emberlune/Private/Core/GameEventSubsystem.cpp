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
	// 개발 빌드에서는 모든 이벤트를 로그로 남겨 Blackboard식 흐름을 추적할 수 있게 함.
	UE_LOG(LogEmberlune, Log, TEXT("[GameEvent] %s Target=%s Instigator=%s"),
		*Event.EventTag.ToString(), *Event.TargetId.ToString(), *GetNameSafe(Event.Instigator.Get()));
#endif

	// GetGameplayTagParents에는 태그 자신과 모든 상위 태그가 들어 있음.
	TArray<FGameplayTag> Tags;
	Event.EventTag.GetGameplayTagParents().GetGameplayTagArray(Tags);

	for (const FGameplayTag& Tag : Tags)
	{
		if (const FOnGameEvent* Found = Listeners.Find(Tag))
		{
			// 복사본 사용: 알림을 받는 도중 구독/해제할 수 있음.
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
