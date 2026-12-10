// Emberlune - Data 계층. DataTable 행 구조체 (콘텐츠 정의).
// 엑셀로 작성해 CSV로 내보내고 DataTable 에셋으로 가져옴. 실행 중 진행 상황은 여기 두지 않음.
//
// 손으로 작성할 수 있도록 칸마다 값 하나만 넣음:
//   - 첫 열(행 이름)이 그 행의 id;
//   - 행에 딸린 목록(대화 대사, 퀘스트 목표, NPC 간 대사)은 항목당 한 줄인 별도 표로 두고
//     id로 연결해 Order로 정렬;
//   - 짧은 목록(조건, 선택지 토픽, 참가자)은 ';' 또는 ','로 구분한 텍스트 한 칸.
// Service 계층 서브시스템이 행을 로드할 때 묶고 검증함.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "EmberDataRows.generated.h"

class UAnimInstance;
class USkeletalMesh;
class USoundBase;
class UTexture2D;

/** NPC가 누구이고 어떻게 생겼는지. 행 이름 = NPCId. 배치한 NPC는 NPCId만 지정하고 나머지는 여기서 가져오므로
 *  모든 NPC가 블루프린트 하나(BP_NPC)를 공유할 수 있음. */
USTRUCT(BlueprintType)
struct FNPCRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 프롬프트, 대화, 자막에 표시되는 이름. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|NPC")
	FText DisplayName;

	/** DialogueId가 같은 NPC들은 Topic/Info 행(대화 표의 NPCId 열)을 공유함.
	 *  비우면 NPC 자신의 NPCId. 예: 경비병 여럿이 모두 "Guard" 사용. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|NPC")
	FName DialogueId;

	/** 스켈레탈 메시. 비우면 블루프린트의 메시를 그대로 씀. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|NPC")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** Mesh용 애니메이션 블루프린트 클래스. 비우면 블루프린트의 것을 그대로 씀. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|NPC")
	TSoftClassPtr<UAnimInstance> AnimClass;
};

/** NPC 하루 일정의 시간대 하나. 행 이름: 겹치지 않는 아무 이름 (예: Elder_Day). */
USTRUCT(BlueprintType)
struct FNPCScheduleRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Schedule")
	FName NPCId;

	/** 시작 시각(포함) [0,24). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Schedule")
	float StartHour = 0.f;

	/** 끝 시각(제외). StartHour보다 작으면 자정을 넘어감. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Schedule")
	float EndHour = 24.f;

	/** 걸어갈 ALocationMarker::LocationId. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Schedule")
	FName LocationTag;

	/** 거기서 NPC가 하는 일 (블랙보드 키 ActivityTag). 예: Work, Sleep, Idle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Schedule")
	FName ActivityTag;
};

/** 플레이어가 NPC와 대화할 때 고를 수 있는 토픽. 행 이름 = TopicId. */
USTRUCT(BlueprintType)
struct FDialogueTopicRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName NPCId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FText PromptText;

	/** 값이 클수록 위에 표시됨. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	int32 Priority = 0;

	/** 이 토픽의 응답 뒤에 목록을 대체할 TopicId들. 예: "T_Accept; T_Decline". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FString Choices;

	/** 다른 토픽의 선택지로만 나타나는 토픽이면 true. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	bool bChoiceOnly = false;

	/** NPC의 인사면 true: 목록에 나오지 않고, 대화가 시작되면 바로 응답이 재생됨. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	bool bGreeting = false;
};

/** 토픽에 대한 가능한 응답 하나. 행 이름 = InfoId. 대사는 DialogueLine 표에 있음. */
USTRUCT(BlueprintType)
struct FDialogueInfoRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName TopicId;

	/** 모두 통과해야 함. 예: "QuestActive:Q_Cave; HourBetween:18-22". EmberConditions.h 참고. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FString Conditions;

	/** 통과한 행 중 우선순위가 가장 높은 것이 선택됨. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	int32 Priority = 0;

	/** 한 번 말하면 다시 선택되지 않음. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	bool bSayOnce = false;

	/** 마지막 대사 뒤에 대화를 끝냄. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	bool bGoodbye = false;

	/** 마지막 대사 뒤에 발행할 게임플레이 태그. 예: "Event.Quest.Accept". 없으면 비움. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName EventTag;

	/** 그 이벤트의 TargetId (예: QuestId). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName EventTargetId;
};

/** 응답의 대사 한 줄. 행 이름: 겹치지 않는 아무 이름 (예: I_Elder_Greet_1). */
USTRUCT(BlueprintType)
struct FDialogueLineRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName InfoId;

	/** 한 응답의 대사는 오름차순으로 말함. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	int32 Order = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FText Text;
};

UENUM(BlueprintType)
enum class EQuestObjectiveType : uint8
{
	VisitLocation,
	Interact,
	TalkToNPC,
	/** 아이템 모으기. TargetId = ItemId. 수락한 뒤에 얻은 개수만 셈. */
	CollectItem
};

