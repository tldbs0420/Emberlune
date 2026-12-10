#include "Quest/QuestSubsystem.h"
#include "Emberlune.h"
#include "Engine/DataTable.h"
#include "Core/EmberDataSettings.h"
#include "Core/EmberGameplayTags.h"
#include "Quest/QuestObjective.h"
#include "Save/EmberSaveGame.h"
#include "Save/SaveSubsystem.h"

void UQuestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (USaveSubsystem* Save = Collection.InitializeDependency<USaveSubsystem>())
	{
		Save->RegisterParticipant(this);
	}

	// 모든 게임 이벤트가 여기를 지나감. 어떤 이벤트가 중요한지는 목표가 정함.
	if (UGameEventSubsystem* Events = Collection.InitializeDependency<UGameEventSubsystem>())
	{
		FGameEventListener Listener;
		Listener.BindDynamic(this, &UQuestSubsystem::HandleGameEvent);
		Events->Subscribe(EmberTags::Event, Listener);
	}

	LoadContent();
}

void UQuestSubsystem::LoadContent()
{
	QuestsById.Reset();
	ObjectivesByQuest.Reset();

	const UEmberDataSettings* Settings = UEmberDataSettings::Get();
	const UDataTable* QuestTable = Settings->QuestTable.LoadSynchronous();
	const UDataTable* ObjectiveTable = Settings->QuestObjectiveTable.LoadSynchronous();
	if (!QuestTable || !ObjectiveTable)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Quest] Quest/QuestObjective tables are not set in Project Settings > Game > Emberlune."));
		return;
	}

	QuestTable->ForeachRow<FQuestRow>(TEXT("Quest"), [this](const FName& Key, const FQuestRow& Row)
	{
		QuestsById.Add(Key, Row);
	});

	// 목표는 QuestId별로 묶고 Order로 정렬. 이 순서가 저장 순서이기도 함.
	TMap<FName, TArray<const FQuestObjectiveRow*>> RowsByQuest;
	ObjectiveTable->ForeachRow<FQuestObjectiveRow>(TEXT("QuestObjective"), [&RowsByQuest](const FName& Key, const FQuestObjectiveRow& Row)
	{
		RowsByQuest.FindOrAdd(Row.QuestId).Add(&Row);
	});

	for (TPair<FName, TArray<const FQuestObjectiveRow*>>& Pair : RowsByQuest)
	{
		if (!QuestsById.Contains(Pair.Key))
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Data] QuestObjective rows refer to unknown QuestId '%s'."), *Pair.Key.ToString());
			continue;
		}

		Pair.Value.StableSort([](const FQuestObjectiveRow& A, const FQuestObjectiveRow& B) { return A.Order < B.Order; });

		TArray<FQuestObjectiveDef>& Defs = ObjectivesByQuest.Add(Pair.Key);
		for (const FQuestObjectiveRow* Row : Pair.Value)
		{
			FQuestObjectiveDef& Def = Defs.AddDefaulted_GetRef();
			Def.ObjectiveType = Row->ObjectiveType;
			Def.TargetId = Row->TargetId;
			Def.RequiredCount = FMath::Max(1, Row->RequiredCount);
			Def.bOneShot = Row->bOneShot;
			Def.Description = Row->Description;

			if (Row->TargetId.IsNone())
			{
				UE_LOG(LogEmberlune, Warning, TEXT("[Data] An objective of quest '%s' has no TargetId."), *Pair.Key.ToString());
			}
		}
	}

	for (const TPair<FName, FQuestRow>& Quest : QuestsById)
	{
		if (!ObjectivesByQuest.Contains(Quest.Key))
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Data] Quest '%s' has no objectives in the QuestObjective table."), *Quest.Key.ToString());
		}
	}

	UE_LOG(LogEmberlune, Log, TEXT("[Quest] Loaded %d quests."), QuestsById.Num());
}

bool UQuestSubsystem::GetQuestRow(FName QuestId, FQuestRow& OutRow) const
{
	if (const FQuestRow* Row = QuestsById.Find(QuestId))
	{
		OutRow = *Row;
		return true;
	}
	return false;
}

UQuestInstance* UQuestSubsystem::CreateInstance(FName QuestId)
{
	UQuestInstance* Instance = NewObject<UQuestInstance>(this);
	Instance->QuestId = QuestId;
	Instance->State = EQuestState::Active;

	if (const TArray<FQuestObjectiveDef>* Defs = ObjectivesByQuest.Find(QuestId))
	{
		for (const FQuestObjectiveDef& Def : *Defs)
		{
			if (UQuestObjective* Objective = UQuestObjective::Create(Instance, Def))
			{
				Instance->Objectives.Add(Objective);
			}
		}
	}
	return Instance;
}

