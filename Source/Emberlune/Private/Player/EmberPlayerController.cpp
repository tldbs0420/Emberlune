#include "Player/EmberPlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SViewport.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Core/EmberDataSettings.h"
#include "Dialogue/DialogueSubsystem.h"
#include "Interaction/InteractionComponent.h"
#include "Player/EmberCameraComponent.h"
#include "Player/EmberCharacter.h"
#include "Player/EmberGameMode.h"
#include "Save/SaveSubsystem.h"
#include "UI/EmberGameUserSettings.h"
#include "UI/EmberUIManagerSubsystem.h"

namespace EmberInputLock
{
	const FName Default(TEXT("Default"));
	const FName Dialogue(TEXT("Dialogue"));
	const FName UI(TEXT("UI"));
	const FName WorldNotReady(TEXT("WorldNotReady"));
}

void AEmberPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (InputMappingContext)
		{
			InputSubsystem->AddMappingContext(InputMappingContext, 0);
		}
	}

	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;

	// 대화가 진행되는 동안 조작을 잠그고, 끝나면 항상 풀어 줌.
	if (UDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDialogueSubsystem>())
	{
		Dialogue->OnDialogueStarted.AddDynamic(this, &AEmberPlayerController::HandleDialogueStarted);
		Dialogue->OnDialogueEnded.AddDynamic(this, &AEmberPlayerController::HandleDialogueEnded);
	}

	// HUD(자막, 상호작용 프롬프트)는 PrimaryLayout에 있으므로 첫 화면이 열릴 때까지
	// 기다리지 않고 지금 배치함.
	if (UEmberUIManagerSubsystem* UI = ULocalPlayer::GetSubsystem<UEmberUIManagerSubsystem>(GetLocalPlayer()))
	{
		UI->EnsureLayout();
	}

	// 게임 모드가 (새로 만들었거나 불러온) 월드가 준비됐다고 할 때까지 조작 불가.
	if (AEmberGameMode* GameMode = GetWorld()->GetAuthGameMode<AEmberGameMode>())
	{
		if (!GameMode->IsWorldReady())
		{
			SetInputLockedFor(EmberInputLock::WorldNotReady, true);
			GameMode->OnWorldReadyEvent.AddUObject(this, &AEmberPlayerController::HandleWorldReady);
		}
	}
}

void AEmberPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetDialogueCameraInput(false);

	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (UDialogueSubsystem* Dialogue = GameInstance->GetSubsystem<UDialogueSubsystem>())
		{
			Dialogue->OnDialogueStarted.RemoveDynamic(this, &AEmberPlayerController::HandleDialogueStarted);
			Dialogue->OnDialogueEnded.RemoveDynamic(this, &AEmberPlayerController::HandleDialogueEnded);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AEmberPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		return;
	}

	// 이동 상태나 시점 모드와 상관없이 같은 바인딩을 씀.
	if (MoveAction)
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AEmberPlayerController::OnMove);
	}
	if (LookAction)
	{
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AEmberPlayerController::OnLook);
	}
	if (JumpAction)
	{
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnJumpStarted);
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &AEmberPlayerController::OnJumpCompleted);
	}
	if (SprintAction)
	{
		Input->BindAction(SprintAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnSprintStarted);
		Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AEmberPlayerController::OnSprintCompleted);
	}
	if (InteractAction)
	{
		Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnInteract);
	}
	if (ToggleViewAction)
	{
		Input->BindAction(ToggleViewAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnToggleView);
	}
	if (ZoomAction)
	{
		Input->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &AEmberPlayerController::OnZoom);
	}
	if (MenuAction)
	{
		Input->BindAction(MenuAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnMenu);
	}
	if (QuestLogAction)
	{
		Input->BindAction(QuestLogAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnQuestLog);
	}
	if (InventoryAction)
	{
		Input->BindAction(InventoryAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnInventory);
	}
	if (QuickSaveAction)
	{
		Input->BindAction(QuickSaveAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnQuickSave);
	}
	if (QuickLoadAction)
	{
		Input->BindAction(QuickLoadAction, ETriggerEvent::Started, this, &AEmberPlayerController::OnQuickLoad);
	}
}

