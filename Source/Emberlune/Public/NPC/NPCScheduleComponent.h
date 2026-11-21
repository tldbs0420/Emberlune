// Emberlune - Gameplay 계층. NPC 블랙보드의 지식 소스: 현재 월드 시간에 맞는 일정 행을 골라
// 목적지/활동을 씀. 월드 시간을 구독함 (Observer).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Data/EmberDataRows.h"
#include "NPCScheduleComponent.generated.h"

class UDataTable;

UCLASS(ClassGroup = (Ember), meta = (BlueprintSpawnableComponent))
class UNPCScheduleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNPCScheduleComponent();

	/** 현재 시각에 맞는 항목을 골라 AI 컨트롤러에 넘김.
	 *  시간이 바뀔 때마다, 대화 후, 영역 재진입 시, 불러온 뒤에 호출됨. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|NPC")
	void ApplyCurrentSchedule();

	bool HasCurrentEntry() const { return bHasEntry; }
	const FNPCScheduleRow& GetCurrentEntry() const { return CurrentEntry; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleHourChanged(int32 Hour);

	bool FindEntry(FName NPCId, float Hour, FNPCScheduleRow& OutEntry) const;

	/** DT_NPCSchedule. 비어 있으면 프로젝트 설정의 표를 씀. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Schedule")
	TObjectPtr<UDataTable> ScheduleTable;

	UPROPERTY(Transient)
	FNPCScheduleRow CurrentEntry;

	bool bHasEntry = false;
};
