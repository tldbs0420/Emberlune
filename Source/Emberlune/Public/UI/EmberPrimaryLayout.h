// Emberlune - Presentation layer. Root widget that holds the CommonUI layer stacks.
// Create WBP_PrimaryLayout from this class with three CommonActivatableWidgetStack widgets named
// GameStack, MenuStack and ModalStack (stacked in an Overlay, in that order).
// The HUD widgets (WBP_Subtitle, WBP_InteractionPrompt) are placed in the same layout.
// All screens themselves are Widget Blueprints; see Docs/UI_WBP_Guide.md.

#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "Core/EmberTypes.h"
#include "EmberPrimaryLayout.generated.h"

class UCommonActivatableWidgetStack;

UCLASS(Abstract)
class UEmberPrimaryLayout : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	UCommonActivatableWidgetStack* GetStack(EEmberUILayer Layer) const;

private:
	/** In-game screens (dialogue). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> GameStack;

	/** Title, settings, quest log, inventory. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> MenuStack;

	/** Confirmations and other popups on top of everything. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> ModalStack;
};
