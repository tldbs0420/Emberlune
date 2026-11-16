#include "World/LocationMarker.h"
#include "Components/SphereComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Core/EmberGameplayTags.h"
#include "Core/GameEventSubsystem.h"

ALocationMarker::ALocationMarker()
{
	PrimaryActorTick.bCanEverTick = false;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->InitSphereRadius(200.f);
	Trigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetCanEverAffectNavigation(false);
	RootComponent = Trigger;
}

void ALocationMarker::BeginPlay()
{
	Super::BeginPlay();

	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ALocationMarker::HandleBeginOverlap);
}

void ALocationMarker::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!bNotifyPlayerArrival || LocationId.IsNone())
	{
		return;
	}

	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return;
	}

	if (const UGameInstance* GameInstance = GetWorld()->GetGameInstance())
	{
		if (UGameEventSubsystem* Events = GameInstance->GetSubsystem<UGameEventSubsystem>())
		{
			Events->Publish(FGameEvent(EmberTags::Event_Location_Reached, LocationId, OtherActor));
		}
	}
}

ALocationMarker* ALocationMarker::Find(const UObject* WorldContextObject, FName InLocationId)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || InLocationId.IsNone())
	{
		return nullptr;
	}

	for (TActorIterator<ALocationMarker> It(World); It; ++It)
	{
		if (It->LocationId == InLocationId)
		{
			return *It;
		}
	}
	return nullptr;
}
