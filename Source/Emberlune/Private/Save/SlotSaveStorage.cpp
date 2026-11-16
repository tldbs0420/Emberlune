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

	// The object is serialized on the game thread here; only the file write happens on a worker thread.
	const FString TempSlot = Slot + TempSlotSuffix;
	UGameplayStatics::AsyncSaveGameToSlot(Data, TempSlot, UserIndex,
		FAsyncSaveGameToSlotDelegate::CreateUObject(this, &USlotSaveStorage::HandleTempSaved, Slot, OnDone));
}

void USlotSaveStorage::HandleTempSaved(const FString& TempSlot, const int32 InUserIndex, bool bSuccess, FString FinalSlot, FOnSaveStorageDone OnDone)
{
	bool bResult = false;

	if (bSuccess)
	{
		// Replace the real slot only with bytes that are known to be completely written.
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
		// The previous good file (if any) was not touched when the temp write failed.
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

	// The real slot is missing or broken: a complete temp file left by an interrupted replace is still usable.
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
