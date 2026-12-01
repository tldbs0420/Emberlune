// Emberlune - Gameplay 계층. 마을 길 위의 한 점 (도로 그래프의 노드).
// 갈림길과 꺾이는 곳마다 하나씩 놓고 Links로 이웃 노드를 연결함 (한쪽만 연결해도 양방향).
// NPC는 먼 목적지로 갈 때 이 노드들을 따라 걸어서 건물 사이로 질러가지 않음 (URoadNetworkSubsystem).
// 에디터에서는 연결선이 노란 선으로 보임. 어디서든 길을 찾을 수 있게 항상 로드됨 (Is Spatially Loaded 꺼짐).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RoadNode.generated.h"

UCLASS()
class ARoadNode : public AActor
{
	GENERATED_BODY()

public:
	ARoadNode();

	const TArray<TObjectPtr<ARoadNode>>& GetLinks() const { return Links; }
	float GetHalfWidth() const { return HalfWidth; }

	virtual bool ShouldTickIfViewportsOnly() const override { return true; }
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** 길로 바로 이어진 이웃 노드. */
	UPROPERTY(EditInstanceOnly, Category = "Emberlune|Road")
	TArray<TObjectPtr<ARoadNode>> Links;

	/** 길 반폭(cm). NPC마다 이 범위 안에서 길 왼쪽/오른쪽으로 비켜 걸어서 한 줄로 서지 않음. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Road", meta = (ClampMin = "0"))
	float HalfWidth = 150.f;
};
