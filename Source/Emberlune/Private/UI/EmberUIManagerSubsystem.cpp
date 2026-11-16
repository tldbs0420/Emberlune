#include "UI/EmberUIManagerSubsystem.h"
#include "Emberlune.h"
#include "CommonActivatableWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Input/CommonUIInputTypes.h"
#include "InputAction.h"
#include "TimerManager.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Core/EmberDataSettings.h"
#include "Dialogue/DialogueSubsystem.h"
#include "Player/EmberPlayerController.h"
#include "UI/EmberPrimaryLayout.h"

namespace
{
	const EEmberUILayer GLayersTopDown[] = { EEmberUILayer::Modal, EEmberUILayer::Menu, EEmberUILayer::Game };
}

void UEmberUIManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UGameInstance* GameInstance = LocalPlayer ? LocalPlayer->GetGameInstance() : nullptr;
	if (UDialogueSubsystem* Dialogue = GameInstance ? GameInstance->GetSubsystem<UDialogueSubsystem>() : nullptr)
	{
		Dialogue->OnDialogueStarted.AddDynamic(this, &UEmberUIManagerSubsystem::HandleDialogueStarted);
		Dialogue->OnDialogueEnded.AddDynamic(this, &UEmberUIManagerSubsystem::HandleDialogueEnded);
	}
}

void UEmberUIManagerSubsystem::Deinitialize()
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UGameInstance* GameInstance = LocalPlayer ? LocalPlayer->GetGameInstance() : nullptr;
	if (UDialogueSubsystem* Dialogue = GameInstance ? GameInstance->GetSubsystem<UDialogueSubsystem>() : nullptr)
	{
		Dialogue->OnDialogueStarted.RemoveDynamic(this, &UEmberUIManagerSubsystem::HandleDialogueStarted);
		Dialogue->OnDialogueEnded.RemoveDynamic(this, &UEmberUIManagerSubsystem::HandleDialogueEnded);
	}

	Super::Deinitialize();
}

bool UEmberUIManagerSubsystem::EnsureLayout()
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UWorld* World = LocalPlayer ? LocalPlayer->GetWorld() : nullptr;
	APlayerController* PlayerController = LocalPlayer ? LocalPlayer->GetPlayerController(World) : nullptr;
	if (!PlayerController)
	{
		return false;
	}

	// The layout is rebuilt when the world changed under it.
	if (PrimaryLayout && PrimaryLayout->GetWorld() == World && PrimaryLayout->IsInViewport())
	{
		return true;
	}

	const TSubclassOf<UEmberPrimaryLayout> LayoutClass = UEmberDataSettings::Get()->PrimaryLayoutClass.LoadSynchronous();
	if (!LayoutClass)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[UI] Primary layout class is not set in Project Settings > Game > Emberlune."));
		return false;
	}

	ScreenInstances.Reset();
	PrimaryLayout = CreateWidget<UEmberPrimaryLayout>(PlayerController, LayoutClass);
	if (PrimaryLayout)
	{
		PrimaryLayout->AddToPlayerScreen(0);
	}
	return PrimaryLayout != nullptr;
}

UCommonActivatableWidget* UEmberUIManagerSubsystem::PushScreen(EEmberUILayer Layer, TSubclassOf<UCommonActivatableWidget> WidgetClass)
{
	if (!WidgetClass || !EnsureLayout())
	{
		return nullptr;
	}

	UCommonActivatableWidgetStack* Stack = PrimaryLayout->GetStack(Layer);
	if (!Stack)
	{
		return nullptr;
	}

	UCommonActivatableWidget* Widget = Stack->AddWidget<UCommonActivatableWidget>(WidgetClass);
	if (Widget)
	{
		LastPushTime = FPlatformTime::Seconds();
		UpdateInputMode();
	}
	return Widget;
}

void UEmberUIManagerSubsystem::PopScreen(UCommonActivatableWidget* Widget)
{
	if (Widget)
	{
		// The owning stack removes a deactivated widget and re-activates the one below it.
		Widget->DeactivateWidget();
		UpdateInputMode();
	}
}

EEmberUILayer UEmberUIManagerSubsystem::GetLayerFor(EEmberScreen Screen)
{
	return Screen == EEmberScreen::Dialogue ? EEmberUILayer::Game : EEmberUILayer::Menu;
}

UCommonActivatableWidget* UEmberUIManagerSubsystem::OpenScreen(EEmberScreen Screen)
{
	if (const TWeakObjectPtr<UCommonActivatableWidget>* Existing = ScreenInstances.Find(Screen))
	{
		if (Existing->IsValid() && Existing->Get()->IsActivated())
		{
			return Existing->Get();
		}
	}

	const TSoftClassPtr<UCommonActivatableWidget>* SoftClass = UEmberDataSettings::Get()->ScreenClasses.Find(Screen);
	const TSubclassOf<UCommonActivatableWidget> WidgetClass = SoftClass ? SoftClass->LoadSynchronous() : nullptr;
	if (!WidgetClass)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[UI] No widget class is set for screen %d in Project Settings > Game > Emberlune."), static_cast<int32>(Screen));
		return nullptr;
	}

	UCommonActivatableWidget* Widget = PushScreen(GetLayerFor(Screen), WidgetClass);
	if (Widget)
	{
		ScreenInstances.Add(Screen, Widget);
	}
	return Widget;
}

