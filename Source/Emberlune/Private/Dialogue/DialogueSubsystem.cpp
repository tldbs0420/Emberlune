#include "Dialogue/DialogueSubsystem.h"
#include "Emberlune.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Audio/EmberSoundSubsystem.h"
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

	// 퀘스트 진행에 따라 고를 수 있는 토픽/응답이 바뀜.
	if (UQuestSubsystem* Quests = Collection.InitializeDependency<UQuestSubsystem>())
	{
		Quests->OnQuestUpdated.AddDynamic(this, &UDialogueSubsystem::HandleQuestUpdated);
	}

	LoadContent();

	GetGameInstance()->GetTimerManager().SetTimer(GreetTimer, this, &UDialogueSubsystem::UpdateGreetings, GreetCheckInterval, true);
}

void UDialogueSubsystem::LoadContent()
{
	Topics.Reset();
	TopicIndexById.Reset();
	InfosByTopic.Reset();

	const UEmberDataSettings* Settings = UEmberDataSettings::Get();
	const UDataTable* TopicTable = Settings->TopicTable.LoadSynchronous();
	const UDataTable* InfoTable = Settings->InfoTable.LoadSynchronous();
	const UDataTable* LineTable = Settings->DialogueLineTable.LoadSynchronous();

	if (!TopicTable || !InfoTable || !LineTable)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Dialogue] Topic/Info/DialogueLine tables are not set in Project Settings > Game > Emberlune."));
		return;
	}

	// 토픽 (행 이름 = TopicId).
	TopicTable->ForeachRow<FDialogueTopicRow>(TEXT("DialogueTopic"), [this](const FName& Key, const FDialogueTopicRow& Row)
	{
		FDialogueTopicDef& Def = Topics.AddDefaulted_GetRef();
		Def.TopicId = Key;
		Def.NPCId = Row.NPCId;
		Def.PromptText = Row.PromptText;
		Def.Priority = Row.Priority;
		Def.ChoiceTopicIds = EmberData::SplitNames(Row.Choices);
		Def.bChoiceOnly = Row.bChoiceOnly;
		Def.bGreeting = Row.bGreeting;
		TopicIndexById.Add(Key, Topics.Num() - 1);

		if (Row.NPCId.IsNone())
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Data] DialogueTopic '%s' has no NPCId."), *Key.ToString());
		}
	});

	// 대사: InfoId별로 묶고 Order로 정렬.
	TMap<FName, TArray<const FDialogueLineRow*>> LinesByInfo;
	TMap<const FDialogueLineRow*, FName> LineRowNames;
	LineTable->ForeachRow<FDialogueLineRow>(TEXT("DialogueLine"), [&LinesByInfo, &LineRowNames](const FName& Key, const FDialogueLineRow& Row)
	{
		LinesByInfo.FindOrAdd(Row.InfoId).Add(&Row);
		LineRowNames.Add(&Row, Key);
	});

	// 응답 (행 이름 = InfoId).
	int32 InfoCount = 0;
	InfoTable->ForeachRow<FDialogueInfoRow>(TEXT("DialogueInfo"), [&](const FName& Key, const FDialogueInfoRow& Row)
	{
		FDialogueInfoDef Def;
		Def.InfoId = Key;
		Def.TopicId = Row.TopicId;
		Def.Conditions = EmberData::SplitList(Row.Conditions);
		Def.Priority = Row.Priority;
		Def.bSayOnce = Row.bSayOnce;
		Def.bGoodbye = Row.bGoodbye;
		Def.EventTargetId = Row.EventTargetId;

		if (!Row.EventTag.IsNone())
		{
			Def.EventTag = FGameplayTag::RequestGameplayTag(Row.EventTag, /*ErrorIfNotFound*/ false);
			if (!Def.EventTag.IsValid())
			{
				UE_LOG(LogEmberlune, Warning, TEXT("[Data] DialogueInfo '%s': unknown EventTag '%s'."), *Key.ToString(), *Row.EventTag.ToString());
			}
		}

		if (TArray<const FDialogueLineRow*>* Lines = LinesByInfo.Find(Key))
		{
			Lines->StableSort([](const FDialogueLineRow& A, const FDialogueLineRow& B) { return A.Order < B.Order; });
			for (const FDialogueLineRow* Line : *Lines)
			{
				Def.Lines.Add(Line->Text);
				Def.LineIds.Add(LineRowNames.FindRef(Line));
			}
			LinesByInfo.Remove(Key);
		}
		else
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Data] DialogueInfo '%s' has no lines in the DialogueLine table."), *Key.ToString());
		}

		if (!TopicIndexById.Contains(Row.TopicId))
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Data] DialogueInfo '%s' refers to unknown topic '%s'."), *Key.ToString(), *Row.TopicId.ToString());
		}

		InfosByTopic.FindOrAdd(Row.TopicId).Add(MoveTemp(Def));
		++InfoCount;
	});

	for (const TPair<FName, TArray<const FDialogueLineRow*>>& Orphan : LinesByInfo)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Data] DialogueLine rows refer to unknown InfoId '%s'."), *Orphan.Key.ToString());
	}

	for (const FDialogueTopicDef& Topic : Topics)
	{
		if (!InfosByTopic.Contains(Topic.TopicId))
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Data] DialogueTopic '%s' has no response in the DialogueInfo table."), *Topic.TopicId.ToString());
		}
		for (const FName& Choice : Topic.ChoiceTopicIds)
		{
			if (!TopicIndexById.Contains(Choice))
			{
				UE_LOG(LogEmberlune, Warning, TEXT("[Data] DialogueTopic '%s' offers unknown choice '%s'."), *Topic.TopicId.ToString(), *Choice.ToString());
			}
		}
	}

	UE_LOG(LogEmberlune, Log, TEXT("[Dialogue] Loaded %d topics and %d responses."), Topics.Num(), InfoCount);
}

