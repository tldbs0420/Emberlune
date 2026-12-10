#include "Inventory/InventorySubsystem.h"
#include "Emberlune.h"
#include "Engine/DataTable.h"
#include "Core/EmberDataSettings.h"
#include "Core/EmberGameplayTags.h"
#include "Save/EmberSaveGame.h"
#include "Save/SaveSubsystem.h"

void UInventorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (USaveSubsystem* Save = Collection.InitializeDependency<USaveSubsystem>())
	{
		Save->RegisterParticipant(this);
	}

	if (UGameEventSubsystem* Events = Collection.InitializeDependency<UGameEventSubsystem>())
	{
		FGameEventListener Listener;
		Listener.BindDynamic(this, &UInventorySubsystem::HandleGrant);
		Events->Subscribe(EmberTags::Event_Item_Grant, Listener);

		FGameEventListener RemoveListener;
		RemoveListener.BindDynamic(this, &UInventorySubsystem::HandleRemove);
		Events->Subscribe(EmberTags::Event_Item_Remove, RemoveListener);
	}

	LoadContent();
}

void UInventorySubsystem::LoadContent()
{
	ItemsById.Reset();
	ItemOrder.Reset();

	const UDataTable* ItemTable = UEmberDataSettings::Get()->ItemTable.LoadSynchronous();
	if (!ItemTable)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Inventory] Item table is not set in Project Settings > Game > Emberlune."));
		return;
	}

	ItemTable->ForeachRow<FItemRow>(TEXT("Item"), [this](const FName& Key, const FItemRow& Row)
	{
		ItemsById.Add(Key, Row);
		ItemOrder.Add(Key);
	});

	UE_LOG(LogEmberlune, Log, TEXT("[Inventory] Loaded %d items."), ItemsById.Num());
}

void UInventorySubsystem::HandleGrant(const FGameEvent& Event)
{
	AddItem(Event.TargetId, Event.Count);
}

void UInventorySubsystem::HandleRemove(const FGameEvent& Event)
{
	RemoveItem(Event.TargetId, FMath::Min(Event.Count, GetCount(Event.TargetId)));
}

bool UInventorySubsystem::AddItem(FName ItemId, int32 Count)
{
	if (Count <= 0)
	{
		return false;
	}
	if (!ItemsById.Contains(ItemId))
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Data] Unknown ItemId '%s' (not in DT_Item)."), *ItemId.ToString());
		return false;
	}

	Counts.FindOrAdd(ItemId) += Count;
	OnInventoryChanged.Broadcast();

	// 퀘스트(아이템 모으기 목표)나 UI 알림이 받음. 인벤토리는 누가 받는지 모름.
	if (UGameEventSubsystem* Events = GetGameInstance()->GetSubsystem<UGameEventSubsystem>())
	{
		Events->Publish(FGameEvent(EmberTags::Event_Item_Acquired, ItemId, nullptr, Count));
	}
	return true;
}

bool UInventorySubsystem::RemoveItem(FName ItemId, int32 Count)
{
	int32* Have = Counts.Find(ItemId);
	if (Count <= 0 || !Have || *Have < Count)
	{
		return false;
	}

	*Have -= Count;
	if (*Have == 0)
	{
		Counts.Remove(ItemId);
	}
	OnInventoryChanged.Broadcast();
	return true;
}

int32 UInventorySubsystem::GetCount(FName ItemId) const
{
	const int32* Have = Counts.Find(ItemId);
	return Have ? *Have : 0;
}

TArray<FInventoryEntry> UInventorySubsystem::GetEntries() const
{
	TArray<FInventoryEntry> Entries;
	for (const FName& ItemId : ItemOrder)
	{
		const int32 Count = GetCount(ItemId);
		if (Count > 0)
		{
			FInventoryEntry& Entry = Entries.AddDefaulted_GetRef();
			Entry.ItemId = ItemId;
			Entry.Count = Count;
			Entry.Item = ItemsById.FindChecked(ItemId);
		}
	}
	return Entries;
}

bool UInventorySubsystem::GetItemRow(FName ItemId, FItemRow& OutRow) const
{
	if (const FItemRow* Row = ItemsById.Find(ItemId))
	{
		OutRow = *Row;
		return true;
	}
	return false;
}

void UInventorySubsystem::ResetAll()
{
	Counts.Reset();
	OnInventoryChanged.Broadcast();
}

void UInventorySubsystem::WriteTo(UEmberSaveGame& Out)
{
	Out.Items = Counts;
}

void UInventorySubsystem::ReadFrom(const UEmberSaveGame& In)
{
	Counts.Reset();
	for (const TPair<FName, int32>& Pair : In.Items)
	{
		// 표에서 빠진 아이템은 버림.
		if (Pair.Value > 0 && ItemsById.Contains(Pair.Key))
		{
			Counts.Add(Pair.Key, Pair.Value);
		}
	}
	OnInventoryChanged.Broadcast();
}
