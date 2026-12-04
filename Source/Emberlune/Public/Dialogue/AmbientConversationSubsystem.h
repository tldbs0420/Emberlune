// Emberlune - Service 계층. NPC 간 대화의 Mediator: 시작 조건을 확인하고, 참가자를 예약하고,
// 말하는 순서를 진행하며, 종료/중단 시 정리함. NPC끼리 직접 대화하지 않음.
// NPC 블랙보드의 지식 소스이기도 함 (AI 컨트롤러를 통해 bInConversation을 씀).

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "AmbientConversationSubsystem.generated.h"

class ANPCCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnSubtitle, const FText&, Speaker, const FText&, Line, float, Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSubtitleCleared);

/** 런타임에서 쓰는 대사 한 줄 (FAmbientLineRow에서 만듦). */
struct FAmbientLineDef
{
	FName Speaker;
	FText Text;
	/** 대사 행 이름 (음성 파일 이름에 쓰임). */
	FName LineId;
};

/** 런타임에서 쓰는 대화 (FAmbientConversationRow + 순서대로 정렬된 대사). */
struct FAmbientConversationDef
{
	FName ConversationId;
	TArray<FName> ParticipantIds;
	TArray<FString> Conditions;
	float MaxParticipantDistance = 400.f;
	TArray<FAmbientLineDef> Lines;
};

/** 현재 진행 중인 대화. 참가자는 ParticipantIds와 같은 순서. */
struct FActiveConversation
{
	FName ConversationId;
	TArray<TWeakObjectPtr<ANPCCharacter>> Participants;
	TArray<FAmbientLineDef> Lines;
	int32 LineIndex = INDEX_NONE;
	FTimerHandle LineTimer;
};

UCLASS()
class UAmbientConversationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** NPC가 월드에 들어오거나 나갈 때(셀 로드/언로드) 스스로 알림. */
	void RegisterNPC(ANPCCharacter* NPC);
	void UnregisterNPC(ANPCCharacter* NPC);
	ANPCCharacter* FindNPC(FName NPCId) const;

	/** 시작 조건이 모두 맞으면 대화를 시작함. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Conversation")
	bool TryStart(FName ConversationId);

	/** NPC가 참여 중인 대화를 마무리함 (예: 플레이어가 그 NPC에게 말을 검). */
	void Interrupt(ANPCCharacter* NPC);

	/** 대화 밖에서 Speaker가 하는 한 마디(인사, 작별). 플레이어가 충분히 가까우면
	 *  자막으로 표시됨. Speaker가 대화 중이면 무시함. */
	void SayLine(ANPCCharacter* Speaker, const FText& Line, const TArray<FName>& LineIds = {});

	/** 플레이어가 들을 만큼 가까운 대사. */
	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Conversation")
	FOnSubtitle OnSubtitle;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Conversation")
	FOnSubtitleCleared OnSubtitleCleared;

private:
	/** Conversation / ConversationLine 표를 읽고 깨진 참조를 로그로 남김. */
	void LoadContent();

	void ScanConversations();
	void AdvanceLine(FName ConversationId);
	void EndConversation(FName ConversationId, bool bInterrupted);

	FActiveConversation* FindActive(FName ConversationId);
	bool IsPlayerWithin(const FVector& Location, float Range) const;

	/** 플레이어와 Actor 사이 거리(cm). 플레이어가 없으면 아주 큰 값. */
	double DistanceToPlayer(const AActor* Actor) const;

	/** 플레이어가 Speaker를 들을 수 있고 더 가까운 화자가 표시 중이 아니면 Line을 자막으로 보여 줌. */
	void ShowHeardLine(ANPCCharacter* Speaker, const FText& Line, float Duration);

	/** Speaker의 음성을 재생하고 길이(초)를 돌려줌. 음성이 없으면 0. */
	float PlayVoice(ANPCCharacter* Speaker, const TArray<FName>& LineIds) const;

	/** 음성이 있는 대사는 음성 길이 + 이만큼 뒤에 다음 대사로 넘어감. */
	float VoicePadding = 0.5f;

	/** 플레이어가 화자의 소리가 들리지 않는 곳으로 가면 자막을 지움. */
	void CheckSubtitleRange();

	void ClearSubtitle();

	TArray<FAmbientConversationDef> Conversations;
	TMap<FName, int32> ConversationIndexById;

	TMap<FName, TWeakObjectPtr<ANPCCharacter>> NPCsById;

	/** NPC는 한 번에 하나의 대화에만 참여할 수 있음. */
	TSet<TWeakObjectPtr<ANPCCharacter>> ReservedNPCs;

	TArray<FActiveConversation> Active;

	/** 대화별로 마지막으로 끝난 월드 시간(초). */
	TMap<FName, double> LastEndTimes;

	FTimerHandle ScanTimer;

	/** 지금 표시 중인 자막의 화자(NPC 간 대사만)와 끝나는 시각(월드 초). */
	TWeakObjectPtr<ANPCCharacter> SubtitleSpeaker;
	double SubtitleEndTime = 0.0;

	FTimerHandle SubtitleRangeTimer;

	/** 플레이어가 이만큼 가까울 때만 대화를 시작해서 아무도 못 듣는 대화를 소모하지 않게 함. */
	float ActivationRange = 2500.f;

	/** 같은 대화가 다시 시작되기까지의 초. */
	float CooldownSeconds = 120.f;

	float ScanInterval = 3.f;
};
