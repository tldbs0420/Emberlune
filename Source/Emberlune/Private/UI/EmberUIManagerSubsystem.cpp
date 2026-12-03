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
#include "Audio/EmberSoundSubsystem.h"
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

	// 레이아웃 아래에서 월드가 바뀌었으면 레이아웃을 다시 만듦.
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
	bMenuOpen = false;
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
		// 소유 스택이 비활성화된 위젯을 빼고 그 아래 위젯을 다시 활성화함.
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

void UEmberUIManagerSubsystem::ToggleGameMenu(EEmberMenuTab Tab, const UInputAction* ToggleAction)
{
	RequestedMenuTab = Tab;
	ToggleScreen(EEmberScreen::GameMenu, ToggleAction);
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

	// 타이틀 화면 뒤에는 아무것도 없으므로 거기서 "뒤로"는 아무 일도 하지 않음.
	if (const TWeakObjectPtr<UCommonActivatableWidget>* Title = ScreenInstances.Find(EEmberScreen::Title))
	{
		if (Title->Get() == Top)
		{
			return true;
		}
	}

	// 모든 화면은 같은 방식으로 닫힘. 정리가 필요한 화면(대화: 종료, 설정: 되돌리기)은
	// "On Deactivated" 이벤트에서 처리하므로 키, 버튼, 코드 어느 쪽으로 닫아도 똑같이 동작함.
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

	UpdateMenuSound(bJustPushed);

	if (bOpen != bUIOpen)
	{
		bUIOpen = bOpen;

		// 활성 화면만 입력을 받음. 남은 화면이 없으면 조작이 게임으로 돌아감.
		if (AEmberPlayerController* PlayerController = Cast<AEmberPlayerController>(LocalPlayer->GetPlayerController(World)))
		{
			PlayerController->SetUIOpen(bOpen);
		}
	}

	// 화면이 스스로 닫힐 수도 있으므로(뒤로 액션) 화면이 열려 있는 동안 상태를 다시 확인함.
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

void UEmberUIManagerSubsystem::UpdateMenuSound(bool bJustPushed)
{
	const UCommonActivatableWidgetStack* Stack = PrimaryLayout ? PrimaryLayout->GetStack(EEmberUILayer::Menu) : nullptr;
	const UCommonActivatableWidget* Active = Stack ? Stack->GetActiveWidget() : nullptr;
	const TWeakObjectPtr<UCommonActivatableWidget>* Title = ScreenInstances.Find(EEmberScreen::Title);
	const bool bNow = Active && !(Title && Title->Get() == Active);

	// 갓 올린 화면은 아직 활성화 전일 수 있으므로 그동안은 닫힌 것으로 보지 않음.
	if (bNow == bMenuOpen || (!bNow && bJustPushed))
	{
		return;
	}
	bMenuOpen = bNow;

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UGameInstance* GameInstance = LocalPlayer ? LocalPlayer->GetGameInstance() : nullptr;
	if (UEmberSoundSubsystem* Sounds = GameInstance ? GameInstance->GetSubsystem<UEmberSoundSubsystem>() : nullptr)
	{
		Sounds->PlaySoundById(bNow ? EmberSounds::MenuOpen : EmberSounds::MenuClose);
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
