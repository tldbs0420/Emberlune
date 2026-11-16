#include "Player/EmberPlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Core/EmberDataSettings.h"
#include "Dialogue/DialogueSubsystem.h"
#include "Interaction/InteractionComponent.h"
#include "Player/EmberCameraComponent.h"
#include "Player/EmberCharacter.h"
#include "Player/EmberGameMode.h"
#include "Save/SaveSubsystem.h"
#include "UI/EmberGameUserSettings.h"
#include "UI/EmberUIManagerSubsystem.h"

namespace EmberInputLock
{
	const FName Default(TEXT("Default"));
	const FName Dialogue(TEXT("Dialogue"));
	const FName UI(TEXT("UI"));
	const FName WorldNotReady(TEXT("WorldNotReady"));
}

void AEmberPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (InputMappingContext)
		{
			InputSubsystem->AddMappingContext(InputMappingContext, 0);
		}
	}

	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;

	// Dialogue locks the controls while it runs and always releases them when it ends.
	if (UDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDialogueSubsystem>())
	{
		Dialogue->OnDialogueStarted.AddDynamic(this, &AEmberPlayerController::HandleDialogueStarted);
		Dialogue->OnDialogueEnded.AddDynamic(this, &AEmberPlayerController::HandleDialogueEnded);
	}

	// The HUD (subtitles, interaction prompt) lives in the primary layout, so lay it out now
	// instead of waiting for the first screen to open.
	if (UEmberUIManagerSubsystem* UI = ULocalPlayer::GetSubsystem<UEmberUIManagerSubsystem>(GetLocalPlayer()))
	{
		UI->EnsureLayout();
	}

	// No control until the game mode says the (new or loaded) world is ready.
	if (AEmberGameMode* GameMode = GetWorld()->GetAuthGameMode<AEmberGameMode>())
	{
		if (!GameMode->IsWorldReady())
		{
			SetInputLockedFor(EmberInputLock::WorldNotReady, true);
			GameMode->OnWorldReadyEvent.AddUObject(this, &AEmberPlayerController::HandleWorldReady);
		}
	}
}

void AEmberPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (UDialogueSubsystem* Dialogue = GameInstance->GetSubsystem<UDialogueSubsystem>())
		{
			Dialogue->OnDialogueStarted.RemoveDynamic(this, &AEmberPlayerController::HandleDialogueStarted);
			Dialogue->OnDialogueEnded.RemoveDynamic(this, &AEmberPlayerController::HandleDialogueEnded);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AEmberPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		return;
	}

	// The same bindings are used whatever the movement state or view mode is.
	if (MoveAction)
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AEmberPlayerController::OnMove);
	}
	if (LookAction)
	{
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AEmberPlayerController::OnLook);
	}
	if (JumpAction)
	{
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnJumpStarted);
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &AEmberPlayerController::OnJumpCompleted);
	}
	if (SprintAction)
	{
		Input->BindAction(SprintAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnSprintStarted);
		Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AEmberPlayerController::OnSprintCompleted);
	}
	if (InteractAction)
	{
		Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnInteract);
	}
	if (ToggleViewAction)
	{
		Input->BindAction(ToggleViewAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnToggleView);
	}
	if (MenuAction)
	{
		Input->BindAction(MenuAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnMenu);
	}
	if (QuestLogAction)
	{
		Input->BindAction(QuestLogAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnQuestLog);
	}
	if (InventoryAction)
	{
		Input->BindAction(InventoryAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnInventory);
	}
	if (QuickSaveAction)
	{
		Input->BindAction(QuickSaveAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnQuickSave);
	}
	if (QuickLoadAction)
	{
		Input->BindAction(QuickLoadAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnQuickLoad);
	}
}

AEmberCharacter* AEmberPlayerController::GetEmberCharacter() const
{
	return Cast<AEmberCharacter>(GetPawn());
}

// ---------------------------------------------------------------- Input lock / mode

void AEmberPlayerController::SetInputLocked(bool bLocked)
{
	SetInputLockedFor(EmberInputLock::Default, bLocked);
}

void AEmberPlayerController::SetInputLockedFor(FName Reason, bool bLocked)
{
	if (bLocked)
	{
		LockReasons.Add(Reason);
	}
	else
	{
		LockReasons.Remove(Reason);
	}

	bInputLocked = LockReasons.Num() > 0;

	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->SetCanMove(!bInputLocked);
	}
}

void AEmberPlayerController::SetUIOpen(bool bOpen)
{
	SetInputLockedFor(EmberInputLock::UI, bOpen);

	const EEmberInputMode NewMode = bOpen ? EEmberInputMode::GameAndUI : EEmberInputMode::Game;
	if (NewMode == CurrentInputMode)
	{
		return;
	}
	CurrentInputMode = NewMode;

	if (bOpen)
	{
		// Game input stays alive so the Menu key can still go back; gameplay actions are blocked by the lock.
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		bShowMouseCursor = true;
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}
}

