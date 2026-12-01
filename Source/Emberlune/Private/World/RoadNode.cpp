#include "World/RoadNode.h"
#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "World/RoadNetworkSubsystem.h"

ARoadNode::ARoadNode()
{
	// 에디터 뷰포트에서 연결선을 그릴 때만 틱함 (게임에서는 BeginPlay에서 끔).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

#if WITH_EDITORONLY_DATA
	if (UBillboardComponent* Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite")))
	{
		Sprite->SetupAttachment(RootComponent);
		Sprite->SetRelativeLocation(FVector(0.f, 0.f, 100.f));
	}

	// 도로 그래프는 맵 전체에서 쓰므로 World Partition 셀과 상관없이 항상 로드.
	bIsSpatiallyLoaded = false;
#endif
}

void ARoadNode::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(false);

	if (URoadNetworkSubsystem* Roads = GetWorld()->GetSubsystem<URoadNetworkSubsystem>())
	{
		Roads->RegisterNode(this);
	}
}

void ARoadNode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (URoadNetworkSubsystem* Roads = GetWorld()->GetSubsystem<URoadNetworkSubsystem>())
	{
		Roads->UnregisterNode(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ARoadNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	if (!World || World->IsGameWorld())
	{
		return;
	}

	const FVector From = GetActorLocation() + FVector(0.f, 0.f, 50.f);
	for (const ARoadNode* Other : Links)
	{
		if (Other)
		{
			DrawDebugLine(World, From, Other->GetActorLocation() + FVector(0.f, 0.f, 50.f), FColor::Yellow, false, -1.f, 0, 8.f);
		}
	}
	DrawDebugCircle(World, From, HalfWidth, 16, FColor::Orange, false, -1.f, 0, 4.f, FVector::XAxisVector, FVector::YAxisVector, false);
#endif
}
