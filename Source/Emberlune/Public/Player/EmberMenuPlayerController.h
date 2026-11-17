// Emberlune - Gameplay layer / MVC Controller of the main menu level.
// Opens the title screen and turns its requests into a level travel. The choice between a new game
// and "continue" is handed to the next world through USaveSubsystem (it outlives the map).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "EmberMenuPlayerController.generated.h"

UCLASS()
class AEmberMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Requests coming from the title screen (View -> Controller). */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void RequestNewGame();

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void RequestContinue();

protected:
	virtual void BeginPlay() override;
};
