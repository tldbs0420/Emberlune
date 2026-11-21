// Emberlune - Gameplay 계층. 소유자에게 고정 id를 주고 소유자의 상태를 UWorldStateSubsystem에 보관해
// World Partition 셀 언로드와 저장/불러오기를 넘어 상태가 유지되게 함 (Memento).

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

	/** 소유자에게 현재 상태를 물음. */
	FObjectStateRecord CaptureState() const;

	/** 저장된 상태를 소유자에게 적용함. */
	void ApplyState(const FObjectStateRecord& Record);

	/** 소유자의 상태를 캡처해 월드 상태에 기록함. 바뀔 때마다 호출할 것. */
	void CommitState();

	const FGuid& GetPersistentId() const { return PersistentId; }
	bool WasRestored() const { return bRestored; }

	/** 소유 액터가 바인딩함. */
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
	/** 배치된 인스턴스마다 고유함. 에디터에서 생성되며 저장 파일이 나간 뒤에는 바꾸면 안 됨. */
	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Persistence")
	FGuid PersistentId;

	/** 저장된 상태가 소유자에게 적용되면 true. */
	UPROPERTY(Transient)
	bool bRestored = false;
};
