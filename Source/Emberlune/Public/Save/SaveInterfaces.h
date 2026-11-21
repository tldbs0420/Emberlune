// Emberlune - 저장 기능의 계약.
//  ISaveParticipant: 저장 데이터를 가진 오브젝트가 자기 값을 직접 쓰고 읽음 (Information Expert, Memento).
//  ISaveStorage:     데이터가 디스크에 어떻게 가는지 감춤 (DIP, Protected Variations).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SaveInterfaces.generated.h"

class UEmberSaveGame;

/** 쓰기가 성공적으로 끝나면 true로 호출됨. */
DECLARE_DELEGATE_OneParam(FOnSaveStorageDone, bool /*bSuccess*/);

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class USaveParticipant : public UInterface
{
	GENERATED_BODY()
};

class ISaveParticipant
{
	GENERATED_BODY()

public:
	virtual void WriteTo(UEmberSaveGame& Out) = 0;
	virtual void ReadFrom(const UEmberSaveGame& In) = 0;
};

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class USaveStorage : public UInterface
{
	GENERATED_BODY()
};

class ISaveStorage
{
	GENERATED_BODY()

public:
	virtual void SaveAsync(UEmberSaveGame* Data, const FString& Slot, FOnSaveStorageDone OnDone) = 0;

	/** 슬롯이 없거나 읽을 수 없으면 nullptr을 반환함. */
	virtual UEmberSaveGame* Load(const FString& Slot) = 0;

	virtual bool Exists(const FString& Slot) const = 0;
};
