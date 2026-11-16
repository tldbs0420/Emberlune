// Emberlune - Data layer. Only the data written to the .sav file. No logic.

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

	/** Includes records of regions that were not loaded when saving. */
	UPROPERTY(SaveGame)
	TMap<FGuid, FObjectStateRecord> ObjectStates;

	UPROPERTY(SaveGame)
	TSet<FName> SaidInfoIds;
};
