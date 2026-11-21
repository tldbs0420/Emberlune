#include "Save/SlotSaveStorage.h"
#include "Emberlune.h"
#include "Save/EmberSaveGame.h"
#include "Kismet/GameplayStatics.h"

void USlotSaveStorage::SaveAsync(UEmberSaveGame* Data, const FString& Slot, FOnSaveStorageDone OnDone)
{
	if (!Data || Slot.IsEmpty())
	{
		OnDone.ExecuteIfBound(false);
		return;
	}

	// 오브젝트 직렬화는 여기 게임 스레드에서 하고, 파일 쓰기만 작업 스레드에서 함.
	const FString TempSlot = Slot + TempSlotSuffix;
	UGameplayStatics::AsyncSaveGameToSlot(Data, TempSlot, UserIndex,
		FAsyncSaveGameToSlotDelegate::CreateUObject(this, &USlotSaveStorage::HandleTempSaved, Slot, OnDone));
}

void USlotSaveStorage::HandleTempSaved(const FString& TempSlot, const int32 InUserIndex, bool bSuccess, FString FinalSlot, FOnSaveStorageDone OnDone)
{
	bool bResult = false;

	if (bSuccess)
	{
		// 완전히 쓰인 것이 확인된 바이트로만 실제 슬롯을 교체함.
		TArray<uint8> Bytes;
		if (UGameplayStatics::LoadDataFromSlot(Bytes, TempSlot, InUserIndex) && Bytes.Num() > 0)
		{
			bResult = UGameplayStatics::SaveDataToSlot(Bytes, FinalSlot, InUserIndex);
		}
	}

	if (bResult)
	{
		UGameplayStatics::DeleteGameInSlot(TempSlot, InUserIndex);
	}
	else
	{
		// 임시 파일 쓰기가 실패해도 이전의 정상 파일(있다면)은 건드리지 않았음.
		UE_LOG(LogEmberlune, Warning, TEXT("[Save] Writing slot '%s' failed."), *FinalSlot);
	}

	OnDone.ExecuteIfBound(bResult);
}

UEmberSaveGame* USlotSaveStorage::Load(const FString& Slot)
{
	if (UGameplayStatics::DoesSaveGameExist(Slot, UserIndex))
	{
		if (UEmberSaveGame* Data = Cast<UEmberSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, UserIndex)))
		{
			return Data;
		}
	}

	// 실제 슬롯이 없거나 깨짐: 중단된 교체가 남긴 완전한 임시 파일은 아직 쓸 수 있음.
	const FString TempSlot = Slot + TempSlotSuffix;
	if (UGameplayStatics::DoesSaveGameExist(TempSlot, UserIndex))
	{
		return Cast<UEmberSaveGame>(UGameplayStatics::LoadGameFromSlot(TempSlot, UserIndex));
	}

	return nullptr;
}

bool USlotSaveStorage::Exists(const FString& Slot) const
{
	return UGameplayStatics::DoesSaveGameExist(Slot, UserIndex)
		|| UGameplayStatics::DoesSaveGameExist(Slot + TempSlotSuffix, UserIndex);
}
