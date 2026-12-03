// 달의 사원 퀘스트와 저장/불러오기를 처음부터 끝까지 확인하는 자동화 테스트.
// 에디터의 자동화 창은 테스트를 시작할 때 PIE를 닫으므로, 게임 프로세스로 실행해야 함:
//   UnrealEditor-Cmd.exe Emberlune.uproject /Game/Levels/TestMap_WP -game -unattended
//     -ExecCmds="Automation RunTests Emberlune.Temple.QuestAndSave" -testexit="Automation Test Queue Empty"
// 전용 슬롯을 쓰고 끝나면 지우므로 실제 저장 파일에는 영향이 없음.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Core/EmberGameplayTags.h"
#include "Core/GameEventSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/TravelDoor.h"
#include "Kismet/GameplayStatics.h"
#include "Player/EmberGameMode.h"
#include "Quest/QuestMarkerSubsystem.h"
#include "Quest/QuestSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "World/LocationMarker.h"
#include "World/WorldStateSubsystem.h"
#include "World/WorldTimeSubsystem.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

namespace TempleTest
{
	const FString Slot(TEXT("AutomationTempleTest"));
	const FName Quest(TEXT("Q_Temple"));

	struct FState
	{
		FVector SavedLocation = FVector::ZeroVector;
		FQuat IdlePose = FQuat::Identity;
		FQuat ActivatedPose = FQuat::Identity;
		float SavedHour = 0.f;
		bool bAborted = false;
	};