bool UQuestSubsystem::AcceptQuest(FName QuestId)
{
	// 중복 수락 금지, 끝난 퀘스트 재수락 금지.
	if (ActiveQuests.Contains(QuestId) || CompletedQuestIds.Contains(QuestId))
	{
		return false;
	}

	if (!QuestsById.Contains(QuestId))
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Quest] Unknown quest '%s'."), *QuestId.ToString());
		return false;
	}

	ActiveQuests.Add(QuestId, CreateInstance(QuestId));
	OnQuestUpdated.Broadcast(QuestId);
	OnQuestProgressed.Broadcast(QuestId, EQuestProgress::Accepted);
	return true;
}

EQuestResult UQuestSubsystem::TryComplete(FName QuestId)
{
	if (CompletedQuestIds.Contains(QuestId))
	{
		return EQuestResult::AlreadyCompleted;
	}

	const TObjectPtr<UQuestInstance>* Found = ActiveQuests.Find(QuestId);
	if (!Found || !*Found)
	{
		return EQuestResult::NotActive;
	}

	if (!(*Found)->AreObjectivesDone())
	{
		return EQuestResult::ObjectivesRemaining;
	}

	// id를 진행 중에서 완료로 옮기므로 같은 보고가 반복돼도 아무 일 없음.
	ActiveQuests.Remove(QuestId);
	CompletedQuestIds.Add(QuestId);
	OnQuestUpdated.Broadcast(QuestId);
	OnQuestProgressed.Broadcast(QuestId, EQuestProgress::Completed);

	// 아이템을 가져가고 보상을 주는 일은 이벤트로만 요청함. 퀘스트는 인벤토리를 모름.
	if (UGameEventSubsystem* Events = GetGameInstance()->GetSubsystem<UGameEventSubsystem>())
	{
		// 모으기 목표의 아이템은 의뢰인에게 넘김 (예: 약초 3개).
		if (const TArray<FQuestObjectiveDef>* Defs = ObjectivesByQuest.Find(QuestId))
		{
			for (const FQuestObjectiveDef& Def : *Defs)
			{
				if (Def.ObjectiveType == EQuestObjectiveType::CollectItem)
				{
					Events->Publish(FGameEvent(EmberTags::Event_Item_Remove, Def.TargetId, nullptr, Def.bOneShot ? 1 : Def.RequiredCount));
				}
			}
		}

		const FQuestRow* Row = QuestsById.Find(QuestId);
		if (Row && !Row->RewardItem.IsNone())
		{
			Events->Publish(FGameEvent(EmberTags::Event_Item_Grant, Row->RewardItem, nullptr, FMath::Max(1, Row->RewardCount)));
		}
	}
	return EQuestResult::Completed;
}

void UQuestSubsystem::HandleGameEvent(const FGameEvent& Event)
{
	if (Event.EventTag.MatchesTagExact(EmberTags::Event_Quest_Accept))
	{
		AcceptQuest(Event.TargetId);
		return;
	}
	if (Event.EventTag.MatchesTagExact(EmberTags::Event_Quest_Report))
	{
		TryComplete(Event.TargetId);
		return;
	}

	TArray<FName> ChangedQuests;
	for (const TPair<FName, TObjectPtr<UQuestInstance>>& Pair : ActiveQuests)
	{
		if (!Pair.Value)
		{
			continue;
		}

		bool bChanged = false;
		for (UQuestObjective* Objective : Pair.Value->Objectives)
		{
			if (Objective && Objective->HandleEvent(Event))
			{
				bChanged = true;
			}
		}
		if (bChanged)
		{
			ChangedQuests.Add(Pair.Key);
		}
	}

	// 루프가 끝난 뒤 알림: 구독자가 퀘스트를 수락/완료할 수 있음.
	for (const FName& QuestId : ChangedQuests)
	{
		OnQuestUpdated.Broadcast(QuestId);
		OnQuestProgressed.Broadcast(QuestId, EQuestProgress::ObjectiveUpdated);
	}
}

bool UQuestSubsystem::IsQuestActive(FName QuestId) const
{
	return ActiveQuests.Contains(QuestId);
}

bool UQuestSubsystem::IsQuestCompleted(FName QuestId) const
{
	return CompletedQuestIds.Contains(QuestId);
}

bool UQuestSubsystem::AreObjectivesDone(FName QuestId) const
{
	const TObjectPtr<UQuestInstance>* Found = ActiveQuests.Find(QuestId);
	return Found && *Found && (*Found)->AreObjectivesDone();
}

TArray<FName> UQuestSubsystem::GetActiveQuestIds() const
{
	TArray<FName> Ids;
	ActiveQuests.GenerateKeyArray(Ids);
	return Ids;
}

TArray<FName> UQuestSubsystem::GetCompletedQuestIds() const
{
	return CompletedQuestIds.Array();
}

TArray<FQuestObjectiveView> UQuestSubsystem::GetObjectiveViews(FName QuestId) const
{
	TArray<FQuestObjectiveView> Views;

	const TObjectPtr<UQuestInstance>* Found = ActiveQuests.Find(QuestId);
	if (!Found || !*Found)
	{
		return Views;
	}

	for (const UQuestObjective* Objective : (*Found)->Objectives)
	{
		if (!Objective)
		{
			continue;
		}

		FQuestObjectiveView& View = Views.AddDefaulted_GetRef();
		View.Description = Objective->GetDescription();
		View.CurrentCount = Objective->GetCurrentCount();
		View.RequiredCount = Objective->GetRequiredCount();
		View.bCompleted = Objective->IsSatisfied();
	}
	return Views;
}