void UEmberUIManagerSubsystem::CloseScreen(EEmberScreen Screen)
{
	if (const TWeakObjectPtr<UCommonActivatableWidget>* Existing = ScreenInstances.Find(Screen))
	{
		PopScreen(Existing->Get());
		ScreenInstances.Remove(Screen);
	}
}

void UEmberUIManagerSubsystem::ToggleScreen(EEmberScreen Screen, const UInputAction* ToggleAction)
{
	if (IsScreenOpen(Screen))
	{
		CloseScreen(Screen);
		return;
	}

	UCommonActivatableWidget* Widget = OpenScreen(Screen);
	if (!Widget || !ToggleAction)
	{
		return;
	}

	if (FUIActionBindingHandle* Existing = ToggleBindings.Find(Screen))
	{
		Existing->Unregister();
	}

	TWeakObjectPtr<UEmberUIManagerSubsystem> WeakThis(this);
	ToggleBindings.Add(Screen, Widget->RegisterUIActionBinding(FBindUIActionArgs(ToggleAction, /*bShouldDisplayInActionBar*/ false,
		FSimpleDelegate::CreateLambda([WeakThis, Screen]()
		{
			if (UEmberUIManagerSubsystem* Self = WeakThis.Get())
			{
				Self->CloseScreen(Screen);
			}
		}))));
}

bool UEmberUIManagerSubsystem::IsScreenOpen(EEmberScreen Screen) const
{
	const TWeakObjectPtr<UCommonActivatableWidget>* Existing = ScreenInstances.Find(Screen);
	return Existing && Existing->IsValid() && Existing->Get()->IsActivated();
}

UCommonActivatableWidget* UEmberUIManagerSubsystem::GetTopScreen() const
{
	if (!PrimaryLayout)
	{
		return nullptr;
	}

	for (const EEmberUILayer Layer : GLayersTopDown)
	{
		if (UCommonActivatableWidgetStack* Stack = PrimaryLayout->GetStack(Layer))
		{
			if (UCommonActivatableWidget* Active = Stack->GetActiveWidget())
			{
				return Active;
			}
		}
	}
	return nullptr;
}

bool UEmberUIManagerSubsystem::HandleBack()
{
	UCommonActivatableWidget* Top = GetTopScreen();
	if (!Top)
	{
		return false;
	}

	// Nothing lies behind the title screen, so "back" does nothing there.
	if (const TWeakObjectPtr<UCommonActivatableWidget>* Title = ScreenInstances.Find(EEmberScreen::Title))
	{
		if (Title->Get() == Top)
		{
			return true;
		}
	}

	// Every screen closes the same way. Screens that must clean up (dialogue: end it, settings: revert)
	// do so in their "On Deactivated" event, so closing by key, button or code behaves identically.
	Top->DeactivateWidget();

	UpdateInputMode();
	return true;
}

void UEmberUIManagerSubsystem::UpdateInputMode()
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UWorld* World = LocalPlayer ? LocalPlayer->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	const bool bJustPushed = LastPushTime >= 0.0 && (FPlatformTime::Seconds() - LastPushTime) < 0.5;
	const bool bOpen = bJustPushed || GetTopScreen() != nullptr;

	if (bOpen != bUIOpen)
	{
		bUIOpen = bOpen;

		// Only the active screen gets input; with none left, control returns to the game.
		if (AEmberPlayerController* PlayerController = Cast<AEmberPlayerController>(LocalPlayer->GetPlayerController(World)))
		{
			PlayerController->SetUIOpen(bOpen);
		}
	}

	// Screens can also close themselves (back action), so the state is re-checked while any is open.
	FTimerManager& Timers = World->GetTimerManager();
	if (bOpen && !Timers.IsTimerActive(InputModeTimer))
	{
		Timers.SetTimer(InputModeTimer, this, &UEmberUIManagerSubsystem::UpdateInputMode, 0.1f, true);
	}
	else if (!bOpen)
	{
		Timers.ClearTimer(InputModeTimer);
	}
}

void UEmberUIManagerSubsystem::HandleDialogueStarted(ANPCCharacter* NPC)
{
	OpenScreen(EEmberScreen::Dialogue);
}

void UEmberUIManagerSubsystem::HandleDialogueEnded(ANPCCharacter* NPC)
{
	CloseScreen(EEmberScreen::Dialogue);
}
