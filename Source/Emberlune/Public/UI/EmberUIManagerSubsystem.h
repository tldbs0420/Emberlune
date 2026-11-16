// Emberlune - Presentation layer / MVC Controller. Puts screens on and takes them off the layer stacks,
// and switches the input mode with them. Game logic never creates widgets itself (Indirection):
// e.g. the dialogue screen appears because this class listens to UDialogueSubsystem::OnDialogueStarted.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Templates/SubclassOf.h"
#include "Core/EmberTypes.h"
#include "EmberUIManagerSubsystem.generated.h"

class ANPCCharacter;
class UCommonActivatableWidget;
class UEmberPrimaryLayout;

UCLASS()
class UEmberUIManagerSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Adds a screen on top of a layer. Returns nullptr when the layout or class is missing. */
	UCommonActivatableWidget* PushScreen(EEmberUILayer Layer, TSubclassOf<UCommonActivatableWidget> WidgetClass);

	/** Removes a screen; the screen below it (or the game) gets the input back. */
	void PopScreen(UCommonActivatableWidget* Widget);

	/** Opens one of the logical screens configured in the project settings. */
	UFUNCTION(BlueprintCallable, Category = "Ember|UI")
	UCommonActivatableWidget* OpenScreen(EEmberScreen Screen);

	UFUNCTION(BlueprintCallable, Category = "Ember|UI")
	void CloseScreen(EEmberScreen Screen);

	UFUNCTION(BlueprintCallable, Category = "Ember|UI")
	void ToggleScreen(EEmberScreen Screen);

	UFUNCTION(BlueprintPure, Category = "Ember|UI")
	bool IsScreenOpen(EEmberScreen Screen) const;

	/** "Back" on the top-most screen. Returns false when no screen is open. */
	UFUNCTION(BlueprintCallable, Category = "Ember|UI")
	bool HandleBack();

	/** Creates the primary layout for the current world if needed (it also holds the HUD). */
	bool EnsureLayout();

private:

	/** Top-most active screen across the layers (Modal > Menu > Game). */
	UCommonActivatableWidget* GetTopScreen() const;

	/** Game input when no screen is open, game + UI (with cursor) otherwise. */
	void UpdateInputMode();

	static EEmberUILayer GetLayerFor(EEmberScreen Screen);

	UFUNCTION()
	void HandleDialogueStarted(ANPCCharacter* NPC);

	UFUNCTION()
	void HandleDialogueEnded(ANPCCharacter* NPC);

	UPROPERTY()
	TObjectPtr<UEmberPrimaryLayout> PrimaryLayout;

	TMap<EEmberScreen, TWeakObjectPtr<UCommonActivatableWidget>> ScreenInstances;

	bool bUIOpen = false;

	/** Real time of the last push; a freshly pushed screen counts as open before its stack activates it. */
	double LastPushTime = -1.0;

	FTimerHandle InputModeTimer;
};