AEmberCharacter* AEmberPlayerController::GetEmberCharacter() const
{
	return Cast<AEmberCharacter>(GetPawn());
}

// ---------------------------------------------------------------- 입력 잠금 / 모드

void AEmberPlayerController::SetInputLocked(bool bLocked)
{
	SetInputLockedFor(EmberInputLock::Default, bLocked);
}

void AEmberPlayerController::SetInputLockedFor(FName Reason, bool bLocked)
{
	if (bLocked)
	{
		LockReasons.Add(Reason);
	}
	else
	{
		LockReasons.Remove(Reason);
	}

	bInputLocked = LockReasons.Num() > 0;

	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->SetCanMove(!bInputLocked);
	}
}

void AEmberPlayerController::SetUIOpen(bool bOpen)
{
	SetInputLockedFor(EmberInputLock::UI, bOpen);

	const EEmberInputMode NewMode = bOpen ? EEmberInputMode::GameAndUI : EEmberInputMode::Game;
	if (NewMode == CurrentInputMode)
	{
		return;
	}
	CurrentInputMode = NewMode;

	if (bOpen)
	{
		// 게임 입력은 살려 둬서 Menu 키로 돌아갈 수 있게 함. 게임플레이 액션은 잠금이 막음.
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		bShowMouseCursor = true;
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}
}

void AEmberPlayerController::HandleDialogueStarted(ANPCCharacter* NPC)
{
	SetInputLockedFor(EmberInputLock::Dialogue, true);
	SetDialogueCameraInput(true);
}

void AEmberPlayerController::HandleDialogueEnded(ANPCCharacter* NPC)
{
	SetInputLockedFor(EmberInputLock::Dialogue, false);
	SetDialogueCameraInput(false);
}

void AEmberPlayerController::HandleWorldReady()
{
	SetInputLockedFor(EmberInputLock::WorldNotReady, false);
}

// ---------------------------------------------------------------- UI에서 오는 요청

void AEmberPlayerController::RequestReturnToMainMenu()
{
	if (AEmberGameMode* GameMode = GetWorld()->GetAuthGameMode<AEmberGameMode>())
	{
		GameMode->ReturnToMainMenu();
	}
}

void AEmberPlayerController::RequestContinue()
{
	if (AEmberGameMode* GameMode = GetWorld()->GetAuthGameMode<AEmberGameMode>())
	{
		GameMode->LoadGame(UEmberDataSettings::Get()->DefaultSaveSlot);
	}
}

void AEmberPlayerController::RequestSave()
{
	const AEmberGameMode* GameMode = GetWorld()->GetAuthGameMode<AEmberGameMode>();
	if (!GameMode || !GameMode->IsWorldReady())
	{
		return;
	}

	if (USaveSubsystem* Save = GetGameInstance()->GetSubsystem<USaveSubsystem>())
	{
		Save->SaveGame(UEmberDataSettings::Get()->DefaultSaveSlot);
	}
}

// ---------------------------------------------------------------- 입력 처리

void AEmberPlayerController::OnMove(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->Move(Value.Get<FVector2D>());
	}
}

bool AEmberPlayerController::IsLockedOnlyByDialogue() const
{
	if (!LockReasons.Contains(EmberInputLock::Dialogue))
	{
		return false;
	}
	for (const FName& Reason : LockReasons)
	{
		if (Reason != EmberInputLock::Dialogue && Reason != EmberInputLock::UI)
		{
			return false;
		}
	}
	return true;
}

void AEmberPlayerController::OnLook(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		float Sensitivity = 1.f;
		if (const UEmberGameUserSettings* Settings = UEmberGameUserSettings::Get())
		{
			Sensitivity = Settings->GetMouseSensitivity();
		}
		EmberCharacter->Look(Value.Get<FVector2D>() * Sensitivity);
	}
}

// ---------------------------------------------------------------- 대화 중 카메라

