#include "Interaction/PickupActor.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Core/EmberGameplayTags.h"
#include "Inventory/InventorySubsystem.h"

#define LOCTEXT_NAMESPACE "EmberInteraction"

APickupActor::APickupActor()
{
	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetupAttachment(RootComponent);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	InteractSphere->SetupAttachment(RootComponent);
	InteractSphere->InitSphereRadius(35.f);
	InteractSphere->SetRelativeLocation(FVector(0.f, 0.f, 25.f));
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractSphere->SetCollisionObjectType(ECC_WorldDynamic);
	InteractSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	bOneShot = true;
	EventTag = EmberTags::Event_Item_Grant;
	InteractionPrompt = LOCTEXT("PickupPrompt", "줍기");
}

FText APickupActor::GetInteractionName() const
{
	if (!InteractionName.IsEmpty())
	{
		return InteractionName;
	}

	// 표시용으로 아이템 정의만 읽음 (진행 상태는 건드리지 않음).
	const UGameInstance* GameInstance = GetGameInstance();
	const UInventorySubsystem* Inventory = GameInstance ? GameInstance->GetSubsystem<UInventorySubsystem>() : nullptr;
	FItemRow Row;
	if (Inventory && Inventory->GetItemRow(TargetId, Row))
	{
		return Count > 1 ? FText::Format(LOCTEXT("PickupNameCount", "{0} x{1}"), Row.DisplayName, Count) : Row.DisplayName;
	}
	return FText::FromName(TargetId);
}

void APickupActor::DoInteract(AActor* Interactor)
{
	if (!PickupSoundId.IsNone())
	{
		PlaySoundHere(PickupSoundId);
	}

	// 기본 클래스가 DoInteract 뒤에 bIsActivated를 켜므로 여기서 바로 숨김.
	bIsActivated = true;
	UpdateVisibility();
}

void APickupActor::ApplyState(const FObjectStateRecord& Record)
{
	Super::ApplyState(Record);
	UpdateVisibility();
}

void APickupActor::UpdateVisibility()
{
	SetActorHiddenInGame(bIsActivated);
	SetActorEnableCollision(!bIsActivated);
}

#undef LOCTEXT_NAMESPACE
