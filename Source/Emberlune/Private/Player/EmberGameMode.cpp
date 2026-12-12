#include "Player/EmberGameMode.h"
#include "Emberlune.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ContentStreaming.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "TimerManager.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif
#include "WorldPartition/WorldPartitionSubsystem.h"
#include "Core/EmberDataSettings.h"
#include "World/EmberLoadingSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Dialogue/DialogueSubsystem.h"
#include "Player/EmberCameraComponent.h"
#include "Player/EmberCharacter.h"
#include "Player/EmberPlayerController.h"
#include "Inventory/InventorySubsystem.h"
#include "Quest/QuestSubsystem.h"
#include "Save/EmberSaveGame.h"
#include "Save/SaveSubsystem.h"
#include "World/WorldStateSubsystem.h"
#include "World/WorldTimeSubsystem.h"

AEmberGameMode::AEmberGameMode()
{
	// 보통은 블루프린트 하위 클래스(BP_EmberGameMode)가 에셋이 지정된 블루프린트 클래스로 덮어씀.
	DefaultPawnClass = AEmberCharacter::StaticClass();
	PlayerControllerClass = AEmberPlayerController::StaticClass();
}

void AEmberGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (USaveSubsystem* Save = GetGameInstance()->GetSubsystem<USaveSubsystem>())
	{
		Save->RegisterParticipant(this);
	}

	// 월드가 준비될 때까지 화면을 가림 (메뉴에서 왔다면 이미 표시 중).
	if (UEmberLoadingSubsystem* Loading = GetGameInstance()->GetSubsystem<UEmberLoadingSubsystem>())
	{
		Loading->ShowLoadingScreen();
	}

	GetWorldTimerManager().SetTimerForNextTick(this, &AEmberGameMode::BeginSession);
}

void AEmberGameMode::BeginSession()
{
	FString Slot;
	USaveSubsystem* Save = GetGameInstance()->GetSubsystem<USaveSubsystem>();
	if (Save && Save->ConsumeLoadOnNextWorld(Slot))
	{
		if (!LoadGame(Slot))
		{
			// 저장 파일을 읽지 못했을 때 아무 말 없이 새 게임으로 넘기지 않음.
			UE_LOG(LogEmberlune, Warning, TEXT("[Game] Could not load slot '%s'; returning to the main menu."), *Slot);
			ReturnToMainMenu();
		}
		return;
	}

	StartNewGame();
}

void AEmberGameMode::ReturnToMainMenu()
{
	if (UEmberLoadingSubsystem* Loading = GetGameInstance()->GetSubsystem<UEmberLoadingSubsystem>())
	{
		const TSoftObjectPtr<UWorld>& MainMenu = UEmberDataSettings::Get()->MainMenuMap;
		if (!MainMenu.IsNull())
		{
			Loading->TravelTo(MainMenu);
			return;
		}
	}

	// 메뉴 레벨이 설정되지 않음: 플레이어가 갇히지 않게 새 게임으로 진행.
	StartNewGame();
}

void AEmberGameMode::WaitForStreamingThenReady()
{
	SetPlayerFrozen(true);
	StreamingWaitStart = FPlatformTime::Seconds();
	SettleStart = 0.0;
	StableChecks = 0;
	// 첫 확인은 조금 늦춤: 막 옮겨진 플레이어 위치가 스트리밍 소스에 반영되기 전에는 '완료'로 보일 수 있음.
	GetWorldTimerManager().SetTimer(StreamingTimer, this, &AEmberGameMode::PollStreaming, 0.1f, true, 0.25f);
}

namespace
{
	/** 바닥이 로드되기를 기다리는 최대 초. */
	constexpr float MaxGroundWaitSeconds = 5.f;

	bool HasGroundBelowPlayer(const UWorld* World)
	{
		const APlayerController* PlayerController = World->GetFirstPlayerController();
		const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (!Pawn)
		{
			return true;
		}

		const FVector Start = Pawn->GetActorLocation();
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(GroundBelowPlayer), false, Pawn);
		FHitResult Hit;
		return World->LineTraceSingleByChannel(Hit, Start, Start - FVector(0.f, 0.f, 1000.f), ECC_Pawn, Params);
	}
}

