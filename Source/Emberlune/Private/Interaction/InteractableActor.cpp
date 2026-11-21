#include "Interaction/InteractableActor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Core/EmberConditions.h"
#include "Core/EmberGameplayTags.h"
#include "Core/GameEventSubsystem.h"
#include "World/PersistentStateComponent.h"

#define LOCTEXT_NAMESPACE "EmberInteraction"

// ---------------------------------------------------------------- AInteractableActor

AInteractableActor::AInteractableActor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	StateComponent = CreateDefaultSubobject<UPersistentStateComponent>(TEXT("StateComponent"));

	EventTag = EmberTags::Event_Interact;
	InteractionPrompt = LOCTEXT("DefaultPrompt", "Use");
	ConditionFailedText = LOCTEXT("ConditionFailed", "You can't use this yet.");
}

void AInteractableActor::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// BeginPlay 전에 바인딩해서, 컴포넌트가 등록되자마자 저장된 상태를 적용할 수 있게 함.
	StateComponent->OnCapture.BindUObject(this, &AInteractableActor::CaptureState);
	StateComponent->OnApply.BindUObject(this, &AInteractableActor::ApplyState);
}

bool AInteractableActor::CanInteract(AActor* Interactor, FText& OutReason) const
{
	if (bOneShot && bIsActivated)
	{
		OutReason = LOCTEXT("AlreadyUsed", "Already used.");
		return false;
	}

	if (!RequiredCondition.IsEmpty() && !FEmberConditions::Evaluate(GetGameInstance(), RequiredCondition))
	{
		OutReason = ConditionFailedText;
		return false;
	}

	return true;
}

void AInteractableActor::Interact(AActor* Interactor)
{
	FText Reason;
	if (!CanInteract(Interactor, Reason))
	{
		return;
	}

	DoInteract(Interactor);

	if (bOneShot)
	{
		// 같은 결과가 두 번 적용되지 않음.
		bIsActivated = true;
	}

	CommitState();
	PublishEvent(Interactor);
}

FText AInteractableActor::GetPrompt() const
{
	return InteractionPrompt;
}

FObjectStateRecord AInteractableActor::CaptureState() const
{
	FObjectStateRecord Record;
	Record.bIsActivated = bIsActivated;
	return Record;
}

void AInteractableActor::ApplyState(const FObjectStateRecord& Record)
{
	bIsActivated = Record.bIsActivated;
}

void AInteractableActor::CommitState()
{
	StateComponent->CommitState();
}

void AInteractableActor::PublishEvent(AActor* Interactor)
{
	if (!EventTag.IsValid())
	{
		return;
	}

	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (UGameEventSubsystem* Events = GameInstance->GetSubsystem<UGameEventSubsystem>())
		{
			Events->Publish(FGameEvent(EventTag, TargetId, Interactor));
		}
	}
}

// ---------------------------------------------------------------- ADoorActor

ADoorActor::ADoorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(RootComponent);

	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	DoorMesh->SetupAttachment(Hinge);

	InteractionPrompt = LOCTEXT("DoorPrompt", "Open / Close");
}

void ADoorActor::DoInteract(AActor* Interactor)
{
	SetOpen(!bOpen, false);
}

void ADoorActor::ReceiveActivation(AActor* Source)
{
	SetOpen(!bOpen, false);
	CommitState();
}

void ADoorActor::SetOpen(bool bInOpen, bool bInstant)
{
	bOpen = bInOpen;
	bIsActivated = bOpen;

	if (bInstant)
	{
		CurrentAngle = bOpen ? OpenAngle : 0.f;
		Hinge->SetRelativeRotation(FRotator(0.f, CurrentAngle, 0.f));
		SetActorTickEnabled(false);
	}
	else
	{
		SetActorTickEnabled(true);
	}
}

void ADoorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float TargetAngle = bOpen ? OpenAngle : 0.f;
	CurrentAngle = FMath::FInterpConstantTo(CurrentAngle, TargetAngle, DeltaSeconds, OpenSpeed);
	Hinge->SetRelativeRotation(FRotator(0.f, CurrentAngle, 0.f));

	if (FMath::IsNearlyEqual(CurrentAngle, TargetAngle))
	{
		SetActorTickEnabled(false);
	}
}

FObjectStateRecord ADoorActor::CaptureState() const
{
	FObjectStateRecord Record = Super::CaptureState();
	Record.StateValue = bOpen ? 1 : 0;
	return Record;
}

void ADoorActor::ApplyState(const FObjectStateRecord& Record)
{
	Super::ApplyState(Record);

	// 복원된 문은 애니메이션 없이 최종 자세로 나타남.
	SetOpen(Record.StateValue != 0, true);
}

// ---------------------------------------------------------------- AButtonActor

AButtonActor::AButtonActor()
{
	ButtonMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ButtonMesh"));
	ButtonMesh->SetupAttachment(RootComponent);

	InteractionPrompt = LOCTEXT("ButtonPrompt", "Press");
}

void AButtonActor::DoInteract(AActor* Interactor)
{
	bIsActivated = true;

	// 버튼은 퀘스트나 UI를 모름: 상태만 바꾸고, 이벤트 발행은 부모 클래스가 함.
	for (AActor* Target : LinkedTargets)
	{
		if (AInteractableActor* Interactable = Cast<AInteractableActor>(Target))
		{
			Interactable->ReceiveActivation(this);
		}
	}
}

#undef LOCTEXT_NAMESPACE
