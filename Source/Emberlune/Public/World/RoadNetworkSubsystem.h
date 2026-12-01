// Emberlune - Service 계층. 마을 도로 그래프 (ARoadNode들)에서 길을 따라가는 경로를 찾음.
// NPC 이동 Task가 "출발지 근처 노드 → 길 → 목적지 근처 노드" 순서의 지점 목록을 받아 걸어감.
// NavMesh 최단 경로는 건물 사이 풀밭으로 질러가므로, 먼 이동은 이 경로를 먼저 따름.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RoadNetworkSubsystem.generated.h"

class ARoadNode;

UCLASS()
class URoadNetworkSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void RegisterNode(ARoadNode* Node);
	void UnregisterNode(ARoadNode* Node);

	/**
	 * From에서 To까지 길을 따라가는 지점 목록 (마지막 To는 포함하지 않음).
	 * LateralOffset(-1 ~ 1)만큼 각 노드에서 길 반폭 안쪽으로 좌우로 비킴 → NPC마다 다른 줄로 걸음.
	 * 근처에 노드가 없거나, 출발/도착 노드가 같거나, 길이 직선보다 MaxDetourRatio배 넘게 길면 false.
	 */
	bool FindRoute(const FVector& From, const FVector& To, float LateralOffset, TArray<FVector>& OutPoints,
		float MaxNodeDistance = 3000.f, float MaxDetourRatio = 2.5f) const;

private:
	const ARoadNode* FindNearestNode(const FVector& Location, float MaxDistance) const;

	/** A*. 링크는 한쪽만 걸려 있어도 양방향으로 취급함. */
	bool FindNodePath(const ARoadNode* Start, const ARoadNode* Goal, TArray<const ARoadNode*>& OutPath) const;

	void RebuildAdjacency() const;

	TArray<TWeakObjectPtr<ARoadNode>> Nodes;

	mutable TMap<const ARoadNode*, TArray<const ARoadNode*>> Adjacency;
	mutable bool bAdjacencyDirty = true;
};