void AEmberGameMode::PollStreaming()
{
	// 엔진 API에서 IsAllStreamingCompleted()는 const가 아님.
	UWorldPartitionSubsystem* WorldPartition = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
	const bool bStreamed = !WorldPartition || WorldPartition->IsAllStreamingCompleted();
	const double Waited = FPlatformTime::Seconds() - StreamingWaitStart;
	const bool bTimedOut = Waited > MaxStreamingWaitSeconds;

	if (!bStreamed && !bTimedOut)
	{
		return;
	}

	// 프레임이 크게 끊기면 새 위치의 스트리밍이 시작되기도 전에 '완료'로 보임. 발밑 바닥까지 확인해야 떨어지지 않음.
	// 물 위나 점프 중에 저장했다면 바닥이 멀 수 있으므로 오래 기다리지는 않음.
	if (Waited < FMath::Min(MaxStreamingWaitSeconds, MaxGroundWaitSeconds) && !HasGroundBelowPlayer(GetWorld()))
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	if (SettleStart == 0.0)
	{
		if (bTimedOut && !bStreamed)
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Game] Streaming did not finish in %.0f s; continuing anyway."), MaxStreamingWaitSeconds);
		}

		// 셀과 바닥은 준비됨. 이제 화면이 다 그려질 때까지 로딩 화면을 유지함.
		SettleStart = Now;
		StableChecks = 0;
	}

	const bool bSettled = IsRenderingSettled();
	if (!bSettled && Now - SettleStart < MaxSettleSeconds)
	{
		return;
	}

	if (!bSettled)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Game] Rendering did not settle in %.0f s (textures wanting: %d); continuing anyway."),
			MaxSettleSeconds, IStreamingManager::Get().GetNumWantingResources());
	}
	UE_LOG(LogEmberlune, Log, TEXT("[Game] World ready: streaming %.1f s, rendering %.1f s."),
		SettleStart - StreamingWaitStart, Now - SettleStart);

	GetWorldTimerManager().ClearTimer(StreamingTimer);
	SetPlayerFrozen(false);
	OnWorldReady();
}

bool AEmberGameMode::IsRenderingSettled()
{
	// 확인은 0.1초마다: 이만큼 연속으로 안정적이어야 함 (약 0.5초).
	constexpr int32 RequiredStableChecks = 5;
	// 이보다 긴 프레임은 아직 무언가 로드/빌드 중이라는 뜻 (15 FPS 미만).
	constexpr double MaxStableFrameSeconds = 1.0 / 15.0;

	bool bBusy = FApp::GetDeltaTime() > MaxStableFrameSeconds;

	// 화면에 보이는 텍스처가 아직 저해상도.
	bBusy |= IStreamingManager::Get().GetNumWantingResources() > 0;

#if WITH_EDITOR
	// PIE에서는 처음 보이는 머티리얼의 셰이더와 메시(물 등)를 이때 컴파일함.
	bBusy |= GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0;
	bBusy |= FAssetCompilingManager::Get().GetNumRemainingAssets() > 0;
#endif

	StableChecks = bBusy ? 0 : StableChecks + 1;
	return StableChecks >= RequiredStableChecks;
}

void AEmberGameMode::SetPlayerFrozen(bool bFrozen)
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const ACharacter* PlayerCharacter = PlayerController ? Cast<ACharacter>(PlayerController->GetPawn()) : nullptr;
	if (UCharacterMovementComponent* Movement = PlayerCharacter ? PlayerCharacter->GetCharacterMovement() : nullptr)
	{
		// 이게 없으면 아직 스트리밍되지 않은 땅을 뚫고 떨어질 수 있음.
		if (bFrozen)
		{
			Movement->DisableMovement();
		}
		else
		{
			Movement->SetMovementMode(MOVE_Falling);
		}
	}
}

void AEmberGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (USaveSubsystem* Save = GameInstance->GetSubsystem<USaveSubsystem>())
		{
			Save->UnregisterParticipant(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AEmberGameMode::StartNewGame()
{
	// 중복 시작 금지: 이미 실행 중일 때도, 시작 스트리밍 중일 때도.
	if (bWorldReady || GetWorldTimerManager().IsTimerActive(StreamingTimer))
	{
		return;
	}

	// 진행 상황은 GameInstance 서브시스템에 있으므로 새 게임에서는 명시적으로 지워야 함.
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (UQuestSubsystem* Quests = GameInstance->GetSubsystem<UQuestSubsystem>())
		{
			Quests->ResetAll();
		}
		if (UDialogueSubsystem* Dialogue = GameInstance->GetSubsystem<UDialogueSubsystem>())
		{
			Dialogue->ResetAll();
		}
		if (UWorldStateSubsystem* WorldState = GameInstance->GetSubsystem<UWorldStateSubsystem>())
		{
			WorldState->ResetAll();
		}
		if (UInventorySubsystem* Inventory = GameInstance->GetSubsystem<UInventorySubsystem>())
		{
			Inventory->ResetAll();
		}
	}

	if (UWorldTimeSubsystem* Time = GetWorld()->GetSubsystem<UWorldTimeSubsystem>())
	{
		Time->SetTime(NewGameHour, 1);
	}

	if (bUseStartLocation)
	{
		if (const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
		{
			if (APawn* PlayerPawn = PlayerController->GetPawn())
			{
				PlayerPawn->SetActorLocation(StartLocation, false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}

	WaitForStreamingThenReady();
}

bool AEmberGameMode::LoadGame(const FString& Slot)
{
	USaveSubsystem* Save = GetGameInstance()->GetSubsystem<USaveSubsystem>();
	if (!Save || !PendingLoadSlot.IsEmpty())
	{
		return false;
	}

	PendingLoadSlot = Slot;
	const bool bLoaded = Save->LoadGame(Slot);
	PendingLoadSlot.Reset();

	// 파일이 없거나/손상됐거나/호환되지 않으면 모든 것을 그대로 둠: 일부만 불러온 상태로는 시작하지 않음.
	// 게임 도중 퀵로드도 기다림: 먼 곳(예: 지하 사원)으로 복원되면 바닥이 로드되기 전에 떨어질 수 있음.
	if (bLoaded && !GetWorldTimerManager().IsTimerActive(StreamingTimer))
	{
		WaitForStreamingThenReady();
	}
	return bLoaded;
}

void AEmberGameMode::OnWorldReady()
{
	if (bWorldReady)
	{
		return;
	}

	bWorldReady = true;

	if (UEmberLoadingSubsystem* Loading = GetGameInstance()->GetSubsystem<UEmberLoadingSubsystem>())
	{
		Loading->HideLoadingScreen();
	}

	OnWorldReadyEvent.Broadcast();
}

void AEmberGameMode::WriteTo(UEmberSaveGame& Out)
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		return;
	}

	Out.PlayerTransform = PlayerPawn->GetActorTransform();
	Out.ControlRotation = PlayerController->GetControlRotation();

	if (const AEmberCharacter* EmberCharacter = Cast<AEmberCharacter>(PlayerPawn))
	{
		Out.ViewMode = EmberCharacter->GetEmberCamera()->GetCurrentModeId();
	}
}

void AEmberGameMode::ReadFrom(const UEmberSaveGame& In)
{
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		return;
	}

	PlayerPawn->SetActorTransform(In.PlayerTransform, false, nullptr, ETeleportType::TeleportPhysics);
	PlayerController->SetControlRotation(In.ControlRotation);

	if (const AEmberCharacter* EmberCharacter = Cast<AEmberCharacter>(PlayerPawn))
	{
		EmberCharacter->GetEmberCamera()->SetModeById(In.ViewMode, true);
	}
}