	UWorld* GetWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::PIE || Context.WorldType == EWorldType::Game) && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	ACharacter* GetPlayer()
	{
		const UWorld* World = GetWorld();
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		return PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	}

	template <typename T>
	T* GetGameSubsystem()
	{
		const UWorld* World = GetWorld();
		return World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<T>() : nullptr;
	}

	/** 사원 안쪽 문 주변의 레버. */
	AButtonActor* FindLever()
	{
		const ATravelDoor* Inner = ATravelDoor::Find(GetWorld(), TEXT("TempleInner"));
		if (Inner)
		{
			for (TActorIterator<AButtonActor> It(GetWorld()); It; ++It)
			{
				if (FVector::Dist(It->GetActorLocation(), Inner->GetActorLocation()) < 8000.f)
				{
					return *It;
				}
			}
		}
		return nullptr;
	}

	FQuat GetLeverPose(const AButtonActor* Lever)
	{
		return Lever->FindComponentByClass<UStaticMeshComponent>()->GetRelativeRotation().Quaternion();
	}

	/** 나침반이 가리키는 곳에서 Expected까지의 거리 (cm). */
	float MarkerError(const FVector& Expected)
	{
		FVector Location;
		const UQuestMarkerSubsystem* Markers = GetWorld()->GetSubsystem<UQuestMarkerSubsystem>();
		return Markers->FindQuestLocation(Quest, GetPlayer()->GetActorLocation(), Location) ? FVector::Dist(Location, Expected) : TNumericLimits<float>::Max();
	}

	/** 바닥이 로드될 때까지 떨어지지 않게 붙잡은 채 옮김. */
	void PlacePlayer(const FVector& Location)
	{
		ACharacter* Player = GetPlayer();
		Player->GetCharacterMovement()->DisableMovement();
		Player->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	}

	bool IsStreamed()
	{
		UWorldPartitionSubsystem* WorldPartition = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
		return !WorldPartition || WorldPartition->IsAllStreamingCompleted();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTempleQuestAndSaveTest, "Emberlune.Temple.QuestAndSave",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTempleQuestAndSaveTest::RunTest(const FString& Parameters)
{
	using namespace TempleTest;

	if (!GetWorld() || !GetWorld()->GetAuthGameMode<AEmberGameMode>())
	{
		AddError(TEXT("The game map must be running (see the command at the top of this file)."));
		return false;
	}

	TSharedRef<FState> State = MakeShared<FState>();

	// 한 단계가 실패하면 뒤 단계는 건너뜀 (원인이 묻히지 않게).
	auto Step = [this, State](float Delay, TFunction<bool()> Body)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([State, Body]()
		{
			if (!State->bAborted && !Body())
			{
				State->bAborted = true;
			}
		}, Delay));
	};
	auto WaitUntil = [this, State](TFunction<bool()> Condition, const TCHAR* What, float Timeout)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([State, Condition]() { return State->bAborted || Condition(); },
			[this, State, What]() { AddError(FString::Printf(TEXT("Timed out: %s"), What)); State->bAborted = true; return true; }, Timeout));
	};

	WaitUntil([]() { const AEmberGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AEmberGameMode>() : nullptr;
		return Mode && Mode->IsWorldReady() && GetPlayer(); }, TEXT("world ready"), 60.f);

	// 1. 퀘스트를 받기 전: 레버는 당길 수 없어야 함. 그 뒤 수락하고 사원 앞으로 감.
	Step(0.5f, [this]()
	{
		UQuestSubsystem* Quests = GetGameSubsystem<UQuestSubsystem>();
		Quests->ResetAll();
		GetGameSubsystem<UWorldStateSubsystem>()->ResetAll();

		const ALocationMarker* Temple = ALocationMarker::Find(GetWorld(), TEXT("Temple"));
		if (!TestNotNull(TEXT("Temple marker"), Temple))
		{
			return false;
		}
		PlacePlayer(Temple->GetActorLocation() + FVector(600.f, 600.f, 400.f));
		return true;
	});
	Step(2.f, []() { return true; });
	WaitUntil([]() { return IsStreamed() && FindLever() && ATravelDoor::Find(GetWorld(), TEXT("TempleOuter")); }, TEXT("temple streamed"), 60.f);
	Step(0.5f, [this, State]()
	{
		const AButtonActor* Lever = FindLever();
		FText Reason;
		TestFalse(TEXT("Lever is locked before the quest"), Lever->CanInteract(GetPlayer(), Reason));
		State->IdlePose = GetLeverPose(Lever);

		GetGameSubsystem<UGameEventSubsystem>()->Publish(FGameEvent(EmberTags::Event_Quest_Accept, Quest, GetPlayer()));
		TestTrue(TEXT("Quest accepted"), GetGameSubsystem<UQuestSubsystem>()->IsQuestActive(Quest));
		TestTrue(TEXT("Compass points to the temple"), MarkerError(ALocationMarker::Find(GetWorld(), TEXT("Temple"))->GetActorLocation()) < 1.f);
		TestTrue(TEXT("New quest is tracked"), GetGameSubsystem<UQuestSubsystem>()->IsQuestTracked(Quest));
		PlacePlayer(ALocationMarker::Find(GetWorld(), TEXT("Temple"))->GetActorLocation());
		return true;
	});

	// 2. 장소 목표 달성 후 문으로 들어감.
	Step(1.f, [this]()
	{
		const TArray<FQuestObjectiveView> Views = GetGameSubsystem<UQuestSubsystem>()->GetObjectiveViews(Quest);
		TestTrue(TEXT("Visit objective done"), Views.Num() == 2 && Views[0].bCompleted && !Views[1].bCompleted);

		ATravelDoor* Outer = ATravelDoor::Find(GetWorld(), TEXT("TempleOuter"));
		TestTrue(TEXT("Compass points to the temple door"), MarkerError(Outer->GetActorLocation()) < 1.f);
		GetPlayer()->SetActorLocation(Outer->GetArrivalTransform().GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		GetPlayer()->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		Outer->Interact(GetPlayer());
		return true;
	});
	Step(4.f, [this, State]()
	{
		const ATravelDoor* Inner = ATravelDoor::Find(GetWorld(), TEXT("TempleInner"));
		const float Distance = FVector::Dist(GetPlayer()->GetActorLocation(), Inner->GetArrivalTransform().GetLocation());
		if (!TestTrue(FString::Printf(TEXT("Door moved the player inside (%.0f cm off)"), Distance), Distance < 150.f))
		{
			return false;
		}
		TestTrue(TEXT("Player walks inside (not swimming or falling)"), GetPlayer()->GetCharacterMovement()->MovementMode == MOVE_Walking);

		// 3. 레버를 당김.
		AButtonActor* Lever = FindLever();
		TestTrue(TEXT("Compass points to the lever inside"), MarkerError(Lever->GetActorLocation()) < 1.f);
		FText Reason;
		TestTrue(TEXT("Lever can be pulled during the quest"), Lever->CanInteract(GetPlayer(), Reason));
		Lever->Interact(GetPlayer());
		TestTrue(TEXT("Lever starts moving from the idle pose"), GetLeverPose(Lever).AngularDistance(State->IdlePose) < 0.05f);
		return true;
	});
	Step(2.f, [this, State]()
	{
		const AButtonActor* Lever = FindLever();
		State->ActivatedPose = GetLeverPose(Lever);
		const float Degrees = FMath::RadiansToDegrees(State->ActivatedPose.AngularDistance(State->IdlePose));
		TestTrue(FString::Printf(TEXT("Lever swung over (%.0f degrees)"), Degrees), Degrees > 30.f);

		FText Reason;
		TestFalse(TEXT("Lever can't be pulled twice"), Lever->CanInteract(GetPlayer(), Reason));
		TestTrue(TEXT("All objectives done"), GetGameSubsystem<UQuestSubsystem>()->AreObjectivesDone(Quest));

		TestTrue(TEXT("Compass points to the way out"), MarkerError(ATravelDoor::Find(GetWorld(), TEXT("TempleInner"))->GetActorLocation()) < 1.f);
		GetGameSubsystem<UQuestSubsystem>()->SetQuestTracked(Quest, false);

		// 4. 사원 안에서 저장.
		State->SavedLocation = GetPlayer()->GetActorLocation();
		State->SavedHour = GetWorld()->GetSubsystem<UWorldTimeSubsystem>()->GetCurrentHour();
		return TestTrue(TEXT("Save started"), GetGameSubsystem<USaveSubsystem>()->SaveGame(Slot));
	});
	WaitUntil([]() { const USaveSubsystem* Save = GetGameSubsystem<USaveSubsystem>(); return !Save->IsSaving() && Save->HasSave(Slot); }, TEXT("save finished"), 20.f);

	// 5. 마을로 가서 상태를 모두 바꿔 놓음.
	Step(0.5f, [this]()
	{
		const ALocationMarker* Market = ALocationMarker::Find(GetWorld(), TEXT("Market"));
		PlacePlayer(Market->GetActorLocation() + FVector(0.f, 0.f, 200.f));
		GetGameSubsystem<UQuestSubsystem>()->ResetAll();
		GetGameSubsystem<UWorldStateSubsystem>()->ResetAll();
		GetWorld()->GetSubsystem<UWorldTimeSubsystem>()->SetTime(23.f, 1);
		return true;
	});
	Step(4.f, [this, State]()
	{
		if (const AButtonActor* Lever = FindLever())
		{
			TestTrue(TEXT("Reset puts the lever back"), GetLeverPose(Lever).AngularDistance(State->IdlePose) < 0.05f);
		}
		TestFalse(TEXT("Quest forgotten after reset"), GetGameSubsystem<UQuestSubsystem>()->IsQuestActive(Quest));

		// 6. 게임 도중 불러오기 (퀵로드와 같은 경로).
		return TestTrue(TEXT("Load succeeded"), GetWorld()->GetAuthGameMode<AEmberGameMode>()->LoadGame(Slot));
	});
	Step(2.f, []() { return true; });
	WaitUntil([]() { return GetPlayer()->GetCharacterMovement()->MovementMode == MOVE_Walking && FindLever(); }, TEXT("player standing after load"), 30.f);
	Step(1.f, [this, State]()
	{
		const float Distance = FVector::Dist(GetPlayer()->GetActorLocation(), State->SavedLocation);
		TestTrue(FString::Printf(TEXT("Player is back at the saved spot (%.0f cm off)"), Distance), Distance < 50.f);

		const AButtonActor* Lever = FindLever();
		TestTrue(TEXT("Lever is still activated"), Lever->IsActivated());
		TestTrue(TEXT("Lever shows the activated pose"), GetLeverPose(Lever).AngularDistance(State->ActivatedPose) < 0.05f);
		TestFalse(TEXT("Untracked choice restored"), GetGameSubsystem<UQuestSubsystem>()->IsQuestTracked(Quest));
		TestTrue(TEXT("Quest progress restored"), GetGameSubsystem<UQuestSubsystem>()->AreObjectivesDone(Quest));

		const float Hour = GetWorld()->GetSubsystem<UWorldTimeSubsystem>()->GetCurrentHour();
		const float Passed = FMath::Fmod(Hour - State->SavedHour + 24.f, 24.f);
		TestTrue(FString::Printf(TEXT("Time restored (%.2f -> %.2f)"), State->SavedHour, Hour), Passed < 2.f);

		// 7. 나가서 보고.
		ATravelDoor::Find(GetWorld(), TEXT("TempleInner"))->Interact(GetPlayer());
		return true;
	});
	Step(4.f, [this]()
	{
		const ATravelDoor* Outer = ATravelDoor::Find(GetWorld(), TEXT("TempleOuter"));
		const float Distance = FVector::Dist(GetPlayer()->GetActorLocation(), Outer->GetArrivalTransform().GetLocation());
		TestTrue(FString::Printf(TEXT("Door moved the player outside (%.0f cm off)"), Distance), Distance < 150.f);
		TestTrue(TEXT("Player stands outside"), GetPlayer()->GetCharacterMovement()->MovementMode == MOVE_Walking);

		GetGameSubsystem<UGameEventSubsystem>()->Publish(FGameEvent(EmberTags::Event_Quest_Report, Quest, GetPlayer()));
		TestTrue(TEXT("Quest completed after the report"), GetGameSubsystem<UQuestSubsystem>()->IsQuestCompleted(Quest));
		return true;
	});

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(Slot + TEXT("_tmp"), 0);
		return true;
	}));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