void UDialogueSubsystem::Deinitialize()
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		GameInstance->GetTimerManager().ClearTimer(GreetTimer);
	}
	EndDialogue();
	Super::Deinitialize();
}

// ---------------------------------------------------------------- 데이터 조회

bool UDialogueSubsystem::PickInfo(FName TopicId, FDialogueInfoDef& OutInfo) const
{
	const TArray<FDialogueInfoDef>* Infos = InfosByTopic.Find(TopicId);
	if (!Infos)
	{
		return false;
	}

	const UGameInstance* GameInstance = GetGameInstance();

	bool bFound = false;
	bool bBestSaid = true;
	int32 BestPriority = 0;

	for (const FDialogueInfoDef& Info : *Infos)
	{
		const bool bSaid = SaidInfoIds.Contains(Info.InfoId);
		if (Info.bSayOnce && bSaid)
		{
			continue;
		}
		if (!FEmberConditions::EvaluateAll(GameInstance, Info.Conditions))
		{
			continue;
		}

		// 우선순위가 가장 높은 것이 선택되고, 같으면 아직 듣지 않은 응답을 우선.
		const bool bBetter = !bFound
			|| Info.Priority > BestPriority
			|| (Info.Priority == BestPriority && bBestSaid && !bSaid);
		if (bBetter)
		{
			OutInfo = Info;
			BestPriority = Info.Priority;
			bBestSaid = bSaid;
			bFound = true;
		}
	}

	return bFound;
}

const FDialogueTopicDef* UDialogueSubsystem::FindTopic(FName TopicId) const
{
	const int32* Index = TopicIndexById.Find(TopicId);
	return Index ? &Topics[*Index] : nullptr;
}

