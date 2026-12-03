#include "Interaction/InteractableActor.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Audio/EmberSoundSubsystem.h"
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
	AlreadyUsedText = LOCTEXT("AlreadyUsed", "Already used.");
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
		OutReason = AlreadyUsedText;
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

void AInteractableActor::PlaySoundHere(FName SoundId) const
{
	const UGameInstance* GameInstance = GetGameInstance();
	if (UEmberSoundSubsystem* Sounds = GameInstance ? GameInstance->GetSubsystem<UEmberSoundSubsystem>() : nullptr)
	{
		Sounds->PlaySoundAt(SoundId, GetWorld(), GetActorLocation());
	}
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
		PlaySoundHere(bOpen ? EmberSounds::DoorOpen : EmberSounds::DoorClose);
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
	// 넘어가는 동안에만 틱함.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	ButtonMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ButtonMesh"));
	ButtonMesh->SetupAttachment(RootComponent);

	StatusLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("StatusLight"));
	StatusLight->SetupAttachment(RootComponent);
	StatusLight->SetRelativeLocation(FVector(0.f, 0.f, 160.f));
	StatusLight->IntensityUnits = ELightUnits::Candelas;
	StatusLight->SetAttenuationRadius(700.f);
	StatusLight->SetCastShadows(false);

	InteractionPrompt = LOCTEXT("ButtonPrompt", "Press");
}

void AButtonActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// 에디터에서도 bIsActivated에 맞는 자세로 보임.
	UpdateVisual(true);
}

void AButtonActor::DoInteract(AActor* Interactor)
{
	bIsActivated = true;
	UpdateVisual(false);
	PlaySoundHere(EmberSounds::LeverPull);

	// 버튼은 퀘스트나 UI를 모름: 상태만 바꾸고, 이벤트 발행은 부모 클래스가 함.
	for (AActor* Target : LinkedTargets)
	{
		if (AInteractableActor* Interactable = Cast<AInteractableActor>(Target))
		{
			Interactable->ReceiveActivation(this);
		}
	}
}

void AButtonActor::ApplyState(const FObjectStateRecord& Record)
{
	Super::ApplyState(Record);

	// 복원된 레버는 애니메이션 없이 최종 자세로 나타남 (새 게임이면 작동 전 자세로 돌아감).
	UpdateVisual(true);
}

void AButtonActor::UpdateVisual(bool bInstant)
{
	StatusLight->SetIntensity(StatusLightIntensity);
	StatusLight->SetVisibility(StatusLightIntensity > 0.f);
	StatusLight->SetLightColor(bIsActivated ? ActivatedLightColor : IdleLightColor);

	if (bInstant || MoveSeconds <= 0.f)
	{
		MoveAlpha = bIsActivated ? 1.f : 0.f;
		ApplyPose();
		SetActorTickEnabled(false);
	}
	else
	{
		SetActorTickEnabled(true);
	}
}

void AButtonActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float TargetAlpha = bIsActivated ? 1.f : 0.f;
	MoveAlpha = FMath::FInterpConstantTo(MoveAlpha, TargetAlpha, DeltaSeconds, 1.f / FMath::Max(MoveSeconds, KINDA_SMALL_NUMBER));
	ApplyPose();

	if (FMath::IsNearlyEqual(MoveAlpha, TargetAlpha))
	{
		SetActorTickEnabled(false);
	}
}

void AButtonActor::ApplyPose()
{
	// 무거운 레버처럼 천천히 움직이기 시작해서 천천히 멈춤.
	const float Eased = FMath::InterpEaseInOut(0.f, 1.f, MoveAlpha, 2.f);
	ButtonMesh->SetRelativeRotation(FQuat::Slerp(IdleRotation.Quaternion(), ActivatedRotation.Quaternion(), Eased));
}

#undef LOCTEXT_NAMESPACE
