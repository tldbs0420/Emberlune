#include "Dialogue/DialogueSubsystem.h"
#include "Emberlune.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Core/EmberConditions.h"
#include "Core/EmberDataSettings.h"
#include "Core/EmberGameplayTags.h"
#include "Core/GameEventSubsystem.h"
#include "Dialogue/AmbientConversationSubsystem.h"
#include "NPC/NPCAIController.h"
#include "NPC/NPCCharacter.h"
#include "NPC/NPCScheduleComponent.h"
#include "Quest/QuestSubsystem.h"
#include "Save/EmberSaveGame.h"
#include "Save/SaveSubsystem.h"

void UDialogueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Collection.InitializeDependency<UGameEventSubsystem>();

	if (USaveSubsystem* Save = Collection.InitializeDependency<USaveSubsystem>())
	{
		Save->RegisterParticipant(this);
	}

	// Quest progress changes which topics/responses are available.
	if (UQuestSubsystem* Quests = Collection.InitializeDependency<UQuestSubsystem>())
	{
		Quests->OnQuestUpdated.AddDynamic(this, &UDialogueSubsystem::HandleQuestUpdated);
	}

	const UEmberDataSettings* Settings = UEmberDataSettings::Get();
	TopicTable = Settings->TopicTable.LoadSynchronous();
	InfoTable = Settings->InfoTable.LoadSynchronous();

	if (!TopicTable || !InfoTable)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Dialogue] Topic/Info tables are not set in Project Settings > Game > Emberlune."));
	}
}

void UDialogueSubsystem::Deinitialize()
{
	EndDialogue();
	Super::Deinitialize();
}

// ---------------------------------------------------------------- Data lookup

bool UDialogueSubsystem::PickInfo(FName TopicId, FDialogueInfoRow& OutInfo) const
{
	if (!InfoTable || TopicId.IsNone())
	{
		return false;
	}

	const UGameInstance* GameInstance = GetGameInstance();

	bool bFound = false;
	bool bBestSaid = true;
	int32 BestPriority = 0;

	InfoTable->ForeachRow<FDialogueInfoRow>(TEXT("DialogueInfo"), [&](const FName& Key, const FDialogueInfoRow& Row)
	{
		if (Row.TopicId != TopicId)
		{
			return;
		}

		const FName Id = Row.InfoId.IsNone() ? Key : Row.InfoId;
		const bool bSaid = SaidInfoIds.Contains(Id);
		if (Row.bSayOnce && bSaid)
		{
			return;
		}
		if (!FEmberConditions::EvaluateAll(GameInstance, Row.Conditions))
		{
			return;
		}

		// Highest priority wins; on a tie a response not heard yet is preferred.
		const bool bBetter = !bFound
			|| Row.Priority > BestPriority
			|| (Row.Priority == BestPriority && bBestSaid && !bSaid);
		if (bBetter)
		{
			OutInfo = Row;
			OutInfo.InfoId = Id;
			BestPriority = Row.Priority;
			bBestSaid = bSaid;
			bFound = true;
		}
	});

	return bFound;
}

bool UDialogueSubsystem::FindTopic(FName TopicId, FDialogueTopicRow& OutTopic) const
{
	if (!TopicTable || TopicId.IsNone())
	{
		return false;
	}

	bool bFound = false;
	TopicTable->ForeachRow<FDialogueTopicRow>(TEXT("DialogueTopic"), [&](const FName& Key, const FDialogueTopicRow& Row)
	{
		const FName Id = Row.TopicId.IsNone() ? Key : Row.TopicId;
		if (!bFound && Id == TopicId)
		{
			OutTopic = Row;
			OutTopic.TopicId = Id;
			bFound = true;
		}
	});
	return bFound;
}

