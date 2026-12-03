// Emberlune - Service 계층 / MVC Model. 퀘스트 수락, 진행, 완료를 관리함.
// 게임 이벤트에 반응하고(월드 상태 블랙보드의 지식 소스) 바뀐 것을 UI/대화에 알림.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/EmberTypes.h"
#include "Core/GameEventSubsystem.h"
#include "Data/EmberDataRows.h"
#include "Save/SaveInterfaces.h"
#include "QuestSubsystem.generated.h"

class UDataTable;
class UQuestInstance;

/** 퀘스트 로그에 표시되는 목표 하나. */
USTRUCT(BlueprintType)
struct FQuestObjectiveView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Quest")
	FText Description;

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 CurrentCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Quest")
	int32 RequiredCount = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Emberlune|Quest")
	bool bCompleted = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestUpdated, FName, QuestId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnQuestProgressed, FName, QuestId, EQuestProgress, Progress);

UCLASS()
class UQuestSubsystem : public UGameInstanceSubsystem, public ISaveParticipant
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 퀘스트를 진행 목록에 추가함. 모르는 퀘스트이거나 이미 진행 중/완료면 false. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Quest")
	bool AcceptQuest(FName QuestId);

	/** 모든 목표를 달성했으면 퀘스트를 완료함. 완료된 보고를 반복해도 아무것도 바뀌지 않음. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Quest")
	EQuestResult TryComplete(FName QuestId);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	bool IsQuestActive(FName QuestId) const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	bool IsQuestCompleted(FName QuestId) const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	bool AreObjectivesDone(FName QuestId) const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	TArray<FName> GetActiveQuestIds() const;

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	TArray<FName> GetCompletedQuestIds() const;

	/** 퀘스트의 콘텐츠 정의 (제목, 설명 등). */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	bool GetQuestRow(FName QuestId, FQuestRow& OutRow) const;

	/** 진행 중인 퀘스트 목표들의 현재 진행 상황. */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	TArray<FQuestObjectiveView> GetObjectiveViews(FName QuestId) const;

	/** HUD와 나침반에 표시할지. 새로 받은 퀘스트는 표시함. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Quest")
	void SetQuestTracked(FName QuestId, bool bTracked);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	bool IsQuestTracked(FName QuestId) const { return ActiveQuests.Contains(QuestId) && !UntrackedQuestIds.Contains(QuestId); }

	/** 표시 중인 진행 퀘스트. */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Quest")
	TArray<FName> GetTrackedQuestIds() const;

	/**
	 * 지금 해야 할 일의 대상: 끝나지 않은 첫 목표. 모두 끝났으면 보고할 NPC(TalkToNPC).
	 * OutLastVisited는 바로 앞에서 끝낸 장소 목표 (대상이 아직 로드되지 않았을 때 대신 안내할 곳).
	 */
	bool GetCurrentTarget(FName QuestId, EQuestObjectiveType& OutType, FName& OutTargetId, FName& OutLastVisited) const;

	/** 모든 것을 잊음 (새 게임). */
	void ResetAll();

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Quest")
	FOnQuestUpdated OnQuestUpdated;

	/** 플레이로 퀘스트가 나아갔을 때만 알림. OnQuestUpdated와 달리 불러오기, 초기화, 표시 전환에는 오지 않음. */
	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Quest")
	FOnQuestProgressed OnQuestProgressed;

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

private:
	UFUNCTION()
	void HandleGameEvent(const FGameEvent& Event);

	/** Quest / QuestObjective 표를 읽어 목표를 퀘스트별로 묶고 깨진 참조를 로그로 남김. */
	void LoadContent();

	UQuestInstance* CreateInstance(FName QuestId);

	/** 로드할 때 묶어 둔 콘텐츠 (행 이름 = QuestId). */
	TMap<FName, FQuestRow> QuestsById;
	TMap<FName, TArray<FQuestObjectiveDef>> ObjectivesByQuest;

	UPROPERTY()
	TMap<FName, TObjectPtr<UQuestInstance>> ActiveQuests;

	UPROPERTY()
	TSet<FName> CompletedQuestIds;

	/** 플레이어가 표시를 끈 퀘스트. */
	UPROPERTY()
	TSet<FName> UntrackedQuestIds;
};
