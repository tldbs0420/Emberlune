// Emberlune - Data 계층. .sav 파일에 쓰는 데이터만 있음. 로직 없음.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Core/EmberTypes.h"
#include "EmberSaveGame.generated.h"

UCLASS()
class UEmberSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	int32 SaveVersion = 0;

	UPROPERTY(SaveGame)
	FTransform PlayerTransform;

	UPROPERTY(SaveGame)
	FRotator ControlRotation = FRotator::ZeroRotator;

	UPROPERTY(SaveGame)
	ECameraModeId ViewMode = ECameraModeId::ThirdPerson;

	UPROPERTY(SaveGame)
	float WorldHour = 8.f;

	UPROPERTY(SaveGame)
	int32 Day = 1;

	UPROPERTY(SaveGame)
	TArray<FQuestSaveData> QuestProgress;

	/** HUD 표시를 끈 퀘스트. 이 값이 없는 예전 저장은 모두 표시함. */
	UPROPERTY(SaveGame)
	TSet<FName> UntrackedQuestIds;

	/** 저장할 때 로드되지 않았던 영역의 기록도 포함함. */
	UPROPERTY(SaveGame)
	TMap<FGuid, FObjectStateRecord> ObjectStates;

	UPROPERTY(SaveGame)
	TSet<FName> SaidInfoIds;

	/** 가진 아이템 (ItemId -> 개수). 이 값이 없는 예전 저장은 빈 인벤토리. */
	UPROPERTY(SaveGame)
	TMap<FName, int32> Items;
};
