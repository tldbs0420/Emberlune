#include "Player/EmberGameMode.h"
#include "Emberlune.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformTime.h"
#include "TimerManager.h"
#include "WorldPartition/WorldPartitionSubsystem.h"
#include "Core/EmberDataSettings.h"
#include "World/EmberLoadingSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Dialogue/DialogueSubsystem.h"
#include "Player/EmberCameraComponent.h"
#include "Player/EmberCharacter.h"
#include "Player/EmberPlayerController.h"
#include "Quest/QuestSubsystem.h"
#include "Save/EmberSaveGame.h"
#include "Save/SaveSubsystem.h"
#include "World/WorldStateSubsystem.h"
#include "World/WorldTimeSubsystem.h"

AEmberGameMode::AEmberGameMode()
{
	// Blueprint subclasses (BP_EmberGameMode) normally override these with Blueprint classes that have assets assigned.
	DefaultPawnClass = AEmberCharacter::StaticClass();
	PlayerControllerClass = AEmberPlayerController::StaticClass();
}

void AEmberGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (USaveSubsystem* Save = GetGameInstance()->GetSubsystem<USaveSubsystem>())
	{
		Save->RegisterParticipant(this);
	}

	// Covers the screen until the world is ready (already shown when we came from the menu).
	if (UEmberLoadingSubsystem* Loading = GetGameInstance()->GetSubsystem<UEmberLoadingSubsystem>())
	{
		Loading->ShowLoadingScreen();
	}

	GetWorldTimerManager().SetTimerForNextTick(this, &AEmberGameMode::BeginSession);
}

void AEmberGameMode::BeginSession()
{
	FString Slot;
	USaveSubsystem* Save = GetGameInstance()->GetSubsystem<USaveSubsystem>();
	if (Save && Save->ConsumeLoadOnNextWorld(Slot))
	{
		if (!LoadGame(Slot))
		{
			// Never drop the player into a fresh game silently when their save could not be read.
			UE_LOG(LogEmberlune, Warning, TEXT("[Game] Could not load slot '%s'; returning to the main menu."), *Slot);
			ReturnToMainMenu();
		}
		return;
	}

	StartNewGame();
}

void AEmberGameMode::ReturnToMainMenu()
{
	if (UEmberLoadingSubsystem* Loading = GetGameInstance()->GetSubsystem<UEmberLoadingSubsystem>())
	{
		const TSoftObjectPtr<UWorld>& MainMenu = UEmberDataSettings::Get()->MainMenuMap;
		if (!MainMenu.IsNull())
		{
			Loading->TravelTo(MainMenu);
			return;
		}
	}

	// No menu level configured: fall back to a new game so the player is never stuck.
	StartNewGame();
}

void AEmberGameMode::WaitForStreamingThenReady()
{
	SetPlayerFrozen(true);
	StreamingWaitStart = FPlatformTime::Seconds();
	GetWorldTimerManager().SetTimer(StreamingTimer, this, &AEmberGameMode::PollStreaming, 0.1f, true, 0.f);
}

void AEmberGameMode::PollStreaming()
{
	// IsAllStreamingCompleted() is not const in the engine API.
	UWorldPartitionSubsystem* WorldPartition = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
	const bool bStreamed = !WorldPartition || WorldPartition->IsAllStreamingCompleted();
	const bool bTimedOut = FPlatformTime::Seconds() - StreamingWaitStart > MaxStreamingWaitSeconds;

	if (!bStreamed && !bTimedOut)
	{
		return;
	}

	if (bTimedOut && !bStreamed)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Game] Streaming did not finish in %.0f s; continuing anyway."), MaxStreamingWaitSeconds);
	}

	GetWorldTimerManager().ClearTimer(StreamingTimer);
	SetPlayerFrozen(false);
	OnWorldReady();
}

