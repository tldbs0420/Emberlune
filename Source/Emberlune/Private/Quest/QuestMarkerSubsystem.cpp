#include "Quest/QuestMarkerSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Data/EmberDataRows.h"
#include "Interaction/InteractableActor.h"
#include "Interaction/PickupActor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Interaction/TravelDoor.h"
#include "NPC/NPCCharacter.h"
#include "Quest/QuestSubsystem.h"
#include "World/LocationMarker.h"

#define LOCTEXT_NAMESPACE "EmberCompass"

TArray<FCompassEntry> UQuestMarkerSubsystem::GetCompassEntries(const APlayerController* Player, float HalfRange) const
{
	TArray<FCompassEntry> Entries;
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	if (!Pawn || HalfRange <= 0.f)
	{
		return Entries;
	}

	const float ViewYaw = Player->GetControlRotation().Yaw;

	// X = 북, Y = 동 (ADayNightController와 같은 기준).
	const FText Cardinals[] = { LOCTEXT("North", "N"), LOCTEXT("East", "E"), LOCTEXT("South", "S"), LOCTEXT("West", "W") };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const float Position = FMath::FindDeltaAngleDegrees(ViewYaw, Index * 90.f) / HalfRange;
		if (FMath::Abs(Position) <= 1.f)
		{
			FCompassEntry& Entry = Entries.AddDefaulted_GetRef();
			Entry.Label = Cardinals[Index];
			Entry.Position = Position;
		}
	}

	const UQuestSubsystem* Quests = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UQuestSubsystem>() : nullptr;
	if (!Quests)
	{
		return Entries;
	}

	const FVector From = Pawn->GetActorLocation();
	for (const FName& QuestId : Quests->GetTrackedQuestIds())
	{
		FVector Location;
		FQuestRow Row;
		if (FindQuestLocation(QuestId, From, Location) && Quests->GetQuestRow(QuestId, Row))
		{
			const float Yaw = (Location - From).Rotation().Yaw;
			FCompassEntry& Entry = Entries.AddDefaulted_GetRef();
			Entry.QuestId = QuestId;
			Entry.Label = Row.Title;
			Entry.Position = FMath::Clamp(FMath::FindDeltaAngleDegrees(ViewYaw, Yaw) / HalfRange, -1.f, 1.f);
			Entry.DistanceMeters = FMath::RoundToInt(FVector::Dist(From, Location) / 100.f);
		}
	}
	return Entries;
}

bool UQuestMarkerSubsystem::FindQuestLocation(FName QuestId, const FVector& From, FVector& OutLocation) const
{
	const UQuestSubsystem* Quests = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UQuestSubsystem>() : nullptr;
	EQuestObjectiveType Type;
	FName TargetId;
	FName LastVisited;
	if (!Quests || !Quests->GetCurrentTarget(QuestId, Type, TargetId, LastVisited))
	{
		return false;
	}

	// 멀리 있는 레버처럼 아직 로드되지 않은 대상은 방금 끝낸 장소로 안내함 (마커는 항상 로드됨).
	if (!FindTarget(Type, TargetId, OutLocation) && !FindTarget(EQuestObjectiveType::VisitLocation, LastVisited, OutLocation))
	{
		return false;
	}

	OutLocation = RouteThroughDoors(From, OutLocation);
	return true;
}

bool UQuestMarkerSubsystem::FindTarget(EQuestObjectiveType Type, FName TargetId, FVector& OutLocation) const
{
	if (TargetId.IsNone())
	{
		return false;
	}

	if (Type == EQuestObjectiveType::VisitLocation)
	{
		if (const ALocationMarker* Marker = ALocationMarker::Find(this, TargetId))
		{
			OutLocation = Marker->GetActorLocation();
			return true;
		}
	}
	else if (Type == EQuestObjectiveType::Interact)
	{
		for (TActorIterator<AInteractableActor> It(GetWorld()); It; ++It)
		{
			if (It->GetTargetId() == TargetId)
			{
				OutLocation = It->GetActorLocation();
				return true;
			}
		}
	}
	else if (Type == EQuestObjectiveType::CollectItem)
	{
		// 아직 줍지 않은 것 중 플레이어에게 가장 가까운 것.
		const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		const FVector From = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
		double BestDistSq = TNumericLimits<double>::Max();
		for (TActorIterator<APickupActor> It(GetWorld()); It; ++It)
		{
			const double DistSq = FVector::DistSquared(From, It->GetActorLocation());
			if (It->GetTargetId() == TargetId && !It->IsActivated() && DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				OutLocation = It->GetActorLocation();
			}
		}
		return BestDistSq < TNumericLimits<double>::Max();
	}
	else
	{
		for (TActorIterator<ANPCCharacter> It(GetWorld()); It; ++It)
		{
			if (It->GetNPCId() == TargetId)
			{
				OutLocation = It->GetActorLocation();
				return true;
			}
		}
	}
	return false;
}

FVector UQuestMarkerSubsystem::RouteThroughDoors(const FVector& From, const FVector& Target) const
{
	// 문으로만 이어지는 공간은 지하에 있어 높이가 크게 다름. 그래서 높이 차이를 크게 쳐서 비교함.
	auto Cost = [](const FVector& A, const FVector& B) { return FVector::Dist2D(A, B) + FMath::Abs(A.Z - B.Z) * 10.f; };

	FVector Best = Target;
	float BestCost = Cost(From, Target);
	for (TActorIterator<ATravelDoor> It(GetWorld()); It; ++It)
	{
		if (const ATravelDoor* Destination = ATravelDoor::Find(this, It->GetDestinationDoorId()))
		{
			const float ThroughDoor = Cost(From, It->GetActorLocation()) + Cost(Destination->GetActorLocation(), Target);
			if (ThroughDoor < BestCost)
			{
				BestCost = ThroughDoor;
				Best = It->GetActorLocation();
			}
		}
	}
	return Best;
}

#undef LOCTEXT_NAMESPACE