// 대화 화면(CommonUI)이 열려 있으면 마우스 입력이 위젯에서 처리되어 게임 입력(IA_Look / IA_Zoom)까지
// 오지 않음. 그래서 대화 동안만 Slate 입력을 위젯보다 먼저 엿보고 카메라를 직접 움직임.
// 좌클릭은 소비하지 않아서 주제 버튼은 그대로 눌림.
// 누르고 있는 동안 커서를 숨기고 누른 자리에 고정한 채, 매 틱 커서가 밀려난 만큼 시점을 돌림
// (화면 끝에 막히지 않음).
class FEmberDialogueCameraInput : public IInputProcessor
{
public:
	explicit FEmberDialogueCameraInput(AEmberPlayerController* InOwner) : Owner(InOwner) {}

	virtual ~FEmberDialogueCameraInput() override
	{
		if (FSlateApplication::IsInitialized())
		{
			StopDrag(FSlateApplication::Get());
		}
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
	{
		if (!bDragging)
		{
			return;
		}

		const FVector2D Delta = SlateApp.GetCursorPos() - Anchor;
		if (!Delta.IsNearlyZero())
		{
			if (Owner.IsValid())
			{
				Owner->ApplyDialogueLook(Delta);
			}
			SlateApp.SetCursorPos(Anchor);
		}
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && Owner.IsValid() && Owner->CanDialogueLookAt(MouseEvent.GetScreenSpacePosition()))
		{
			bDragging = true;
			Anchor = SlateApp.GetCursorPos();
			if (TSharedPtr<ICursor> PlatformCursor = SlateApp.GetPlatformCursor())
			{
				PlatformCursor->Show(false);
			}
		}
		return false;
	}

	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			StopDrag(SlateApp);
		}
		return false;
	}

	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		// 끄는 동안의 이동(커서를 되돌리는 것 포함)은 위젯에 보내지 않음: 마우스 올림 효과가 깜빡이지 않게.
		return bDragging;
	}

	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent) override
	{
		return Owner.IsValid() && Owner->ApplyDialogueZoom(InWheelEvent.GetWheelDelta());
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("EmberDialogueCameraInput"); }

private:
	void StopDrag(FSlateApplication& SlateApp)
	{
		if (!bDragging)
		{
			return;
		}
		bDragging = false;
		if (TSharedPtr<ICursor> PlatformCursor = SlateApp.GetPlatformCursor())
		{
			PlatformCursor->Show(true);
		}
	}

	TWeakObjectPtr<AEmberPlayerController> Owner;
	bool bDragging = false;

	/** 누른 자리 (데스크톱 좌표). 끄는 동안 커서를 여기로 되돌림. */
	FVector2D Anchor = FVector2D::ZeroVector;
};

void AEmberPlayerController::SetDialogueCameraInput(bool bEnable)
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}

	if (bEnable && !DialogueCameraInput.IsValid())
	{
		DialogueCameraInput = MakeShared<FEmberDialogueCameraInput>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(DialogueCameraInput);
	}
	else if (!bEnable && DialogueCameraInput.IsValid())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(DialogueCameraInput);
		DialogueCameraInput.Reset();
	}
}

bool AEmberPlayerController::CanDialogueLookAt(const FVector2D& ScreenPosition) const
{
	// 대화 위에 다른 화면(메뉴 등)이 열려 있거나, 게임 화면 밖(PIE의 에디터 패널 등)을 누르면 끌지 않음.
	if (!GetEmberCharacter() || !IsLockedOnlyByDialogue())
	{
		return false;
	}
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UGameViewportClient* ViewportClient = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
	const TSharedPtr<SViewport> ViewportWidget = ViewportClient ? ViewportClient->GetGameViewportWidget() : nullptr;
	return ViewportWidget.IsValid() && ViewportWidget->GetTickSpaceGeometry().IsUnderLocation(ScreenPosition);
}