void UQuestSubsystem::SetQuestTracked(FName QuestId, bool bTracked)
{
	if (bTracked)
	{
		UntrackedQuestIds.Remove(QuestId);
	}
	else
	{
		UntrackedQuestIds.Add(QuestId);
	}
	OnQuestUpdated.Broadcast(QuestId);
}

TArray<FName> UQuestSubsystem::GetTrackedQuestIds() const
{
	return GetActiveQuestIds().FilterByPredicate([this](const FName& QuestId) { return IsQuestTracked(QuestId); });
}

bool UQuestSubsystem::GetCurrentTarget(FName QuestId, EQuestObjectiveType& OutType, FName& OutTargetId, FName& OutLastVisited) const
{
	OutLastVisited = NAME_None;

	const TObjectPtr<UQuestInstance>* Found = ActiveQuests.Find(QuestId);
	const TArray<FQuestObjectiveDef>* Defs = ObjectivesByQuest.Find(QuestId);
	if (!Found || !*Found || !Defs)
	{
		return false;
	}

	// 정의와 목표 인스턴스는 같은 순서 (CreateInstance 참고).
	const int32 Count = FMath::Min(Defs->Num(), (*Found)->Objectives.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const UQuestObjective* Objective = (*Found)->Objectives[Index];
		const FQuestObjectiveDef& Def = (*Defs)[Index];
		if (Objective && !Objective->IsSatisfied())
		{
			OutType = Def.ObjectiveType;
			OutTargetId = Def.TargetId;
			return true;
		}
		if (Def.ObjectiveType == EQuestObjectiveType::VisitLocation)
		{
			OutLastVisited = Def.TargetId;
		}
	}

	const FQuestRow* Row = QuestsById.Find(QuestId);
	OutType = EQuestObjectiveType::TalkToNPC;
	OutTargetId = Row ? Row->ReportNPC : NAME_None;
	return !OutTargetId.IsNone();
}

void UQuestSubsystem::ResetAll()
{
	TArray<FName> Affected = GetActiveQuestIds();
	Affected.Append(GetCompletedQuestIds());

	ActiveQuests.Reset();
	CompletedQuestIds.Reset();
	UntrackedQuestIds.Reset();

	for (const FName& QuestId : Affected)
	{
		OnQuestUpdated.Broadcast(QuestId);
	}
}

// ---------------------------------------------------------------- 저장

void UQuestSubsystem::WriteTo(UEmberSaveGame& Out)
{
	Out.QuestProgress.Reset();
	Out.UntrackedQuestIds = UntrackedQuestIds;

	for (const TPair<FName, TObjectPtr<UQuestInstance>>& Pair : ActiveQuests)
	{
		if (!Pair.Value)
		{
			continue;
		}

		FQuestSaveData& Data = Out.QuestProgress.AddDefaulted_GetRef();
		Data.QuestId = Pair.Key;
		Data.State = EQuestState::Active;
		for (const UQuestObjective* Objective : Pair.Value->Objectives)
		{
			Data.ObjectiveCounts.Add(Objective ? Objective->GetCurrentCount() : 0);
		}
	}

	for (const FName& QuestId : CompletedQuestIds)
	{
		FQuestSaveData& Data = Out.QuestProgress.AddDefaulted_GetRef();
		Data.QuestId = QuestId;
		Data.State = EQuestState::Completed;
	}
}

void UQuestSubsystem::ReadFrom(const UEmberSaveGame& In)
{
	TArray<FName> Affected = GetActiveQuestIds();
	Affected.Append(GetCompletedQuestIds());

	ActiveQuests.Reset();
	CompletedQuestIds.Reset();
	UntrackedQuestIds = In.UntrackedQuestIds;

	for (const FQuestSaveData& Data : In.QuestProgress)
	{
		Affected.AddUnique(Data.QuestId);

		if (Data.State == EQuestState::Completed)
		{
			CompletedQuestIds.Add(Data.QuestId);
			continue;
		}
		if (Data.State != EQuestState::Active)
		{
			continue;
		}

		// 정의는 테이블에서, 개수만 저장 파일에서 가져옴.
		if (!QuestsById.Contains(Data.QuestId))
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Quest] Saved quest '%s' no longer exists; skipped."), *Data.QuestId.ToString());
			continue;
		}

		UQuestInstance* Instance = CreateInstance(Data.QuestId);
		for (int32 Index = 0; Index < Instance->Objectives.Num(); ++Index)
		{
			if (Data.ObjectiveCounts.IsValidIndex(Index))
			{
				Instance->Objectives[Index]->SetCurrentCount(Data.ObjectiveCounts[Index]);
			}
		}
		ActiveQuests.Add(Data.QuestId, Instance);
	}

	for (const FName& QuestId : Affected)
	{
		OnQuestUpdated.Broadcast(QuestId);
	}
}