TArray<FDialogueTopicView> UDialogueSubsystem::BuildTopicViews(FName NPCId, const TArray<FName>& Choices) const
{
	TArray<FDialogueTopicView> Views;
	if (!TopicTable || NPCId.IsNone())
	{
		return Views;
	}

	struct FSortable
	{
		FDialogueTopicView View;
		int32 Priority = 0;
	};
	TArray<FSortable> Sortables;

	TopicTable->ForeachRow<FDialogueTopicRow>(TEXT("DialogueTopic"), [&](const FName& Key, const FDialogueTopicRow& Row)
	{
		if (Row.NPCId != NPCId)
		{
			return;
		}

		const FName Id = Row.TopicId.IsNone() ? Key : Row.TopicId;

		// Either the sub-choices of the last response, or the root list.
		if (Choices.Num() > 0 ? !Choices.Contains(Id) : Row.bChoiceOnly)
		{
			return;
		}

		// A topic is offered only while it has a response whose conditions pass.
		FDialogueInfoRow Info;
		if (!PickInfo(Id, Info))
		{
			return;
		}

		FSortable& Item = Sortables.AddDefaulted_GetRef();
		Item.View.TopicId = Id;
		Item.View.PromptText = Row.PromptText;
		Item.View.bAlreadySaid = SaidInfoIds.Contains(Info.InfoId);
		Item.Priority = Row.Priority;
	});

	Sortables.StableSort([](const FSortable& A, const FSortable& B)
	{
		return A.Priority > B.Priority;
	});

	for (const FSortable& Item : Sortables)
	{
		Views.Add(Item.View);
	}
	return Views;
}

bool UDialogueSubsystem::HasAnyTopic(const ANPCCharacter* NPC) const
{
	return NPC && BuildTopicViews(NPC->GetNPCId(), TArray<FName>()).Num() > 0;
}

// ---------------------------------------------------------------- Flow

bool UDialogueSubsystem::StartDialogue(ANPCCharacter* NPC, AActor* Interactor)
{
	if (!IsValid(NPC) || ActiveNPC.IsValid())
	{
		return false;
	}

	// If the NPC is chatting with another NPC, that conversation is wound up first.
	if (const UWorld* World = NPC->GetWorld())
	{
		if (UAmbientConversationSubsystem* Ambient = World->GetSubsystem<UAmbientConversationSubsystem>())
		{
			Ambient->Interrupt(NPC);
		}
	}

	ActiveNPC = NPC;
	ActiveInteractor = Interactor;
	ChoiceTopicIds.Reset();
	CurrentTopics.Reset();
	bIsSpeaking = false;
	LineIndex = INDEX_NONE;

	NPC->SetTalking(true);
	if (ANPCAIController* AI = Cast<ANPCAIController>(NPC->GetController()))
	{
		AI->PauseForConversation(true);
		AI->FocusOn(Interactor);
	}

	GetGameInstance()->GetTimerManager().SetTimer(RangeTimer, this, &UDialogueSubsystem::CheckRange, 0.5f, true);

	OnDialogueStarted.Broadcast(NPC);
	RefreshTopics();
	return true;
}

void UDialogueSubsystem::RefreshTopics()
{
	const ANPCCharacter* NPC = ActiveNPC.Get();
	if (!NPC)
	{
		return;
	}

	CurrentTopics = BuildTopicViews(NPC->GetNPCId(), ChoiceTopicIds);

	// None of the offered choices is available (any more): fall back to the root list.
	if (CurrentTopics.Num() == 0 && ChoiceTopicIds.Num() > 0)
	{
		ChoiceTopicIds.Reset();
		CurrentTopics = BuildTopicViews(NPC->GetNPCId(), ChoiceTopicIds);
	}

	OnTopicsChanged.Broadcast(CurrentTopics);
}

void UDialogueSubsystem::SelectTopic(FName TopicId)
{
	if (!ActiveNPC.IsValid() || bIsSpeaking)
	{
		return;
	}

	// Only topics that are on the current list can be chosen.
	const bool bOffered = CurrentTopics.ContainsByPredicate([TopicId](const FDialogueTopicView& View)
	{
		return View.TopicId == TopicId;
	});

	FDialogueInfoRow Info;
	if (!bOffered || !PickInfo(TopicId, Info))
	{
		return;
	}

	CurrentInfo = Info;
	CurrentTopicId = TopicId;
	LineIndex = INDEX_NONE;
	bIsSpeaking = true;

	AdvanceLine();
}

void UDialogueSubsystem::AdvanceLine()
{
	if (!bIsSpeaking)
	{
		return;
	}

	FTimerManager& Timers = GetGameInstance()->GetTimerManager();
	Timers.ClearTimer(LineTimer);

	const ANPCCharacter* NPC = ActiveNPC.Get();
	if (!NPC)
	{
		EndDialogue();
		return;
	}

	++LineIndex;
	if (!CurrentInfo.Lines.IsValidIndex(LineIndex))
	{
		FinishResponse();
		return;
	}

	const FText& Line = CurrentInfo.Lines[LineIndex];
	const float Duration = FMath::Max(MinLineSeconds, Line.ToString().Len() * SecondsPerCharacter);

	Timers.SetTimer(LineTimer, this, &UDialogueSubsystem::AdvanceLine, Duration, false);
	OnResponseLine.Broadcast(NPC->GetDisplayName(), Line, Duration);
}