/** 퀘스트. 행 이름 = QuestId. 목표는 QuestObjective 표에 있음. */
USTRUCT(BlueprintType)
struct FQuestRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName GiverNPC;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName ReportNPC;

	/** 완료 보상 아이템 (DT_Item의 ItemId). 없으면 비움. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName RewardItem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 RewardCount = 1;
};

/** 퀘스트 목표 하나. 행 이름: 겹치지 않는 아무 이름 (예: Q_Cave_1). */
USTRUCT(BlueprintType)
struct FQuestObjectiveRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName QuestId;

	/** 목표는 오름차순으로 표시되고 저장됨. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 Order = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	EQuestObjectiveType ObjectiveType = EQuestObjectiveType::VisitLocation;

	/** 타입에 따라 LocationId / 상호작용 TargetId / NPCId / ItemId. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName TargetId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 RequiredCount = 1;

	/** 1회성 목표는 RequiredCount와 상관없이 처음 맞는 이벤트로 달성됨. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	bool bOneShot = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FText Description;
};

/** FQuestObjectiveRow로 만든 목표 하나의 런타임 정의 (테이블 행이 아님). */
USTRUCT(BlueprintType)
struct FQuestObjectiveDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	EQuestObjectiveType ObjectiveType = EQuestObjectiveType::VisitLocation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FName TargetId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 RequiredCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	bool bOneShot = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Quest")
	FText Description;
};

/** 플레이어가 엿들을 수 있는 NPC 간 대화. 행 이름 = ConversationId. */
USTRUCT(BlueprintType)
struct FAmbientConversationRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 참가자 NPCId들. 예: "Elder; Smith". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	FString Participants;

	/** 모두 통과해야 함. EmberConditions.h 참고. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	FString Conditions;

	/** 시작하려면 참가자들이 서로 이 거리 안에 있어야 함. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	float MaxParticipantDistance = 400.f;
};

/** NPC 간 대화의 대사 한 줄. 행 이름: 겹치지 않는 아무 이름 (예: C_Evening_1). */
USTRUCT(BlueprintType)
struct FAmbientLineRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	FName ConversationId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	int32 Order = 0;

	/** 화자의 NPCId. 대화 참가자 중 하나여야 함. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	FName Speaker;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Conversation")
	FText Text;
};

/** 소리 파일 하나. UEmberSoundSubsystem이 SoundId로 재생함. 행 이름: 겹치지 않는 아무 이름. */
USTRUCT(BlueprintType)
struct FSoundRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 코드가 부르는 ID (예: Footstep_Grass). 같은 ID가 여러 줄이면 그중 하나를 무작위로 재생함. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Sound")
	FName SoundId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Sound")
	TSoftObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Sound")
	float Volume = 1.f;

	/** 재생할 때마다 음높이를 이만큼(+-) 무작위로 바꿈. 0.05 = 5%. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Sound")
	float PitchVariance = 0.f;
};

/** 아이템 정의. 행 이름 = ItemId. 가진 개수는 UInventorySubsystem에 있음. */
USTRUCT(BlueprintType)
struct FItemRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Item")
	FText Description;

	/** 인벤토리 아이콘. 없으면 이름만 표시. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Item")
	TSoftObjectPtr<UTexture2D> Icon;
};

namespace EmberData
{
	/** 목록 칸("A; B, C")을 공백을 제거한 비어 있지 않은 항목들로 나눔. */
	inline TArray<FString> SplitList(const FString& Cell)
	{
		TArray<FString> Parts;
		Cell.Replace(TEXT(","), TEXT(";")).ParseIntoArray(Parts, TEXT(";"), true);
		for (FString& Part : Parts)
		{
			Part.TrimStartAndEndInline();
		}
		Parts.RemoveAll([](const FString& Part) { return Part.IsEmpty(); });
		return Parts;
	}

	inline TArray<FName> SplitNames(const FString& Cell)
	{
		TArray<FName> Names;
		for (const FString& Part : SplitList(Cell))
		{
			Names.Add(FName(*Part));
		}
		return Names;
	}
}