void AEmberPlayerController::HandleDialogueStarted(ANPCCharacter* NPC)
{
	SetInputLockedFor(EmberInputLock::Dialogue, true);
}

void AEmberPlayerController::HandleDialogueEnded(ANPCCharacter* NPC)
{
	SetInputLockedFor(EmberInputLock::Dialogue, false);
}

void AEmberPlayerController::HandleWorldReady()
{
	SetInputLockedFor(EmberInputLock::WorldNotReady, false);
}

// ---------------------------------------------------------------- Requests from the UI

void AEmberPlayerController::RequestReturnToMainMenu()
{
	if (AEmberGameMode* GameMode = GetWorld()->GetAuthGameMode<AEmberGameMode>())
	{
		GameMode->ReturnToMainMenu();
	}
}

void AEmberPlayerController::RequestContinue()
{
	if (AEmberGameMode* GameMode = GetWorld()->GetAuthGameMode<AEmberGameMode>())
	{
		GameMode->LoadGame(UEmberDataSettings::Get()->DefaultSaveSlot);
	}
}

void AEmberPlayerController::RequestSave()
{
	const AEmberGameMode* GameMode = GetWorld()->GetAuthGameMode<AEmberGameMode>();
	if (!GameMode || !GameMode->IsWorldReady())
	{
		return;
	}

	if (USaveSubsystem* Save = GetGameInstance()->GetSubsystem<USaveSubsystem>())
	{
		Save->SaveGame(UEmberDataSettings::Get()->DefaultSaveSlot);
	}
}

// ---------------------------------------------------------------- Input handlers

void AEmberPlayerController::OnMove(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->Move(Value.Get<FVector2D>());
	}
}

void AEmberPlayerController::OnLook(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		float Sensitivity = 1.f;
		if (const UEmberGameUserSettings* Settings = UEmberGameUserSettings::Get())
		{
			Sensitivity = Settings->GetMouseSensitivity();
		}
		EmberCharacter->Look(Value.Get<FVector2D>() * Sensitivity);
	}
}

void AEmberPlayerController::OnJumpStarted(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->TryJump();
	}
}

void AEmberPlayerController::OnJumpCompleted(const FInputActionValue& Value)
{
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->StopJump();
	}
}

void AEmberPlayerController::OnSprintStarted(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->SetSprint(true);
	}
}

void AEmberPlayerController::OnSprintCompleted(const FInputActionValue& Value)
{
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->SetSprint(false);
	}
}

void AEmberPlayerController::OnInteract(const FInputActionValue& Value)
{
	// During a dialogue the same key skips to the next line.
	if (UDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDialogueSubsystem>())
	{
		if (Dialogue->IsDialogueActive())
		{
			Dialogue->AdvanceLine();
			return;
		}
	}

	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->GetInteraction()->TryInteract();
	}
}

void AEmberPlayerController::OnToggleView(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->GetEmberCamera()->ToggleMode();
	}
}

void AEmberPlayerController::OnMenu(const FInputActionValue& Value)
{
	UEmberUIManagerSubsystem* UI = ULocalPlayer::GetSubsystem<UEmberUIManagerSubsystem>(GetLocalPlayer());
	if (!UI)
	{
		return;
	}

	// With a screen open this key means "back"; otherwise it opens the menu.
	if (!UI->HandleBack() && !LockReasons.Contains(EmberInputLock::WorldNotReady))
	{
		UI->OpenScreen(EEmberScreen::Settings);
	}
}

void AEmberPlayerController::OnQuestLog(const FInputActionValue& Value)
{
	if (LockReasons.Contains(EmberInputLock::Dialogue) || LockReasons.Contains(EmberInputLock::WorldNotReady))
	{
		return;
	}
	if (UEmberUIManagerSubsystem* UI = ULocalPlayer::GetSubsystem<UEmberUIManagerSubsystem>(GetLocalPlayer()))
	{
		UI->ToggleScreen(EEmberScreen::QuestLog, QuestLogAction);
	}
}

void AEmberPlayerController::OnInventory(const FInputActionValue& Value)
{
	if (LockReasons.Contains(EmberInputLock::Dialogue) || LockReasons.Contains(EmberInputLock::WorldNotReady))
	{
		return;
	}
	if (UEmberUIManagerSubsystem* UI = ULocalPlayer::GetSubsystem<UEmberUIManagerSubsystem>(GetLocalPlayer()))
	{
		UI->ToggleScreen(EEmberScreen::Inventory, InventoryAction);
	}
}

void AEmberPlayerController::OnQuickSave(const FInputActionValue& Value)
{
	if (!bInputLocked)
	{
		RequestSave();
	}
}

void AEmberPlayerController::OnQuickLoad(const FInputActionValue& Value)
{
	if (!bInputLocked)
	{
		RequestContinue();
	}
}
