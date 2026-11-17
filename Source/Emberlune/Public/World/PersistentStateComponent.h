// Emberlune - Gameplay layer. Gives its owner a stable id and keeps the owner's state in UWorldStateSubsystem
// so the state survives World Partition cell unloading and save/load (Memento).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/EmberTypes.h"
#include "PersistentStateComponent.generated.h"

DECLARE_DELEGATE_RetVal(FObjectStateRecord, FCaptureStateDelegate);
DECLARE_DELEGATE_OneParam(FApplyStateDelegate, const FObjectStateRecord&);

UCLASS(ClassGroup = (Ember), meta = (BlueprintSpawnableComponent))
class UPersistentStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPersistentStateComponent();

	/** Asks the owner for its current state. */
	FObjectStateRecord CaptureState() const;

	/** Pushes a stored state onto the owner. */
	void ApplyState(const FObjectStateRecord& Record);

	/** Captures the owner's state and records it in the world state. Call after every change. */
	void CommitState();

	const FGuid& GetPersistentId() const { return PersistentId; }
	bool WasRestored() const { return bRestored; }

	/** Bound by the owning actor. */
	FCaptureStateDelegate OnCapture;
	FApplyStateDelegate OnApply;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnRegister() override;
	virtual void PostDuplicate(bool bDuplicateForPIE) override;
#if WITH_EDITOR
	virtual void PostEditImport() override;
#endif

private:
	/** Unique per placed instance. Generated in the editor; must never change after shipping a save. */
	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Persistence")
	FGuid PersistentId;

	/** True once a stored state has been applied to the owner. */
	UPROPERTY(Transient)
	bool bRestored = false;
};
