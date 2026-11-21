#include "Interaction/InteractionComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FText UInteractionComponent::GetInteractionName(const AActor* Target)
{
	const IInteractable* Interactable = Cast<IInteractable>(Target);
	return Interactable ? Interactable->GetInteractionName() : FText::GetEmpty();
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	GetWorld()->GetTimerManager().SetTimer(UpdateTimer, this, &UInteractionComponent::UpdateFocus, UpdateInterval, true);
}

void UInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimer);
	}

	Super::EndPlay(EndPlayReason);
}

void UInteractionComponent::GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (const AController* Controller = Pawn ? Pawn->GetController() : nullptr)
	{
		// 플레이어라면 카메라(1인칭/3인칭) 시점이라 포커스가 마우스 시선을 따라감.
		Controller->GetPlayerViewPoint(OutLocation, OutRotation);
		return;
	}

	GetOwner()->GetActorEyesViewPoint(OutLocation, OutRotation);
}

bool UInteractionComponent::HasLineOfSight(const FVector& ViewLocation, const AActor* Target, const FVector& TargetPoint) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EmberInteractionSight), false, GetOwner());
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, TargetPoint, ECC_Visibility, Params))
	{
		return true;
	}
	return Hit.GetActor() == Target;
}

AActor* UInteractionComponent::GetFocusedActor() const
{
	return Cast<AActor>(FocusedTarget.GetObject());
}

void UInteractionComponent::UpdateFocus()
{
	AActor* OwnerActor = GetOwner();
	UWorld* World = GetWorld();
	if (!OwnerActor || !World)
	{
		return;
	}

	const FVector Origin = OwnerActor->GetActorLocation();

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EmberInteractionFocus), false, OwnerActor);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects),
		FCollisionShape::MakeSphere(TraceRadius), Params);

	FVector ViewLocation;
	FRotator ViewRotation;
	GetViewPoint(ViewLocation, ViewRotation);
	const FVector ViewDir = ViewRotation.Vector();
	const double MaxDistSq = FMath::Square(static_cast<double>(MaxDistance));

	// 화면 중앙 레이는 소유자 너머까지 닿아야 함 (3인칭 카메라는 캐릭터 뒤에 있음).
	const double RayLength = FVector::Dist(ViewLocation, Origin) + MaxDistance + TraceRadius;
	const FVector RayEnd = ViewLocation + ViewDir * RayLength;

	// 1) 정밀: 화면 중앙 레이가 대상의 충돌체에 맞음. 가장 가까운 것이 선택됨.
	// 2) 얇은 물체용 보정: 대상 중심이 시야 중앙에서 MaxAimAngle 이내.
	AActor* BestActor = nullptr;
	double BestHitDist = TNumericLimits<double>::Max();
	AActor* FallbackActor = nullptr;
	double FallbackDot = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(MaxAimAngle)));

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		UPrimitiveComponent* Component = Overlap.GetComponent();
		if (!Candidate || !Component || !Candidate->Implements<UInteractable>())
		{
			continue;
		}

		if (FVector::DistSquared(Origin, Candidate->GetActorLocation()) > MaxDistSq)
		{
			continue;
		}

		FHitResult Hit;
		FCollisionQueryParams ComponentParams(SCENE_QUERY_STAT(EmberInteractionAim), true);
		if (Component->LineTraceComponent(Hit, ViewLocation, RayEnd, ComponentParams))
		{
			if (Hit.Distance < BestHitDist
				&& (!bRequireLineOfSight || HasLineOfSight(ViewLocation, Candidate, Hit.ImpactPoint)))
			{
				BestHitDist = Hit.Distance;
				BestActor = Candidate;
			}
			continue;
		}

		// 컴포넌트 중심을 겨눔 (문은 원점이 경첩에 있을 수 있음).
		const FVector TargetPoint = Component->Bounds.Origin;
		const double Dot = FVector::DotProduct(ViewDir, (TargetPoint - ViewLocation).GetSafeNormal());
		if (Dot >= FallbackDot && (!bRequireLineOfSight || HasLineOfSight(ViewLocation, Candidate, TargetPoint)))
		{
			FallbackDot = Dot;
			FallbackActor = Candidate;
		}
	}

	if (!BestActor)
	{
		BestActor = FallbackActor;
	}

	FText Prompt;
	bool bCanInteract = false;
	if (BestActor)
	{
		if (const IInteractable* Interactable = Cast<IInteractable>(BestActor))
		{
			FText Reason;
			bCanInteract = Interactable->CanInteract(OwnerActor, Reason);
			// 사용할 수 없으면 프롬프트 대신 이유를 보여 줌.
			Prompt = bCanInteract ? Interactable->GetPrompt() : Reason;

			// 이유 없이 사용 불가면 "프롬프트 숨김" (예: 대화 중인 NPC).
			if (!bCanInteract && Reason.IsEmpty())
			{
				BestActor = nullptr;
				Prompt = FText::GetEmpty();
			}
		}
	}

	const FString PromptString = Prompt.ToString();
	if (BestActor == GetFocusedActor() && PromptString == LastPrompt && bCanInteract == bLastCanInteract)
	{
		return;
	}

	FocusedTarget = TScriptInterface<IInteractable>(BestActor);
	LastPrompt = PromptString;
	bLastCanInteract = bCanInteract;

	OnFocusChanged.Broadcast(BestActor, Prompt, bCanInteract);
}

bool UInteractionComponent::TryInteract()
{
	// 조금 전에 포커스된 것이 아니라 지금 범위 안에 있는 것을 사용함.
	UpdateFocus();

	AActor* Target = GetFocusedActor();
	IInteractable* Interactable = Cast<IInteractable>(Target);
	if (!IsValid(Target) || !Interactable)
	{
		return false;
	}

	FText Reason;
	if (!Interactable->CanInteract(GetOwner(), Reason))
	{
		if (!Reason.IsEmpty())
		{
			OnInteractFailed.Broadcast(Reason);
		}
		return false;
	}

	Interactable->Interact(GetOwner());

	// 프롬프트가 바뀌었을 수 있음 (문 열림/닫힘, 1회용 사용 완료).
	UpdateFocus();
	return true;
}
