// Emberlune - Gameplay layer. Knowledge source of the NPC blackboard: picks the schedule row for the
// current world time and writes the destination/activity. Subscribes to the world time (Observer).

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

	/** Selects the entry for the current time and hands it to the AI controller.
	 *  Called on every hour change, after a conversation, on region re-entry and after loading. */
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

	/** DT_NPCSchedule. Falls back to the table in the project settings when empty. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Schedule")
	TObjectPtr<UDataTable> ScheduleTable;

	UPROPERTY(Transient)
	FNPCScheduleRow CurrentEntry;

	bool bHasEntry = false;
};