void UDialogueSubsystem::FinishResponse()
{
	bIsSpeaking = false;
	LineIndex = INDEX_NONE;

	const FDialogueInfoRow Finished = CurrentInfo;
	const FName FinishedTopicId = CurrentTopicId;
	CurrentInfo = FDialogueInfoRow();
	CurrentTopicId = NAME_None;

	SaidInfoIds.Add(Finished.InfoId);

	// e.g. Event.Quest.Accept / Event.Quest.Report: the quest system reacts; dialogue does not know quests.
	if (Finished.EventTag.IsValid())
	{
		if (UGameEventSubsystem* Events = GetGameInstance()->GetSubsystem<UGameEventSubsystem>())
		{
			Events->Publish(FGameEvent(Finished.EventTag, Finished.EventTargetId, ActiveInteractor.Get()));
		}
	}

	if (!ActiveNPC.IsValid())
	{
		return;
	}

	if (Finished.bGoodbye)
	{
		EndDialogue();
		return;
	}

	FDialogueTopicRow Topic;
	ChoiceTopicIds = FindTopic(FinishedTopicId, Topic) ? Topic.ChoiceTopicIds : TArray<FName>();
	RefreshTopics();
}

void UDialogueSubsystem::EndDialogue()
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		GameInstance->GetTimerManager().ClearTimer(LineTimer);
		GameInstance->GetTimerManager().ClearTimer(RangeTimer);
	}

	ANPCCharacter* NPC = ActiveNPC.Get();
	AActor* Interactor = ActiveInteractor.Get();
	const bool bWasActive = ActiveNPC.IsValid() || ActiveNPC.IsStale();

	// Clear all per-dialogue state first so nothing is left over for the next dialogue.
	ActiveNPC.Reset();
	ActiveInteractor.Reset();
	ChoiceTopicIds.Reset();
	CurrentTopics.Reset();
	CurrentInfo = FDialogueInfoRow();
	CurrentTopicId = NAME_None;
	LineIndex = INDEX_NONE;
	bIsSpeaking = false;

	if (!bWasActive)
	{
		return;
	}

	FName NPCId;
	if (NPC)
	{
		NPCId = NPC->GetNPCId();
		NPC->SetTalking(false);

		if (ANPCAIController* AI = Cast<ANPCAIController>(NPC->GetController()))
		{
			AI->FocusOn(nullptr);
			AI->PauseForConversation(false);
		}
		NPC->GetSchedule()->ApplyCurrentSchedule();
	}

	// Subscribers (screen, subtitles, input lock) are always told, even if the NPC is already gone.
	OnDialogueEnded.Broadcast(NPC);

	if (!NPCId.IsNone())
	{
		if (UGameInstance* GameInstance = GetGameInstance())
		{
			if (UGameEventSubsystem* Events = GameInstance->GetSubsystem<UGameEventSubsystem>())
			{
				Events->Publish(FGameEvent(EmberTags::Event_Dialogue_Ended, NPCId, Interactor));
			}
		}
	}
}

void UDialogueSubsystem::CheckRange()
{
	const ANPCCharacter* NPC = ActiveNPC.Get();
	const AActor* Interactor = ActiveInteractor.Get();

	// The NPC was unloaded or the player walked away.
	if (!NPC || (Interactor && FVector::DistSquared(NPC->GetActorLocation(), Interactor->GetActorLocation()) > FMath::Square(MaxDialogueDistance)))
	{
		EndDialogue();
	}
}

void UDialogueSubsystem::HandleQuestUpdated(FName QuestId)
{
	if (ActiveNPC.IsValid() && !bIsSpeaking)
	{
		RefreshTopics();
	}
}

void UDialogueSubsystem::ResetAll()
{
	EndDialogue();
	SaidInfoIds.Reset();
}

// ---------------------------------------------------------------- Save

void UDialogueSubsystem::WriteTo(UEmberSaveGame& Out)
{
	Out.SaidInfoIds = SaidInfoIds;
}

void UDialogueSubsystem::ReadFrom(const UEmberSaveGame& In)
{
	EndDialogue();
	SaidInfoIds = In.SaidInfoIds;
}
