// Emberlune - Service 계층. Blackboard "Control" / Observer: 게임 이벤트를 구독자에게 전달해
// 발행자(문, 버튼, 대화)가 누가 반응하는지(퀘스트, UI) 모르게 함.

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

	/** 개수 (예: 얻은 아이템 수). 대부분의 이벤트는 1. */
	UPROPERTY(BlueprintReadWrite, Category = "Emberlune|Event")
	int32 Count = 1;

	/** 블루프린트에 노출하지 않음: 약한 포인터는 블루프린트 타입이 아님. */
	UPROPERTY()
	TWeakObjectPtr<AActor> Instigator;

	FGameEvent() = default;

	FGameEvent(const FGameplayTag& InTag, FName InTargetId, AActor* InInstigator, int32 InCount = 1)
		: EventTag(InTag)
		, TargetId(InTargetId)
		, Count(InCount)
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
	/** 이벤트를 그 태그와 모든 상위 태그의 구독자에게 전달함. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Event")
	void Publish(const FGameEvent& Event);

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Event")
	void Subscribe(FGameplayTag Tag, const FGameEventListener& Delegate);

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Event")
	void Unsubscribe(FGameplayTag Tag, const FGameEventListener& Delegate);

private:
	/** 이벤트 태그별 구독자. 동적 델리게이트는 약한 참조라 죽은 구독자는 건너뜀. */
	TMap<FGameplayTag, FOnGameEvent> Listeners;
};
