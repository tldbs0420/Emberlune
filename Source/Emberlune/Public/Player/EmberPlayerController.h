// Emberlune - Gameplay layer / MVC Controller. First receiver of player input (GRASP Controller):
// interprets Enhanced Input and forwards it to the character, the interaction component or the UI.
// It never moves the character itself.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "EmberPlayerController.generated.h"

class AEmberCharacter;
class ANPCCharacter;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

UENUM(BlueprintType)
enum class EEmberInputMode : uint8
{
	Game,
	GameAndUI
};

UCLASS()
class AEmberPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Locks/unlocks gameplay input for the generic reason. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Input")
	void SetInputLocked(bool bLocked);

	/** Each system locks with its own reason, so one system unlocking never cancels another's lock. */
	void SetInputLockedFor(FName Reason, bool bLocked);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Input")
	bool IsInputLocked() const { return bInputLocked; }

	/** Called by the UI manager when the first screen opens / the last screen closes. */
	void SetUIOpen(bool bOpen);

	/** Requests coming from UI screens (View -> Controller). New game / continue live in the main menu level. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void RequestReturnToMainMenu();

	/** Quick load inside the running game. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void RequestContinue();

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void RequestSave();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;

private:
	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnJumpStarted(const FInputActionValue& Value);
	void OnJumpCompleted(const FInputActionValue& Value);
	void OnSprintStarted(const FInputActionValue& Value);
	void OnSprintCompleted(const FInputActionValue& Value);
	void OnInteract(const FInputActionValue& Value);
	void OnToggleView(const FInputActionValue& Value);
	void OnMenu(const FInputActionValue& Value);
	void OnQuestLog(const FInputActionValue& Value);
	void OnInventory(const FInputActionValue& Value);
	void OnQuickSave(const FInputActionValue& Value);
	void OnQuickLoad(const FInputActionValue& Value);

	UFUNCTION()
	void HandleDialogueStarted(ANPCCharacter* NPC);

	UFUNCTION()
	void HandleDialogueEnded(ANPCCharacter* NPC);

	void HandleWorldReady();

	AEmberCharacter* GetEmberCharacter() const;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputMappingContext> InputMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> ToggleViewAction;

	/** Opens the menu, or goes back / closes the top screen when one is open. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> MenuAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> QuestLogAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> InventoryAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> QuickSaveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> QuickLoadAction;

	bool bInputLocked = false;

	EEmberInputMode CurrentInputMode = EEmberInputMode::Game;

	/** bInputLocked is true while any reason is present. */
	TSet<FName> LockReasons;
};
