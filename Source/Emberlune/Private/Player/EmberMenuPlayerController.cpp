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

	// The menu is UI only: cursor on, no game input.
	FInputModeUIOnly Mode;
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
