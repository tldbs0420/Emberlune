// Emberlune - Gameplay layer. Controls the session flow (GRASP Controller): sets the default classes,
// allows control only once the new/loaded world is ready, and saves/restores the player's position.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Save/SaveInterfaces.h"
#include "EmberGameMode.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnEmberWorldReady);

UCLASS()
class AEmberGameMode : public AGameModeBase, public ISaveParticipant
{
	GENERATED_BODY()

public:
	AEmberGameMode();

	/** Starts a fresh game. Ignored when a game is already running (no double start). */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void StartNewGame();

	/** Restores the slot. On failure nothing changes. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	bool LoadGame(const FString& Slot);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Game")
	bool IsWorldReady() const { return bWorldReady; }

	/** Leaves the game for the main menu level. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void ReturnToMainMenu();

	/** Fired once when control is handed to the player. */
	FOnEmberWorldReady OnWorldReadyEvent;

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/**
	 * Runs one tick after BeginPlay (the player pawn exists by then): loads the slot the main menu
	 * reserved, or starts a new game when nothing was reserved (also when the map is played directly).
	 */
	void BeginSession();

	/** Holds the player in place until the cells around them are streamed in, then hands over control. */
	void WaitForStreamingThenReady();
	void PollStreaming();
	void SetPlayerFrozen(bool bFrozen);

	void OnWorldReady();

	/** Safety net: control is handed over after this many seconds even if streaming never reports done. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Game")
	float MaxStreamingWaitSeconds = 20.f;

	/** Move the player to StartLocation on a new game instead of using the PlayerStart. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Game")
	bool bUseStartLocation = false;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Game", meta = (EditCondition = "bUseStartLocation"))
	FVector StartLocation = FVector::ZeroVector;

	/** Time of day of a new game. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Game")
	float NewGameHour = 8.f;

	bool bWorldReady = false;

	/** Slot being loaded; empty when no load is in progress. */
	FString PendingLoadSlot;

	FTimerHandle StreamingTimer;
	double StreamingWaitStart = 0.0;
};
