#include "Player/EmberMenuPlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Core/EmberDataSettings.h"
#include "Save/SaveSubsystem.h"
#include "UI/EmberUIManagerSubsystem.h"
#include "World/EmberLoadingSubsystem.h"

void AEmberMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	// Cursor on. Keys must still reach the viewport, because CommonUI reads its UI actions
	// (Back = Esc via the screens' IMC_UI) there; the menu has no gameplay bindings of its own.
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	bShowMouseCursor = true;

	// Opening the first screen also creates the primary layout of this level.
	if (UEmberUIManagerSubsystem* UI = ULocalPlayer::GetSubsystem<UEmberUIManagerSubsystem>(GetLocalPlayer()))
	{
		UI->OpenScreen(EEmberScreen::Title);
	}
}

void AEmberMenuPlayerController::RequestNewGame()
{
	UGameInstance* GameInstance = GetGameInstance();
	if (USaveSubsystem* Save = GameInstance->GetSubsystem<USaveSubsystem>())
	{
		Save->ClearLoadOnNextWorld();
	}
	if (UEmberLoadingSubsystem* Loading = GameInstance->GetSubsystem<UEmberLoadingSubsystem>())
	{
		Loading->TravelTo(UEmberDataSettings::Get()->GameMap);
	}
}

void AEmberMenuPlayerController::RequestContinue()
{
	UGameInstance* GameInstance = GetGameInstance();
	USaveSubsystem* Save = GameInstance->GetSubsystem<USaveSubsystem>();
	if (!Save || !Save->HasDefaultSave())
	{
		return;
	}

	Save->SetLoadOnNextWorld(UEmberDataSettings::Get()->DefaultSaveSlot);
	if (UEmberLoadingSubsystem* Loading = GameInstance->GetSubsystem<UEmberLoadingSubsystem>())
	{
		Loading->TravelTo(UEmberDataSettings::Get()->GameMap);
	}
}
