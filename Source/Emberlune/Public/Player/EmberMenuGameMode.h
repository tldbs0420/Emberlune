// Emberlune - Gameplay layer. Game mode of the main menu level: no pawn, only the title UI.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "EmberMenuGameMode.generated.h"

UCLASS()
class AEmberMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AEmberMenuGameMode();
};