TArray<FDialogueTopicView> UDialogueSubsystem::BuildTopicViews(FName NPCId, const TArray<FName>& Choices) const
{
	TArray<FDialogueTopicView> Views;
	if (NPCId.IsNone())
	{
		return Views;
	}

	struct FSortable
	{
		FDialogueTopicView View;
		int32 Priority = 0;
	};
	TArray<FSortable> Sortables;

	for (const FDialogueTopicDef& Topic : Topics)
	{
		if (Topic.NPCId != NPCId || Topic.bGreeting)
		{
			continue;
		}

		// 마지막 응답의 하위 선택지 또는 최상위 목록.
		if (Choices.Num() > 0 ? !Choices.Contains(Topic.TopicId) : Topic.bChoiceOnly)
		{
			continue;
		}

		// 조건을 통과하는 응답이 있을 때만 토픽을 보여 줌.
		FDialogueInfoDef Info;
		if (!PickInfo(Topic.TopicId, Info))
		{
			continue;
		}

		FSortable& Item = Sortables.AddDefaulted_GetRef();
		Item.View.TopicId = Topic.TopicId;
		Item.View.PromptText = Topic.PromptText;
		Item.View.bAlreadySaid = SaidInfoIds.Contains(Info.InfoId);
		Item.Priority = Topic.Priority;
	}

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
	return NPC && BuildTopicViews(NPC->GetDialogueId(), TArray<FName>()).Num() > 0;
}

// ---------------------------------------------------------------- 진행

bool UDialogueSubsystem::StartDialogue(ANPCCharacter* NPC, AActor* Interactor)
{
	if (!IsValid(NPC) || ActiveNPC.IsValid())
	{
		return false;
	}

	// NPC가 다른 NPC와 대화 중이면 그 대화를 먼저 정리함.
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
	bSpeakingGreeting = false;
	PendingTopicId = NAME_None;
	LineIndex = INDEX_NONE;

	NPC->SetTalking(true);
	if (ANPCAIController* AI = Cast<ANPCAIController>(NPC->GetController()))
	{
		AI->PauseForConversation(true);
		AI->FocusOn(Interactor);
	}

	GetGameInstance()->GetTimerManager().SetTimer(RangeTimer, this, &UDialogueSubsystem::CheckRange, 0.5f, true);

	OnDialogueStarted.Broadcast(NPC);

	// NPC가 먼저 인사함. 다가올 때 이미 인사했다면 생략. 토픽 목록은
	// 인사가 끝나면 이어짐 (FinishResponse).
	const bool bAlreadyGreeted = GetGreetState(NPC) == ENPCGreetState::Greeted;
	GreetStates.Add(NPC, ENPCGreetState::Greeted);

	// NPC가 인사하는 중에도 토픽 목록은 바로 사용할 수 있음.
	RefreshTopics();
	if (!bAlreadyGreeted)
	{
		PlayGreeting(NPC->GetDialogueId());
	}
	return true;
}

bool UDialogueSubsystem::PlayGreeting(FName NPCId)
{
	for (const FDialogueTopicDef& Topic : Topics)
	{
		if (Topic.NPCId != NPCId || !Topic.bGreeting)
		{
			continue;
		}

		FDialogueInfoDef Info;
		if (PickInfo(Topic.TopicId, Info))
		{
			PlayResponse(Topic.TopicId, Info);
			bSpeakingGreeting = true;
			return true;
		}
	}
	return false;
}

void UDialogueSubsystem::PlayResponse(FName TopicId, const FDialogueInfoDef& Info)
{
	CurrentInfo = Info;
	CurrentTopicId = TopicId;
	LineIndex = INDEX_NONE;
	bIsSpeaking = true;

	AdvanceLine();
}

void UDialogueSubsystem::RefreshTopics()
{
	const ANPCCharacter* NPC = ActiveNPC.Get();
	if (!NPC)
	{
		return;
	}

	CurrentTopics = BuildTopicViews(NPC->GetDialogueId(), ChoiceTopicIds);

	// 제시한 선택지가 (더 이상) 하나도 없으면 최상위 목록으로 돌아감.
	if (CurrentTopics.Num() == 0 && ChoiceTopicIds.Num() > 0)
	{
		ChoiceTopicIds.Reset();
		CurrentTopics = BuildTopicViews(NPC->GetDialogueId(), ChoiceTopicIds);
	}

	OnTopicsChanged.Broadcast(CurrentTopics);
}

