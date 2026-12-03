#include "Interaction/TravelDoor.h"
#include "Components/ArrowComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Emberlune.h"
#include "Engine/World.h"
#include "Audio/EmberSoundSubsystem.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

#define LOCTEXT_NAMESPACE "EmberTravelDoor"

ATravelDoor::ATravelDoor()
{
	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	DoorMesh->SetupAttachment(RootComponent);

	ArrivalPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ArrivalPoint"));
	ArrivalPoint->SetupAttachment(RootComponent);
	ArrivalPoint->SetRelativeLocation(FVector(200.f, 0.f, 100.f));

#if WITH_EDITORONLY_DATA
	if (UArrowComponent* Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("ArrivalArrow")))
	{
		Arrow->SetupAttachment(ArrivalPoint);
		Arrow->ArrowColor = FColor::Cyan;
	}
#endif

	InteractionPrompt = LOCTEXT("EnterPrompt", "Enter");
}

FTransform ATravelDoor::GetArrivalTransform() const
{
	return ArrivalPoint->GetComponentTransform();
}

ATravelDoor* ATravelDoor::Find(const UObject* WorldContextObject, FName InDoorId)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || InDoorId.IsNone())
	{
		return nullptr;
	}

	for (TActorIterator<ATravelDoor> It(World); It; ++It)
	{
		if (It->DoorId == InDoorId)
		{
			return *It;
		}
	}
	return nullptr;
}

bool ATravelDoor::CanInteract(AActor* Interactor, FText& OutReason) const
{
	if (TravellingController.IsValid())
	{
		return false;
	}
	return Super::CanInteract(Interactor, OutReason);
}

void ATravelDoor::DoInteract(AActor* Interactor)
{
	const APawn* Pawn = Cast<APawn>(Interactor);
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	ATravelDoor* Destination = Find(this, DestinationDoorId);
	if (!PC || !Destination)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Travel] %s: no loaded door with id '%s'."), *GetName(), *DestinationDoorId.ToString());
		return;
	}

	TravellingController = PC;
	TravelDestination = Destination;
	TravelStart = Pawn->GetActorLocation();
	PlaySoundHere(EmberSounds::DoorOpen);

	// 이동하는 동안 조작을 막고 화면을 어둡게 함.
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	if (PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeSeconds, FLinearColor::Black, true, true);
	}
	GetWorldTimerManager().SetTimer(TravelTimer, this, &ATravelDoor::Teleport, FMath::Max(FadeSeconds, 0.01f), false);
}

void ATravelDoor::Teleport()
{
	APlayerController* PC = TravellingController.Get();
	const ATravelDoor* Destination = TravelDestination.Get();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	// 화면이 어두워지는 사이에 저장을 불러와 플레이어가 다른 곳으로 복원됐으면 옮기지 않음.
	if (!Pawn || !Destination || FVector::Dist(Pawn->GetActorLocation(), TravelStart) > 1000.f)
	{
		FinishTravel();
		return;
	}

	const FTransform Arrival = Destination->GetArrivalTransform();
	Pawn->TeleportTo(Arrival.GetLocation(), FRotator(0.f, Arrival.Rotator().Yaw, 0.f));
	PC->SetControlRotation(FRotator(0.f, Arrival.Rotator().Yaw, 0.f));

	// 도착한 곳 주변 셀이 다 로드될 때까지 어두운 화면을 유지함.
	StreamingWaitStart = FPlatformTime::Seconds();
	GetWorldTimerManager().SetTimer(TravelTimer, this, &ATravelDoor::PollArrivalStreaming, 0.1f, true, 0.1f);
}

void ATravelDoor::PollArrivalStreaming()
{
	// 엔진 API에서 IsAllStreamingCompleted()는 const가 아님.
	UWorldPartitionSubsystem* WorldPartition = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
	const bool bStreamed = !WorldPartition || WorldPartition->IsAllStreamingCompleted();
	if (bStreamed || FPlatformTime::Seconds() - StreamingWaitStart > MaxStreamingWaitSeconds)
	{
		FinishTravel();
	}
}

void ATravelDoor::FinishTravel()
{
	GetWorldTimerManager().ClearTimer(TravelTimer);

	if (const ATravelDoor* Destination = TravelDestination.Get())
	{
		Destination->PlaySoundHere(EmberSounds::DoorClose);
	}

	if (APlayerController* PC = TravellingController.Get())
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, FadeSeconds, FLinearColor::Black, true, false);
		}
	}

	TravellingController.Reset();
	TravelDestination.Reset();
}

#undef LOCTEXT_NAMESPACE
