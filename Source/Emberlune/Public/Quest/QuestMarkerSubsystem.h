// Emberlune - Service 계층. 표시 중인 퀘스트의 다음 목표가 월드 어디에 있는지 찾아 나침반(HUD)에 알려 줌.
// 퀘스트 정의(무엇을)와 월드 액터(어디에)를 잇는 역할만 하며, 화면은 WBP가 그림.
// 대상이 문 너머(예: 지하 사원)에 있으면 거기로 이어지는 문을 가리킴.

#pragma once

#include "CoreMinimal.h"
#include "Data/EmberDataRows.h"
#include "Subsystems/WorldSubsystem.h"
#include "QuestMarkerSubsystem.generated.h"

/** 나침반에 그릴 표시 하나. */
USTRUCT(BlueprintType)
struct FCompassEntry
{
	GENERATED_BODY()

	/** 퀘스트 표시면 그 퀘스트, 방위면 None. */
	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Compass")
	FName QuestId;

	/** 방위 글자(N, E, S, W) 또는 퀘스트 제목. */
	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Compass")
	FText Label;

	/** 나침반 안의 위치: -1 = 왼쪽 끝, 0 = 정면, 1 = 오른쪽 끝. 퀘스트 표시는 범위를 벗어나면 끝에 붙음. */
	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Compass")
	float Position = 0.f;

	/** 대상까지의 거리(m). 방위면 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Compass")
	int32 DistanceMeters = 0;
};

UCLASS()
class UQuestMarkerSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** 지금 시선 기준의 나침반. 방위(범위 안에 든 것만)가 먼저, 그다음 표시 중인 퀘스트. HalfRange는 정면에서 끝까지의 각도. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Compass")
	TArray<FCompassEntry> GetCompassEntries(const APlayerController* Player, float HalfRange = 90.f) const;

	/** 퀘스트의 다음 목표 위치. 찾을 수 없으면 false. */
	bool FindQuestLocation(FName QuestId, const FVector& From, FVector& OutLocation) const;

private:
	bool FindTarget(EQuestObjectiveType Type, FName TargetId, FVector& OutLocation) const;

	/** 대상이 문을 지나야 닿는 곳이면 그 문의 위치, 아니면 대상 그대로. */
	FVector RouteThroughDoors(const FVector& From, const FVector& Target) const;
};