void UDialogueSubsystem::SelectTopic(FName TopicId)
{
	if (!ActiveNPC.IsValid())
	{
		return;
	}

	// 현재 목록에 있는 토픽만 고를 수 있음.
	const bool bOffered = CurrentTopics.ContainsByPredicate([TopicId](const FDialogueTopicView& View)
	{
		return View.TopicId == TopicId;
	});

	FDialogueInfoDef Info;
	if (!bOffered || !PickInfo(TopicId, Info))
	{
		return;
	}

	// 작별 인사는 NPC가 말하는 중이어도 바로 대화를 끝내고, 대사는 대화 밖에서 따로 말함.
	if (Info.bGoodbye)
	{
		SayGoodbye(Info);
		return;
	}

	if (bIsSpeaking && !bSpeakingGreeting)
	{
		return;
	}

	// 고른 토픽의 대답이 다 끝날 때까지 선택지를 숨김. 끝나면 FinishResponse가 다시 보여 줌.
	HideTopics();

	// 인사 중에 고른 토픽: 인사가 끝나는 대로 대답함 (FinishResponse).
	if (bIsSpeaking)
	{
		PendingTopicId = TopicId;
		return;
	}

	PlayResponse(TopicId, Info);
}

void UDialogueSubsystem::HideTopics()
{
	CurrentTopics.Reset();
	OnTopicsChanged.Broadcast(CurrentTopics);
}

void UDialogueSubsystem::AdvanceLine()
{
	if (!bIsSpeaking)
	{
		return;
	}

	FTimerManager& Timers = GetGameInstance()->GetTimerManager();
	Timers.ClearTimer(LineTimer);

	ANPCCharacter* NPC = ActiveNPC.Get();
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

	// 음성이 있으면 음성 길이만큼, 없으면 글자 수로 시간을 정함. 새 대사는 이전 음성을 끊음.
	const FText& Line = CurrentInfo.Lines[LineIndex];
	float Duration = FMath::Max(MinLineSeconds, Line.ToString().Len() * SecondsPerCharacter);
	if (UEmberSoundSubsystem* Sound = GetGameInstance()->GetSubsystem<UEmberSoundSubsystem>())
	{
		const float VoiceSeconds = Sound->PlayVoice(NPC, NPC->GetNPCId(), { CurrentInfo.LineIds[LineIndex] });
		if (VoiceSeconds > 0.f)
		{
			Duration = VoiceSeconds + VoicePadding;
		}
	}

	Timers.SetTimer(LineTimer, this, &UDialogueSubsystem::AdvanceLine, Duration, false);
	OnResponseLine.Broadcast(NPC->GetDisplayName(), Line, Duration);
}

