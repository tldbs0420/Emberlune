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

	// 커서 표시. CommonUI가 UI 액션(Back = 화면 IMC_UI의 Esc)을 뷰포트에서 읽으므로
	// 키는 여전히 뷰포트에 전달돼야 함. 메뉴에는 자체 게임플레이 바인딩이 없음.
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	bShowMouseCursor = true;

	// 첫 화면을 열면 이 레벨의 PrimaryLayout도 만들어짐.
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
