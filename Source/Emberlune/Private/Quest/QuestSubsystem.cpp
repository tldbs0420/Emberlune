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

	// Every game event passes through here; objectives decide which ones matter to them.
	if (UGameEventSubsystem* Events = Collection.InitializeDependency<UGameEventSubsystem>())
	{
		FGameEventListener Listener;
		Listener.BindDynamic(this, &UQuestSubsystem::HandleGameEvent);
		Events->Subscribe(EmberTags::Event, Listener);
	}

	QuestTable = UEmberDataSettings::Get()->QuestTable.LoadSynchronous();
	if (!QuestTable)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Quest] Quest table is not set in Project Settings > Game > Emberlune."));
	}
}

bool UQuestSubsystem::GetQuestRow(FName QuestId, FQuestRow& OutRow) const
{
	if (!QuestTable || QuestId.IsNone())
	{
		return false;
	}

	// Normally the row name is the quest id.
	if (const FQuestRow* Row = QuestTable->FindRow<FQuestRow>(QuestId, TEXT("Quest"), false))
	{
		OutRow = *Row;
		OutRow.QuestId = QuestId;
		return true;
	}

	bool bFound = false;
	QuestTable->ForeachRow<FQuestRow>(TEXT("Quest"), [&](const FName& Key, const FQuestRow& Row)
	{
		if (!bFound && Row.QuestId == QuestId)
		{
			OutRow = Row;
			bFound = true;
		}
	});
	return bFound;
}

UQuestInstance* UQuestSubsystem::CreateInstance(FName QuestId, const FQuestRow& Row)
{
	UQuestInstance* Instance = NewObject<UQuestInstance>(this);
	Instance->QuestId = QuestId;
	Instance->State = EQuestState::Active;

	for (const FQuestObjectiveDef& Def : Row.Objectives)
	{
		if (UQuestObjective* Objective = UQuestObjective::Create(Instance, Def))
		{
			Instance->Objectives.Add(Objective);
		}
	}
	return Instance;
}

bool UQuestSubsystem::AcceptQuest(FName QuestId)
{
	// No duplicate accept, no re-accepting a finished quest.
	if (ActiveQuests.Contains(QuestId) || CompletedQuestIds.Contains(QuestId))
	{
		return false;
	}

	FQuestRow Row;
	if (!GetQuestRow(QuestId, Row))
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Quest] Unknown quest '%s'."), *QuestId.ToString());
		return false;
	}

	ActiveQuests.Add(QuestId, CreateInstance(QuestId, Row));
	OnQuestUpdated.Broadcast(QuestId);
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

	// Moving the id from active to completed makes a repeated report a no-op.
	ActiveQuests.Remove(QuestId);
	CompletedQuestIds.Add(QuestId);
	OnQuestUpdated.Broadcast(QuestId);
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

	// Broadcast after the loop: a listener may accept/complete quests.
	for (const FName& QuestId : ChangedQuests)
	{
		OnQuestUpdated.Broadcast(QuestId);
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

void UQuestSubsystem::ResetAll()
{
	TArray<FName> Affected = GetActiveQuestIds();
	Affected.Append(GetCompletedQuestIds());

	ActiveQuests.Reset();
	CompletedQuestIds.Reset();

	for (const FName& QuestId : Affected)
	{
		OnQuestUpdated.Broadcast(QuestId);
	}
}

// ---------------------------------------------------------------- Save

void UQuestSubsystem::WriteTo(UEmberSaveGame& Out)
{
	Out.QuestProgress.Reset();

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

		// Definitions come from the table; only the counts come from the save.
		FQuestRow Row;
		if (!GetQuestRow(Data.QuestId, Row))
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Quest] Saved quest '%s' no longer exists; skipped."), *Data.QuestId.ToString());
			continue;
		}

		UQuestInstance* Instance = CreateInstance(Data.QuestId, Row);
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
