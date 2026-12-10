// Emberlune - Service 계층이 사용할 콘텐츠(DataTable, 위젯 클래스)를 지정하는 프로젝트 설정.
// Project Settings > Game > Emberlune에서 편집하며 Config/DefaultGame.ini에 저장됨.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Core/EmberTypes.h"
#include "EmberDataSettings.generated.h"

class UDataTable;
class UPhysicalMaterial;
class UEmberPrimaryLayout;
class UCommonActivatableWidget;
class UUserWidget;
class UWorld;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Emberlune"))
class UEmberDataSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UEmberDataSettings* Get() { return GetDefault<UEmberDataSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** 행 타입: FNPCRow (NPCId별 이름, 대사 그룹, 외형) */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> NPCTable;

	/** 행 타입: FDialogueTopicRow */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> TopicTable;

	/** 행 타입: FDialogueInfoRow */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> InfoTable;

	/** 행 타입: FDialogueLineRow (InfoTable 응답들의 대사) */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> DialogueLineTable;

	/** 행 타입: FQuestRow */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> QuestTable;

	/** 행 타입: FQuestObjectiveRow (QuestTable 퀘스트들의 목표) */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> QuestObjectiveTable;

	/** 행 타입: FNPCScheduleRow. UNPCScheduleComponent에 자체 테이블이 없을 때 사용. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> ScheduleTable;

	/** 행 타입: FAmbientConversationRow */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> ConversationTable;

	/** 행 타입: FAmbientLineRow (ConversationTable 대화들의 대사) */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> ConversationLineTable;

	/** 행 타입: FSoundRow (효과음) */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> SoundTable;

	/** 행 타입: FItemRow (아이템) */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Data")
	TSoftObjectPtr<UDataTable> ItemTable;

	/** 바닥의 Physical Material별 발소리 (DT_Sound의 SoundId). 없는 재질은 지형 = 풀, 메시 = 돌. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Sound")
	TMap<TSoftObjectPtr<UPhysicalMaterial>, FName> FootstepSounds;

	/** NPC 음성 폴더. 대사 하나 = <폴더>/<NPCId>/VO_<NPCId>_<대사 행 이름> 에셋.
	 *  파일이 없는 대사는 지금처럼 자막만 나옴. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Sound|Voice")
	FString VoiceDirectory = TEXT("/Game/Audio/Voice");

	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Sound|Voice", meta = (ClampMin = "0", ClampMax = "2"))
	float VoiceVolume = 1.f;

	/** UEmberPrimaryLayout을 상속한 위젯 블루프린트 (레이어 스택 3개를 가짐). */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|UI")
	TSoftClassPtr<UEmberPrimaryLayout> PrimaryLayoutClass;

	/** 논리 화면별 위젯 블루프린트. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|UI")
	TMap<EEmberScreen, TSoftClassPtr<UCommonActivatableWidget>> ScreenClasses;

	/** 맵을 로드하는 동안과 새 월드가 준비될 때까지 표시 (팁만, 진행 바 없음). */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|UI")
	TSoftClassPtr<UUserWidget> LoadingScreenClass;

	/** 타이틀 화면이 있는 레벨 (AEmberMenuGameMode). */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Maps")
	TSoftObjectPtr<UWorld> MainMenuMap;

	/** 새 게임 / 이어하기로 이동하는 오픈 월드 레벨. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Maps")
	TSoftObjectPtr<UWorld> GameMap;

	/** 실제 1초당 게임 내 초. 120 = 실제 12분에 게임 하루. 콘솔: Ember.TimeScale */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Time", meta = (ClampMin = "0"))
	float TimeScale = 120.f;

	/** EDayPhase가 낮으로 바뀌는 시각 (NPC 일정과 퀘스트가 반응할 수 있음). */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Time", meta = (ClampMin = "0", ClampMax = "24"))
	float DayStartHour = 6.f;

	/** EDayPhase가 밤으로 바뀌는 시각. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Time", meta = (ClampMin = "0", ClampMax = "24"))
	float NightStartHour = 20.f;

	/** 대화창 밖의 NPC 대사(NPC 간 대화, 인사)는 화자로부터 이 거리(cm) 안에서 들리며,
	 *  그때만 자막이 표시됨. 음성이 생기면 그 감쇠 반경과 같은 값으로 맞출 것.
	 *  여러 개가 동시에 들리면 가장 가까운 화자가 우선. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Conversation", meta = (ClampMin = "100"))
	float HearingRange = 1000.f;

	/** 퀵 세이브 / 이어하기에 쓰는 저장 슬롯. */
	UPROPERTY(Config, EditAnywhere, Category = "Emberlune|Save")
	FString DefaultSaveSlot = TEXT("EmberSlot0");
};