void UDialogueSubsystem::FinishResponse()
{
	// 대사를 넘겨서 끝낸 경우 말하던 음성도 멈춤.
	if (UEmberSoundSubsystem* Sound = GetGameInstance()->GetSubsystem<UEmberSoundSubsystem>())
	{
		Sound->StopVoice(ActiveNPC.Get());
	}

	bIsSpeaking = false;
	bSpeakingGreeting = false;
	LineIndex = INDEX_NONE;

	const FDialogueInfoDef Finished = CurrentInfo;
	const FName FinishedTopicId = CurrentTopicId;
	CurrentInfo = FDialogueInfoDef();
	CurrentTopicId = NAME_None;

	SaidInfoIds.Add(Finished.InfoId);

	// 예: Event.Quest.Accept / Event.Quest.Report. 퀘스트 시스템이 반응하고, 대화는 퀘스트를 모름.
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
		// 방금 작별 인사를 했으니 이후 멀어질 때는 조용히 있음.
		GreetStates.Add(ActiveNPC, ENPCGreetState::Departed);
		EndDialogue();
		return;
	}

	// NPC가 인사하는 동안 고른 토픽에 지금 대답함. 선택지는 이미 숨겨져 있으므로
	// SelectTopic(현재 목록 확인)을 거치지 않고 바로 재생함.
	if (!PendingTopicId.IsNone())
	{
		const FName Pending = PendingTopicId;
		PendingTopicId = NAME_None;

		FDialogueInfoDef PendingInfo;
		if (PickInfo(Pending, PendingInfo))
		{
			if (PendingInfo.bGoodbye)
			{
				SayGoodbye(PendingInfo);
			}
			else
			{
				PlayResponse(Pending, PendingInfo);
			}
			return;
		}
	}

	const FDialogueTopicDef* Topic = FindTopic(FinishedTopicId);
	ChoiceTopicIds = Topic ? Topic->ChoiceTopicIds : TArray<FName>();
	RefreshTopics();
}

