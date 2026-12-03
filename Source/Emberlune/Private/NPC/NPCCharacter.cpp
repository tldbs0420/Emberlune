#include "NPC/NPCCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationInvokerComponent.h"
#include "Audio/FootstepComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Emberlune.h"
#include "Core/EmberDataSettings.h"
#include "Data/EmberDataRows.h"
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

	// 경로 방향으로, 대화 중에는 포커스 액터 쪽으로 부드럽게 돌아섬.
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = false;
	MoveComp->bUseControllerDesiredRotation = true;
	MoveComp->RotationRate = FRotator(0.f, 360.f, 0.f);
	MoveComp->MaxWalkSpeed = 150.f;

	ScheduleComponent = CreateDefaultSubobject<UNPCScheduleComponent>(TEXT("ScheduleComponent"));

	// 로드된 NPC마다 자기가 걸을 내비메시를 만듦 (반경 cm: 60 m 이내 생성, 80 m 밖은 제거).
	NavigationInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavigationInvoker"));
	NavigationInvoker->SetGenerationRadii(6000.f, 8000.f);

	FootstepComponent = CreateDefaultSubobject<UFootstepComponent>(TEXT("FootstepComponent"));

	DisplayName = LOCTEXT("DefaultName", "Villager");
	TalkPrompt = LOCTEXT("Talk", "Talk");
	TalkBusyPrompt = LOCTEXT("TalkBusy", "Talk (in conversation)");
}

void ANPCCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyNPCData();
}

void ANPCCharacter::ApplyNPCData()
{
	const UDataTable* Table = UEmberDataSettings::Get()->NPCTable.LoadSynchronous();
	const FNPCRow* Row = (Table && !NPCId.IsNone()) ? Table->FindRow<FNPCRow>(NPCId, TEXT("NPC"), false) : nullptr;
	if (!Row)
	{
		return;
	}

	if (!Row->DisplayName.IsEmpty())
	{
		DisplayName = Row->DisplayName;
	}
	DialogueId = Row->DialogueId;

	USkeletalMeshComponent* MeshComp = GetMesh();
	if (USkeletalMesh* RowMesh = Row->Mesh.LoadSynchronous())
	{
		if (MeshComp->GetSkeletalMeshAsset() != RowMesh)
		{
			MeshComp->SetSkeletalMesh(RowMesh);
		}
	}
	if (UClass* RowAnimClass = Row->AnimClass.LoadSynchronous())
	{
		if (MeshComp->GetAnimClass() != RowAnimClass)
		{
			MeshComp->SetAnimInstanceClass(RowAnimClass);
		}
	}
}

void ANPCCharacter::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->MaxWalkSpeed *= 1.f + FMath::FRandRange(-WalkSpeedVariation, WalkSpeedVariation);

	const UDataTable* Table = UEmberDataSettings::Get()->NPCTable.LoadSynchronous();
	if (Table && !NPCId.IsNone() && !Table->FindRow<FNPCRow>(NPCId, TEXT("NPC"), false))
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Data] NPC '%s' has no row in the NPC table."), *NPCId.ToString());
	}

	if (UAmbientConversationSubsystem* Ambient = GetWorld()->GetSubsystem<UAmbientConversationSubsystem>())
	{
		Ambient->RegisterNPC(this);
	}
}

void ANPCCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 월드에서 빠질 때(셀 언로드) 대화나 NPC 간 대화가 걸린 채로 남으면 안 됨.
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
		// 이미 플레이어와 대화 중: 이유가 없으므로 대화 중에는 프롬프트를 표시하지 않음.
		OutReason = FText::GetEmpty();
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
	// 다른 NPC와 이야기 중인 NPC는 프롬프트로 구분함.
	// 이름은 별도 줄에 표시함 (GetInteractionName).
	return bInAmbientConversation ? TalkBusyPrompt : TalkPrompt;
}

#undef LOCTEXT_NAMESPACE