void AEmberGameMode::SetPlayerFrozen(bool bFrozen)
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const ACharacter* PlayerCharacter = PlayerController ? Cast<ACharacter>(PlayerController->GetPawn()) : nullptr;
	if (UCharacterMovementComponent* Movement = PlayerCharacter ? PlayerCharacter->GetCharacterMovement() : nullptr)
	{
		// Without this the player could fall through ground that is not streamed in yet.
		if (bFrozen)
		{
			Movement->DisableMovement();
		}
		else
		{
			Movement->SetMovementMode(MOVE_Falling);
		}
	}
}

void AEmberGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (USaveSubsystem* Save = GameInstance->GetSubsystem<USaveSubsystem>())
		{
			Save->UnregisterParticipant(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AEmberGameMode::StartNewGame()
{
	// No double start: neither once running nor while the start is still streaming in.
	if (bWorldReady || GetWorldTimerManager().IsTimerActive(StreamingTimer))
	{
		return;
	}

	// Progress lives in GameInstance subsystems, so it has to be cleared explicitly for a new game.
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (UQuestSubsystem* Quests = GameInstance->GetSubsystem<UQuestSubsystem>())
		{
			Quests->ResetAll();
		}
		if (UDialogueSubsystem* Dialogue = GameInstance->GetSubsystem<UDialogueSubsystem>())
		{
			Dialogue->ResetAll();
		}
		if (UWorldStateSubsystem* WorldState = GameInstance->GetSubsystem<UWorldStateSubsystem>())
		{
			WorldState->ResetAll();
		}
	}

	if (UWorldTimeSubsystem* Time = GetWorld()->GetSubsystem<UWorldTimeSubsystem>())
	{
		Time->SetTime(NewGameHour, 1);
	}

	if (bUseStartLocation)
	{
		if (const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
		{
			if (APawn* PlayerPawn = PlayerController->GetPawn())
			{
				PlayerPawn->SetActorLocation(StartLocation, false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}

	WaitForStreamingThenReady();
}

bool AEmberGameMode::LoadGame(const FString& Slot)
{
	USaveSubsystem* Save = GetGameInstance()->GetSubsystem<USaveSubsystem>();
	if (!Save || !PendingLoadSlot.IsEmpty())
	{
		return false;
	}

	PendingLoadSlot = Slot;
	const bool bLoaded = Save->LoadGame(Slot);
	PendingLoadSlot.Reset();

	// A missing/damaged/incompatible file leaves everything as it was: never start from a partial state.
	// A quick load inside a running game keeps control; the first load of a session waits for streaming.
	if (bLoaded && !bWorldReady && !GetWorldTimerManager().IsTimerActive(StreamingTimer))
	{
		WaitForStreamingThenReady();
	}
	return bLoaded;
}

void AEmberGameMode::OnWorldReady()
{
	if (bWorldReady)
	{
		return;
	}

	bWorldReady = true;

	if (UEmberLoadingSubsystem* Loading = GetGameInstance()->GetSubsystem<UEmberLoadingSubsystem>())
	{
		Loading->HideLoadingScreen();
	}

	OnWorldReadyEvent.Broadcast();
}

void AEmberGameMode::WriteTo(UEmberSaveGame& Out)
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		return;
	}

	Out.PlayerTransform = PlayerPawn->GetActorTransform();
	Out.ControlRotation = PlayerController->GetControlRotation();

	if (const AEmberCharacter* EmberCharacter = Cast<AEmberCharacter>(PlayerPawn))
	{
		Out.ViewMode = EmberCharacter->GetEmberCamera()->GetCurrentModeId();
	}
}

void AEmberGameMode::ReadFrom(const UEmberSaveGame& In)
{
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		return;
	}

	PlayerPawn->SetActorTransform(In.PlayerTransform, false, nullptr, ETeleportType::TeleportPhysics);
	PlayerController->SetControlRotation(In.ControlRotation);

	if (const AEmberCharacter* EmberCharacter = Cast<AEmberCharacter>(PlayerPawn))
	{
		EmberCharacter->GetEmberCamera()->SetModeById(In.ViewMode, true);
	}
}
