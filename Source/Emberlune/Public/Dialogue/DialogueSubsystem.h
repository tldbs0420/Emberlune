// Emberlune - Service 계층 / MVC Model. Topic/Info DataTable로 플레이어-NPC 대화를 진행함:
// 조건을 통과한 토픽을 나열하고, 맞는 응답을 골라 대사를 순서대로 내보냄.
// 규칙은 데이터에, 표현은 UI에 있음. 화면, 자막, 입력 잠금은 아래 델리게이트만 구독함.
// GameInstance 수명이라 "이미 말함" 기록이 맵을 넘어 유지됨.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Data/EmberDataRows.h"
#include "Save/SaveInterfaces.h"
#include "DialogueSubsystem.generated.h"

class ANPCCharacter;

/** 플레이어와의 인사 / 작별 흐름에서 NPC가 있는 단계. */
enum class ENPCGreetState : uint8
{
	None,       // 아직 인사 안 함: 앞으로 다가가면 인사함.
	Greeted,    // 인사함 (소리 내어 또는 대화 시작 때): 멀어지면 작별 인사를 함.
	Departed    // 대화에서 이미 작별함: 작별 인사 없이, 플레이어가 멀어지면 초기화.
};

/** 런타임에서 쓰는 토픽 (FDialogueTopicRow로 만듦). */
struct FDialogueTopicDef
{
	FName TopicId;
	FName NPCId;
	FText PromptText;
	int32 Priority = 0;
	TArray<FName> ChoiceTopicIds;
	bool bChoiceOnly = false;
	bool bGreeting = false;
};

/** 런타임에서 쓰는 응답 (FDialogueInfoRow + 순서대로 정렬된 FDialogueLineRow 대사). */
struct FDialogueInfoDef
{
	FName InfoId;
	FName TopicId;
	TArray<FString> Conditions;
	TArray<FText> Lines;
	/** Lines와 같은 순서의 대사 행 이름 (음성 파일 이름에 쓰임). */
	TArray<FName> LineIds;
	int32 Priority = 0;
	bool bSayOnce = false;
	bool bGoodbye = false;
	FGameplayTag EventTag;
	FName EventTargetId;
};

/** 대화 화면에 표시되는 고를 수 있는 토픽 하나. */
USTRUCT(BlueprintType)
struct FDialogueTopicView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FName TopicId;

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Dialogue")
	FText PromptText;

	/** 이 토픽이 줄 응답을 전에 들었음 (흐리게 표시). */
	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Dialogue")
	bool bAlreadySaid = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDialogueStarted, ANPCCharacter*, NPC);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTopicsChanged, const TArray<FDialogueTopicView>&, Topics);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnResponseLine, const FText&, Speaker, const FText&, Line, float, Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDialogueEnded, ANPCCharacter*, NPC);

UCLASS()
class UDialogueSubsystem : public UGameInstanceSubsystem, public ISaveParticipant
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** NPC에게 말을 걺. NPC가 참여 중이던 NPC 간 대화는 먼저 마무리함. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Dialogue")
	bool StartDialogue(ANPCCharacter* NPC, AActor* Interactor = nullptr);

	/** 현재 목록에 있는 토픽의 응답을 재생함. 인사 중에 고르면 인사가 끝난 직후 대답하고,
	 *  다른 응답 중에 고르면 무시함. 작별 응답(bGoodbye)은 언제 골라도 바로 대화를 끝냄.
	 *  고른 뒤에는 그 대답이 다 끝날 때까지 빈 토픽 목록을 알려 선택지를 숨김. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Dialogue")
	void SelectTopic(FName TopicId);

	/** 현재 응답의 다음 대사로 넘김. 대사는 저절로도 넘어감. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Dialogue")
	void AdvanceLine();

	/** 대화를 끝내고(작별 / 뒤로 / 대상이 떠남) NPC를 원래대로 돌림. 언제 호출해도 안전함. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Dialogue")
	void EndDialogue();

	UFUNCTION(BlueprintPure, Category = "Emberlune|Dialogue")
	bool IsDialogueActive() const { return ActiveNPC.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Emberlune|Dialogue")
	ANPCCharacter* GetActiveNPC() const { return ActiveNPC.Get(); }

	/** 마지막으로 알린 토픽 목록. 늦게 열린 화면이 따라잡을 수 있게 함. */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Dialogue")
	TArray<FDialogueTopicView> GetCurrentTopics() const { return CurrentTopics; }

	/** 플레이어가 지금 고를 수 있는 토픽이 NPC에게 하나라도 있으면 true. */
	bool HasAnyTopic(const ANPCCharacter* NPC) const;

	bool HasSaid(FName InfoId) const { return SaidInfoIds.Contains(InfoId); }

	/** 모든 것을 잊음 (새 게임). */
	void ResetAll();

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Dialogue")
	FOnDialogueStarted OnDialogueStarted;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Dialogue")
	FOnTopicsChanged OnTopicsChanged;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Dialogue")
	FOnResponseLine OnResponseLine;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Dialogue")
	FOnDialogueEnded OnDialogueEnded;

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

