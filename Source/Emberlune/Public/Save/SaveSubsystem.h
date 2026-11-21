// Emberlune - Service 계층. 저장 기능의 Facade: 참여자들에게서 데이터를 모으고 복원함.
// 파일 처리는 ISaveStorage에 맡김.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/WeakInterfacePtr.h"
#include "Save/SaveInterfaces.h"
#include "SaveSubsystem.generated.h"

class UEmberSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSaveFinished, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLoadFinished, bool, bSuccess, const FText&, Message);

UCLASS()
class USaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 비동기 저장을 시작함. 이미 저장 중이면 false를 반환함. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Save")
	bool SaveGame(const FString& Slot);

	/** 슬롯에서 모든 참여자를 복원함. 파일이 없거나, 깨졌거나, 너무 새 버전이면 아무것도 적용하지 않음. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Save")
	bool LoadGame(const FString& Slot);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Save")
	bool HasSave(const FString& Slot) const;

	/** 프로젝트 설정의 퀵 세이브 / 이어하기 슬롯이 있으면 true (타이틀 화면 "이어하기"). */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Save")
	bool HasDefaultSave() const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Save")
	bool IsSaving() const { return bIsSaving; }

	/**
	 * 레벨 전환을 넘는 "이어하기": 메뉴가 슬롯을 예약하고 이동하면 다음 월드의 게임 모드가
	 * 그것을 소비함. 이 서브시스템은 맵보다 오래 살아 있으므로 여기 둠 (GameInstance 수명).
	 */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Save")
	void SetLoadOnNextWorld(const FString& Slot) { LoadOnNextWorld = Slot; }

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Save")
	void ClearLoadOnNextWorld() { LoadOnNextWorld.Reset(); }

	/** 예약된 슬롯을 한 번 돌려주고 지움. 예약이 없으면 false (= 새 게임). */
	bool ConsumeLoadOnNextWorld(FString& OutSlot);

	/** Participant는 ISaveParticipant를 구현해야 함. */
	void RegisterParticipant(UObject* Participant);
	void UnregisterParticipant(UObject* Participant);

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Save")
	FOnSaveFinished OnSaveFinished;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Save")
	FOnLoadFinished OnLoadFinished;

private:
	void HandleSaveDone(bool bSuccess);
	void PruneParticipants();

	/** 이전 버전 저장 데이터를 변환하는 지점. 데이터를 쓸 수 없으면 false를 반환함. */
	bool MigrateSave(UEmberSaveGame& Data) const;

	UPROPERTY()
	TScriptInterface<ISaveStorage> Storage;

	/** 약한 참조: 맵과 함께 사라진 참여자는 건너뛰고 정리함. */
	TArray<TWeakInterfacePtr<ISaveParticipant>> Participants;

	bool bIsSaving = false;

	FString LoadOnNextWorld;

	int32 CurrentSaveVersion = 1;
};
