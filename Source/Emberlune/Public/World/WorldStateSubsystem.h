// Emberlune - Service 계층. 월드 상태의 Blackboard (공유 데이터 저장소):
// 언로드된 영역의 오브젝트를 포함해 모든 영속 오브젝트의 바뀐 상태를 id별로 보관함.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/EmberTypes.h"
#include "Save/SaveInterfaces.h"
#include "WorldStateSubsystem.generated.h"

class UPersistentStateComponent;

UCLASS()
class UWorldStateSubsystem : public UGameInstanceSubsystem, public ISaveParticipant
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 영속 오브젝트가 (다시) 로드될 때 호출됨. 저장된 기록이 있으면 적용함. */
	void Register(UPersistentStateComponent* Component);
	void Unregister(UPersistentStateComponent* Component);

	void Record(const FGuid& Id, const FObjectStateRecord& State);

	/** 오브젝트가 한 번도 바뀌지 않았으면 nullptr을 반환함. */
	const FObjectStateRecord* Find(const FGuid& Id) const;

	/** 모든 것을 잊음 (새 게임). 로드된 오브젝트는 기본 상태로 돌아감. */
	void ResetAll();

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

private:
	void ApplyToLiveComponents();

	/** 액터가 아니라 작은 구조체만 저장하므로 언로드된 영역은 메모리를 거의 쓰지 않음. */
	UPROPERTY()
	TMap<FGuid, FObjectStateRecord> Records;

	/** 현재 로드된 오브젝트들의 컴포넌트. */
	TMap<FGuid, TWeakObjectPtr<UPersistentStateComponent>> LiveComponents;
};