void AEmberPlayerController::ApplyDialogueLook(const FVector2D& CursorDelta)
{
	AEmberCharacter* EmberCharacter = GetEmberCharacter();
	if (!EmberCharacter || !IsLockedOnlyByDialogue())
	{
		return;
	}

	float Sensitivity = 1.f;
	if (const UEmberGameUserSettings* Settings = UEmberGameUserSettings::Get())
	{
		Sensitivity = Settings->GetMouseSensitivity();
	}

	// IMC_Default의 Mouse2D(Y 반전)가 OnLook에 주는 값과 같은 방향: 화면 좌표 그대로 (아래로 끌면 아래를 봄).
	EmberCharacter->Look(CursorDelta * Sensitivity * DialogueLookScale);
}

bool AEmberPlayerController::ApplyDialogueZoom(float WheelDelta)
{
	AEmberCharacter* EmberCharacter = GetEmberCharacter();
	if (!EmberCharacter || !IsLockedOnlyByDialogue() || FMath::IsNearlyZero(WheelDelta))
	{
		return false;
	}
	EmberCharacter->GetEmberCamera()->AddZoom(WheelDelta);
	return true;
}

void AEmberPlayerController::OnJumpStarted(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->TryJump();
	}
}

void AEmberPlayerController::OnJumpCompleted(const FInputActionValue& Value)
{
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->StopJump();
	}
}

void AEmberPlayerController::OnSprintStarted(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->SetSprint(true);
	}
}

void AEmberPlayerController::OnSprintCompleted(const FInputActionValue& Value)
{
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->SetSprint(false);
	}
}

void AEmberPlayerController::OnInteract(const FInputActionValue& Value)
{
	// 대화 중에는 같은 키가 다음 대사로 넘김.
	if (UDialogueSubsystem* Dialogue = GetGameInstance()->GetSubsystem<UDialogueSubsystem>())
	{
		if (Dialogue->IsDialogueActive())
		{
			Dialogue->AdvanceLine();
			return;
		}
	}

	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->GetInteraction()->TryInteract();
	}
}

void AEmberPlayerController::OnToggleView(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->GetEmberCamera()->ToggleMode();
	}
}

void AEmberPlayerController::OnZoom(const FInputActionValue& Value)
{
	if (bInputLocked)
	{
		return;
	}
	if (AEmberCharacter* EmberCharacter = GetEmberCharacter())
	{
		EmberCharacter->GetEmberCamera()->AddZoom(Value.Get<float>());
	}
}

void AEmberPlayerController::OnMenu(const FInputActionValue& Value)
{
	UEmberUIManagerSubsystem* UI = ULocalPlayer::GetSubsystem<UEmberUIManagerSubsystem>(GetLocalPlayer());
	if (!UI)
	{
		return;
	}

	// 화면이 열려 있으면 이 키는 "뒤로", 아니면 메뉴를 엶.
	if (!UI->HandleBack() && !LockReasons.Contains(EmberInputLock::WorldNotReady))
	{
		UI->ToggleGameMenu(EEmberMenuTab::System);
	}
}

void AEmberPlayerController::OnQuestLog(const FInputActionValue& Value)
{
	if (LockReasons.Contains(EmberInputLock::Dialogue) || LockReasons.Contains(EmberInputLock::WorldNotReady))
	{
		return;
	}
	if (UEmberUIManagerSubsystem* UI = ULocalPlayer::GetSubsystem<UEmberUIManagerSubsystem>(GetLocalPlayer()))
	{
		UI->ToggleGameMenu(EEmberMenuTab::Quests, QuestLogAction);
	}
}

void AEmberPlayerController::OnInventory(const FInputActionValue& Value)
{
	if (LockReasons.Contains(EmberInputLock::Dialogue) || LockReasons.Contains(EmberInputLock::WorldNotReady))
	{
		return;
	}
	if (UEmberUIManagerSubsystem* UI = ULocalPlayer::GetSubsystem<UEmberUIManagerSubsystem>(GetLocalPlayer()))
	{
		UI->ToggleScreen(EEmberScreen::Inventory, InventoryAction);
	}
}

void AEmberPlayerController::OnQuickSave(const FInputActionValue& Value)
{
	if (!bInputLocked)
	{
		RequestSave();
	}
}

void AEmberPlayerController::OnQuickLoad(const FInputActionValue& Value)
{
	if (!bInputLocked)
	{
		RequestContinue();
	}
}
