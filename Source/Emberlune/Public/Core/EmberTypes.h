// Emberlune - 여러 계층에서 함께 쓰는 단순 데이터 타입.

#pragma once

#include "CoreMinimal.h"
#include "EmberTypes.generated.h"

/** 카메라 시점 모드 (Strategy id). UEmberSaveGame::ViewMode에 저장됨. */
UENUM(BlueprintType)
enum class ECameraModeId : uint8
{
	ThirdPerson,
	FirstPerson
};

UENUM(BlueprintType)
enum class EDayPhase : uint8
{
	Day,
	Night
};

UENUM(BlueprintType)
enum class EQuestState : uint8
{
	Inactive,
	Active,
	Completed
};

/** UQuestSubsystem::TryComplete의 결과. */
UENUM(BlueprintType)
enum class EQuestResult : uint8
{
	Completed,
	ObjectivesRemaining,
	NotActive,
	AlreadyCompleted
};

/** 플레이 중에 퀘스트가 나아간 종류 (알림, 소리용). */
UENUM(BlueprintType)
enum class EQuestProgress : uint8
{
	Accepted,
	ObjectiveUpdated,
	Completed
};

/** UEmberPrimaryLayout이 소유한 CommonUI 레이어 스택. */
UENUM(BlueprintType)
enum class EEmberUILayer : uint8
{
	Game,
	Menu,
	Modal
};

/** 논리 화면. 각각의 위젯 클래스는 Project Settings > Game > Emberlune에서 지정. */
UENUM(BlueprintType)
enum class EEmberScreen : uint8
{
	Title,
	Settings,
	Dialogue,
	QuestLog,
	Inventory,
	/** 탭으로 나뉜 게임 중 메뉴 (퀘스트 / 시스템 / 옵션). */
	GameMenu
};

/** GameMenu의 탭. */
UENUM(BlueprintType)
enum class EEmberMenuTab : uint8
{
	Quests,
	System,
	Options,
	/** 조작 키 안내. */
	Controls
};

/** 영속 오브젝트의 바뀐 상태를 담은 작은 기록 (Memento). 소유 셀이 언로드돼도 유지됨. */
USTRUCT(BlueprintType)
struct FObjectStateRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Emberlune|State")
	bool bIsActivated = false;

	/** 자유 형식 추가 상태 (예: 문 0 닫힘 / 1 열림). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Emberlune|State")
	int32 StateValue = 0;
};

/** 퀘스트 하나의 저장된 진행 상황. */
USTRUCT(BlueprintType)
struct FQuestSaveData
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FName QuestId;

	UPROPERTY(SaveGame)
	EQuestState State = EQuestState::Inactive;

	/** 목표별 CurrentCount, FQuestRow::Objectives 순서. */
	UPROPERTY(SaveGame)
	TArray<int32> ObjectiveCounts;
};