private:
	/** Topic / Info / Line 표를 읽어 id별로 묶고 깨진 참조를 로그로 남김. */
	void LoadContent();

	/** 지금 이 토픽에 가장 알맞은 응답: 조건 통과, 다 쓴 1회성 행이 아님, 우선순위가 가장 높음. */
	bool PickInfo(FName TopicId, FDialogueInfoDef& OutInfo) const;

	const FDialogueTopicDef* FindTopic(FName TopicId) const;

	/** 지금 응답이 있는 NPC의 토픽들. Choices가 비어 있지 않으면 최상위 목록 대신 사용. */
	TArray<FDialogueTopicView> BuildTopicViews(FName NPCId, const TArray<FName>& Choices) const;

	void RefreshTopics();

	/** 빈 토픽 목록을 알려 선택지를 숨김. 고른 토픽의 대답이 끝나면 RefreshTopics로 다시 보임. */
	void HideTopics();

	void FinishResponse();

	/** 작별 응답: 대화를 즉시 끝내고 대사는 대화 밖 대사(자막 + 음성)로 따로 말함. */
	void SayGoodbye(const FDialogueInfoDef& Info);

	/** NPC의 인사 토픽(bGreeting)을 재생함. 조건을 통과하는 인사가 없으면 false. */
	bool PlayGreeting(FName NPCId);

	/** Info의 대사를 차례로 말함. 마지막 대사 뒤에 FinishResponse가 실행됨. */
	void PlayResponse(FName TopicId, const FDialogueInfoDef& Info);

	/** 플레이어가 NPC 앞으로 다가오면 인사하고, 떠나면 작별 인사를 함. 타이머로 실행. */
	void UpdateGreetings();

	/** NPC 인사(bGreeting 토픽) 또는 작별(bGoodbye 응답)의 대사를 이어 붙인 것. */
	bool FindGreetingText(FName NPCId, bool bFarewell, FText& OutText, TArray<FName>& OutLineIds);

	/** 대화 밖에서 NPC가 Text를 한 마디 말함 (자막). */
	void SayAloud(ANPCCharacter* NPC, const FText& Text, const TArray<FName>& LineIds) const;

	ENPCGreetState GetGreetState(const ANPCCharacter* NPC) const;
	void CheckRange();

	UFUNCTION()
	void HandleQuestUpdated(FName QuestId);

	/** 로드할 때 묶어 둔 콘텐츠 (표 순서 유지). */
	TArray<FDialogueTopicDef> Topics;
	TMap<FName, int32> TopicIndexById;
	TMap<FName, TArray<FDialogueInfoDef>> InfosByTopic;

	TWeakObjectPtr<ANPCCharacter> ActiveNPC;
	TWeakObjectPtr<AActor> ActiveInteractor;

	/** 플레이어가 이미 들은 응답의 id. 저장됨. */
	UPROPERTY()
	TSet<FName> SaidInfoIds;

	TArray<FDialogueTopicView> CurrentTopics;

	/** 마지막 응답이 제시한 하위 선택지. 비어 있으면 최상위 토픽 목록. */
	TArray<FName> ChoiceTopicIds;

	/** 말하고 있는 응답. */
	FDialogueInfoDef CurrentInfo;
	FName CurrentTopicId;
	int32 LineIndex = INDEX_NONE;
	bool bIsSpeaking = false;

	/** 인사를 말하는 동안 true (토픽 목록은 이미 사용 가능). */
	bool bSpeakingGreeting = false;

	/** 인사 중에 고른 토픽. 인사가 끝나면 대답함. */
	FName PendingTopicId;

	FTimerHandle LineTimer;
	FTimerHandle RangeTimer;
	FTimerHandle GreetTimer;

	TMap<TWeakObjectPtr<ANPCCharacter>, ENPCGreetState> GreetStates;

	/** 플레이어가 이만큼 가까이 오고... */
	float GreetRadius = 250.f;
	/** ...NPC가 바라보는 방향에서 이 각도(도) 안에 있으면 NPC가 인사함. */
	float GreetFrontAngle = 70.f;
	/** 인사한 NPC는 플레이어가 이보다 멀어지면 작별 인사를 함. MaxDialogueDistance보다 작게 둬서
	 *  대화에서 걸어 나가면 바로 작별 인사가 나오게 함. */
	float FarewellRadius = 450.f;
	float GreetCheckInterval = 0.25f;

	/** 플레이어가 이보다 멀어지면 대화가 끝남. */
	float MaxDialogueDistance = 500.f;

	/** 음성이 없는 대사의 표시 시간 = Max(MinLineSeconds, 글자 수 x SecondsPerCharacter). 한글을 편히 읽을 정도. */
	float MinLineSeconds = 2.5f;
	float SecondsPerCharacter = 0.12f;

	/** 음성이 있는 대사는 음성 길이 + 이만큼 뒤에 다음 대사로 넘어감. */
	float VoicePadding = 0.35f;
};
