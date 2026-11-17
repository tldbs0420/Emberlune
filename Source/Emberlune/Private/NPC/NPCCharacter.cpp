#include "NPC/NPCCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationInvokerComponent.h"
#include "Dialogue/AmbientConversationSubsystem.h"
#include "Dialogue/DialogueSubsystem.h"
#include "NPC/NPCAIController.h"
#include "NPC/NPCScheduleComponent.h"

#define LOCTEXT_NAMESPACE "EmberNPC"

ANPCCharacter::ANPCCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	AIControllerClass = ANPCAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Turn smoothly toward the path direction, or toward the focus actor while talking.
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = false;
	MoveComp->bUseControllerDesiredRotation = true;
	MoveComp->RotationRate = FRotator(0.f, 360.f, 0.f);
	MoveComp->MaxWalkSpeed = 150.f;

	ScheduleComponent = CreateDefaultSubobject<UNPCScheduleComponent>(TEXT("ScheduleComponent"));

	// Each loaded NPC builds the navmesh it walks on (radius in cm: build within 60 m, drop beyond 80 m).
	NavigationInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavigationInvoker"));
	NavigationInvoker->SetGenerationRadii(6000.f, 8000.f);

	DisplayName = LOCTEXT("DefaultName", "Villager");
}

void ANPCCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (UAmbientConversationSubsystem* Ambient = GetWorld()->GetSubsystem<UAmbientConversationSubsystem>())
	{
		Ambient->RegisterNPC(this);
	}
}

void ANPCCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Leaving the world (cell unload) must not leave a dialogue or conversation hanging.
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (UDialogueSubsystem* Dialogue = GameInstance->GetSubsystem<UDialogueSubsystem>())
		{
			if (Dialogue->GetActiveNPC() == this)
			{
				Dialogue->EndDialogue();
			}
		}
	}

	if (const UWorld* World = GetWorld())
	{
		if (UAmbientConversationSubsystem* Ambient = World->GetSubsystem<UAmbientConversationSubsystem>())
		{
			Ambient->UnregisterNPC(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

bool ANPCCharacter::CanInteract(AActor* Interactor, FText& OutReason) const
{
	if (bIsTalking)
	{
		OutReason = LOCTEXT("Busy", "Already talking.");
		return false;
	}

	const UGameInstance* GameInstance = GetGameInstance();
	const UDialogueSubsystem* Dialogue = GameInstance ? GameInstance->GetSubsystem<UDialogueSubsystem>() : nullptr;
	if (!Dialogue || !Dialogue->HasAnyTopic(this))
	{
		OutReason = LOCTEXT("NothingToSay", "Has nothing to say right now.");
		return false;
	}

	return true;
}

void ANPCCharacter::Interact(AActor* Interactor)
{
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (UDialogueSubsystem* Dialogue = GameInstance->GetSubsystem<UDialogueSubsystem>())
		{
			Dialogue->StartDialogue(this, Interactor);
		}
	}
}

FText ANPCCharacter::GetPrompt() const
{
	// The prompt tells apart an NPC that is busy chatting with another NPC.
	if (bInAmbientConversation)
	{
		return FText::Format(LOCTEXT("TalkBusy", "Talk to {0} (in conversation)"), DisplayName);
	}
	return FText::Format(LOCTEXT("Talk", "Talk to {0}"), DisplayName);
}

#undef LOCTEXT_NAMESPACE
