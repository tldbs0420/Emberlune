#include "Player/EmberMenuGameMode.h"
#include "Player/EmberMenuPlayerController.h"

AEmberMenuGameMode::AEmberMenuGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AEmberMenuPlayerController::StaticClass();
}
