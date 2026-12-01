#include "World/RoadNetworkSubsystem.h"
#include "World/RoadNode.h"

void URoadNetworkSubsystem::RegisterNode(ARoadNode* Node)
{
	if (Node)
	{
		Nodes.AddUnique(Node);
		bAdjacencyDirty = true;
	}
}

void URoadNetworkSubsystem::UnregisterNode(ARoadNode* Node)
{
	Nodes.Remove(Node);
	bAdjacencyDirty = true;
}

void URoadNetworkSubsystem::RebuildAdjacency() const
{
	Adjacency.Reset();
	for (const TWeakObjectPtr<ARoadNode>& Weak : Nodes)
	{
		const ARoadNode* Node = Weak.Get();
		if (!Node)
		{
			continue;
		}
		Adjacency.FindOrAdd(Node);
		for (const ARoadNode* Other : Node->GetLinks())
		{
			if (Other && Other != Node)
			{
				Adjacency.FindOrAdd(Node).AddUnique(Other);
				Adjacency.FindOrAdd(Other).AddUnique(Node);
			}
		}
	}
	bAdjacencyDirty = false;
}

const ARoadNode* URoadNetworkSubsystem::FindNearestNode(const FVector& Location, float MaxDistance) const
{
	const ARoadNode* Best = nullptr;
	float BestDistSq = FMath::Square(MaxDistance);
	for (const TWeakObjectPtr<ARoadNode>& Weak : Nodes)
	{
		if (const ARoadNode* Node = Weak.Get())
		{
			const float DistSq = FVector::DistSquared2D(Node->GetActorLocation(), Location);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Node;
			}
		}
	}
	return Best;
}

bool URoadNetworkSubsystem::FindNodePath(const ARoadNode* Start, const ARoadNode* Goal, TArray<const ARoadNode*>& OutPath) const
{
	if (bAdjacencyDirty)
	{
		RebuildAdjacency();
	}

	const FVector GoalLocation = Goal->GetActorLocation();
	TMap<const ARoadNode*, float> Cost;
	TMap<const ARoadNode*, const ARoadNode*> CameFrom;
	TArray<const ARoadNode*> Open;
	TSet<const ARoadNode*> Closed;

	Cost.Add(Start, 0.f);
	Open.Add(Start);

	// 노드가 수십 개라 열린 목록은 단순 배열로 충분함.
	while (Open.Num() > 0)
	{
		int32 BestIndex = 0;
		float BestScore = TNumericLimits<float>::Max();
		for (int32 i = 0; i < Open.Num(); ++i)
		{
			const float Score = Cost[Open[i]] + FVector::Dist(Open[i]->GetActorLocation(), GoalLocation);
			if (Score < BestScore)
			{
				BestScore = Score;
				BestIndex = i;
			}
		}

		const ARoadNode* Current = Open[BestIndex];
		Open.RemoveAtSwap(BestIndex);
		if (Current == Goal)
		{
			OutPath.Reset();
			for (const ARoadNode* Node = Goal; Node; Node = CameFrom.FindRef(Node))
			{
				OutPath.Insert(Node, 0);
			}
			return true;
		}
		Closed.Add(Current);

		const TArray<const ARoadNode*>* Neighbors = Adjacency.Find(Current);
		if (!Neighbors)
		{
			continue;
		}
		for (const ARoadNode* Next : *Neighbors)
		{
			if (Closed.Contains(Next))
			{
				continue;
			}
			const float NewCost = Cost[Current] + FVector::Dist(Current->GetActorLocation(), Next->GetActorLocation());
			const float* OldCost = Cost.Find(Next);
			if (!OldCost || NewCost < *OldCost)
			{
				Cost.Add(Next, NewCost);
				CameFrom.Add(Next, Current);
				Open.AddUnique(Next);
			}
		}
	}
	return false;
}

bool URoadNetworkSubsystem::FindRoute(const FVector& From, const FVector& To, float LateralOffset, TArray<FVector>& OutPoints,
	float MaxNodeDistance, float MaxDetourRatio) const
{
	OutPoints.Reset();

	const ARoadNode* Entry = FindNearestNode(From, MaxNodeDistance);
	const ARoadNode* Exit = FindNearestNode(To, MaxNodeDistance);
	if (!Entry || !Exit || Entry == Exit)
	{
		return false;
	}

	TArray<const ARoadNode*> Path;
	if (!FindNodePath(Entry, Exit, Path))
	{
		return false;
	}

	// 이미 지나온 첫 노드, 목적지를 지나치는 마지막 노드는 건너뜀 (되돌아가지 않게).
	while (Path.Num() >= 2 && FVector::Dist2D(From, Path[1]->GetActorLocation())
		< FVector::Dist2D(Path[0]->GetActorLocation(), Path[1]->GetActorLocation()))
	{
		Path.RemoveAt(0);
	}
	while (Path.Num() >= 2 && FVector::Dist2D(To, Path[Path.Num() - 2]->GetActorLocation())
		< FVector::Dist2D(Path.Last()->GetActorLocation(), Path[Path.Num() - 2]->GetActorLocation()))
	{
		Path.Pop();
	}

	// 길로 돌아가는 게 직선보다 너무 길면 쓰지 않음.
	float Length = FVector::Dist2D(From, Path[0]->GetActorLocation()) + FVector::Dist2D(Path.Last()->GetActorLocation(), To);
	for (int32 i = 1; i < Path.Num(); ++i)
	{
		Length += FVector::Dist2D(Path[i - 1]->GetActorLocation(), Path[i]->GetActorLocation());
	}
	if (Length > FVector::Dist2D(From, To) * MaxDetourRatio)
	{
		return false;
	}

	const float Offset = FMath::Clamp(LateralOffset, -1.f, 1.f);
	for (int32 i = 0; i < Path.Num(); ++i)
	{
		const FVector Prev = i == 0 ? From : Path[i - 1]->GetActorLocation();
		const FVector Next = i == Path.Num() - 1 ? To : Path[i + 1]->GetActorLocation();
		const FVector Dir = (Next - Prev).GetSafeNormal2D();
		const FVector Right(-Dir.Y, Dir.X, 0.f);
		OutPoints.Add(Path[i]->GetActorLocation() + Right * Offset * Path[i]->GetHalfWidth());
	}
	return true;
}