void UDialogueSubsystem::SayGoodbye(const FDialogueInfoDef& Info)
{
	ANPCCharacter* NPC = ActiveNPC.Get();
	if (!NPC)
	{
		return;
	}

	SaidInfoIds.Add(Info.InfoId);

	if (Info.EventTag.IsValid())
	{
		if (UGameEventSubsystem* Events = GetGameInstance()->GetSubsystem<UGameEventSubsystem>())
		{
			Events->Publish(FGameEvent(Info.EventTag, Info.EventTargetId, ActiveInteractor.Get()));
		}
	}

	// 방금 작별 인사를 했으니 이후 멀어질 때는 조용히 있음.
	GreetStates.Add(NPC, ENPCGreetState::Departed);

	// 대화를 먼저 끝내야(말하던 음성 정지, 대화 상태 해제) 작별 대사가 대화 밖 대사로 나옴.
	EndDialogue();

	TArray<FString> Parts;
	for (const FText& Line : Info.Lines)
	{
		Parts.Add(Line.ToString());
	}
	SayAloud(NPC, FText::FromString(FString::Join(Parts, TEXT(" "))), Info.LineIds);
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
	if (UEmberSoundSubsystem* Sound = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEmberSoundSubsystem>() : nullptr)
	{
		Sound->StopVoice(NPC);
	}
	const bool bWasActive = ActiveNPC.IsValid() || ActiveNPC.IsStale();

	// 대화별 상태를 먼저 모두 지워 다음 대화에 남는 것이 없게 함.
	ActiveNPC.Reset();
	ActiveInteractor.Reset();
	ChoiceTopicIds.Reset();
	CurrentTopics.Reset();
	CurrentInfo = FDialogueInfoDef();
	CurrentTopicId = NAME_None;
	LineIndex = INDEX_NONE;
	bIsSpeaking = false;
	bSpeakingGreeting = false;
	PendingTopicId = NAME_None;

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

	// 구독자(화면, 자막, 입력 잠금)에게는 NPC가 이미 사라졌어도 항상 알림.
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

ENPCGreetState UDialogueSubsystem::GetGreetState(const ANPCCharacter* NPC) const
{
	const ENPCGreetState* State = GreetStates.Find(TWeakObjectPtr<ANPCCharacter>(const_cast<ANPCCharacter*>(NPC)));
	return State ? *State : ENPCGreetState::None;
}

bool UDialogueSubsystem::FindGreetingText(FName NPCId, bool bFarewell, FText& OutText, TArray<FName>& OutLineIds)
{
	for (const FDialogueTopicDef& Topic : Topics)
	{
		if (Topic.NPCId != NPCId || (!bFarewell && !Topic.bGreeting))
		{
			continue;
		}

		FDialogueInfoDef Info;
		if (!PickInfo(Topic.TopicId, Info) || Info.bGoodbye != bFarewell || Info.Lines.Num() == 0)
		{
			continue;
		}

		TArray<FString> Parts;
		for (const FText& Line : Info.Lines)
		{
			Parts.Add(Line.ToString());
		}
		OutText = FText::FromString(FString::Join(Parts, TEXT(" ")));
		OutLineIds = Info.LineIds;
		SaidInfoIds.Add(Info.InfoId);
		return true;
	}
	return false;
}

void UDialogueSubsystem::SayAloud(ANPCCharacter* NPC, const FText& Text, const TArray<FName>& LineIds) const
{
	UWorld* World = NPC ? NPC->GetWorld() : nullptr;
	if (UAmbientConversationSubsystem* Ambient = World ? World->GetSubsystem<UAmbientConversationSubsystem>() : nullptr)
	{
		Ambient->SayLine(NPC, Text, LineIds);
	}
}

void UDialogueSubsystem::UpdateGreetings()
{
	const UGameInstance* GameInstance = GetGameInstance();
	const APlayerController* PlayerController = GameInstance ? GameInstance->GetFirstLocalPlayerController() : nullptr;
	const APawn* Player = PlayerController ? PlayerController->GetPawn() : nullptr;
	UWorld* World = Player ? Player->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	// 언로드된 NPC는 잊음.
	for (auto It = GreetStates.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}

	const FVector PlayerLocation = Player->GetActorLocation();
	const double MinFrontDot = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(GreetFrontAngle)));

	for (TActorIterator<ANPCCharacter> It(World); It; ++It)
	{
		ANPCCharacter* NPC = *It;
		// 대화 중인 NPC는 대화 쪽에서 처리함.
		if (NPC == ActiveNPC.Get())
		{
			continue;
		}

		const FVector ToPlayer = PlayerLocation - NPC->GetActorLocation();
		const double DistSq = ToPlayer.SizeSquared2D();
		const ENPCGreetState State = GetGreetState(NPC);

		if (State == ENPCGreetState::None)
		{
			const bool bNear = DistSq <= FMath::Square(static_cast<double>(GreetRadius));
			const bool bInFront = FVector::DotProduct(NPC->GetActorForwardVector().GetSafeNormal2D(), ToPlayer.GetSafeNormal2D()) >= MinFrontDot;
			if (bNear && bInFront && !ActiveNPC.IsValid() && !NPC->IsInAmbientConversation())
			{
				FText Greeting;
				TArray<FName> GreetingLines;
				if (FindGreetingText(NPC->GetDialogueId(), false, Greeting, GreetingLines))
				{
					SayAloud(NPC, Greeting, GreetingLines);
				}
				GreetStates.Add(NPC, ENPCGreetState::Greeted);
			}
		}
		else if (DistSq > FMath::Square(static_cast<double>(FarewellRadius)))
		{
			if (State == ENPCGreetState::Greeted && !ActiveNPC.IsValid())
			{
				FText Farewell;
				TArray<FName> FarewellLines;
				if (FindGreetingText(NPC->GetDialogueId(), true, Farewell, FarewellLines))
				{
					SayAloud(NPC, Farewell, FarewellLines);
				}
			}
			GreetStates.Remove(NPC);
		}
	}
}

void UDialogueSubsystem::CheckRange()
{
	const ANPCCharacter* NPC = ActiveNPC.Get();
	const AActor* Interactor = ActiveInteractor.Get();

	// NPC가 언로드됐거나 플레이어가 멀어짐.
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

// ---------------------------------------------------------------- 저장

void UDialogueSubsystem::WriteTo(UEmberSaveGame& Out)
{
	Out.SaidInfoIds = SaidInfoIds;
}

void UDialogueSubsystem::ReadFrom(const UEmberSaveGame& In)
{
	EndDialogue();
	SaidInfoIds = In.SaidInfoIds;
}
