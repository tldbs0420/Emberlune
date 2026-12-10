// Emberlune - Service 계층 / MVC Model. 플레이어가 가진 아이템 개수를 관리함.
// 아이템 정의(이름, 설명, 아이콘)는 DT_Item에 있고 여기는 "무엇을 몇 개"만 들고 있음.
// 다른 기능과는 이벤트로만 연결됨: Event.Item.Grant를 받아 넣고, 넣은 뒤 Event.Item.Acquired를 발행함.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/GameEventSubsystem.h"
#include "Data/EmberDataRows.h"
#include "Save/SaveInterfaces.h"
#include "InventorySubsystem.generated.h"

/** 인벤토리 화면에 표시할 칸 하나. */
USTRUCT(BlueprintType)
struct FInventoryEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Inventory")
	FName ItemId;

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Inventory")
	int32 Count = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Inventory")
	FItemRow Item;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryChanged);

UCLASS()
class UInventorySubsystem : public UGameInstanceSubsystem, public ISaveParticipant
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 아이템을 넣고 Event.Item.Acquired를 발행함. DT_Item에 없는 아이템이면 false. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Inventory")
	bool AddItem(FName ItemId, int32 Count = 1);

	/** 가진 개수가 모자라면 아무것도 빼지 않고 false. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Inventory")
	bool RemoveItem(FName ItemId, int32 Count = 1);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Inventory")
	int32 GetCount(FName ItemId) const;

	/** 가진 아이템들. DT_Item의 행 순서대로. */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Inventory")
	TArray<FInventoryEntry> GetEntries() const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Inventory")
	bool GetItemRow(FName ItemId, FItemRow& OutRow) const;

	/** 모든 아이템을 지움 (새 게임). */
	void ResetAll();

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Inventory")
	FOnInventoryChanged OnInventoryChanged;

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

private:
	UFUNCTION()
	void HandleGrant(const FGameEvent& Event);

	/** 가진 만큼만 가져감 (모자라도 실패하지 않음). */
	UFUNCTION()
	void HandleRemove(const FGameEvent& Event);

	void LoadContent();

	/** DT_Item 내용 (행 이름 = ItemId)과 행 순서. */
	TMap<FName, FItemRow> ItemsById;
	TArray<FName> ItemOrder;

	/** 실행 중 상태: ItemId -> 개수. */
	TMap<FName, int32> Counts;
};
