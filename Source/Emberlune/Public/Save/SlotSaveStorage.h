// Emberlune - Data 계층. 엔진의 비동기 저장 API를 쓰는 슬롯 파일 방식 ISaveStorage 구현.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Save/SaveInterfaces.h"
#include "SlotSaveStorage.generated.h"

UCLASS()
class USlotSaveStorage : public UObject, public ISaveStorage
{
	GENERATED_BODY()

public:
	//~ ISaveStorage
	virtual void SaveAsync(UEmberSaveGame* Data, const FString& Slot, FOnSaveStorageDone OnDone) override;
	virtual UEmberSaveGame* Load(const FString& Slot) override;
	virtual bool Exists(const FString& Slot) const override;

private:
	void HandleTempSaved(const FString& TempSlot, const int32 InUserIndex, bool bSuccess, FString FinalSlot, FOnSaveStorageDone OnDone);

	/** 데이터를 먼저 "<Slot><TempSlotSuffix>"에 쓰고, 성공했을 때만 실제 슬롯을 교체함. */
	UPROPERTY()
	FString TempSlotSuffix = TEXT("_tmp");

	UPROPERTY()
	int32 UserIndex = 0;
};
