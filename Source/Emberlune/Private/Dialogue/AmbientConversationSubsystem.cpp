#include "Dialogue/AmbientConversationSubsystem.h"
#include "Emberlune.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Audio/EmberSoundSubsystem.h"
#include "Core/EmberConditions.h"
#include "Core/EmberDataSettings.h"
#include "Data/EmberDataRows.h"
#include "NPC/NPCAIController.h"
#include "NPC/NPCCharacter.h"
#include "NPC/NPCScheduleComponent.h"

bool UAmbientConversationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UAmbientConversationSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	LoadContent();

	InWorld.GetTimerManager().SetTimer(SubtitleRangeTimer, this, &UAmbientConversationSubsystem::CheckSubtitleRange, 0.5f, true);

	if (Conversations.Num() > 0)
	{
		InWorld.GetTimerManager().SetTimer(ScanTimer, this, &UAmbientConversationSubsystem::ScanConversations, ScanInterval, true);
	}
}

void UAmbientConversationSubsystem::LoadContent()
{
	Conversations.Reset();
	ConversationIndexById.Reset();

	const UEmberDataSettings* Settings = UEmberDataSettings::Get();
	const UDataTable* ConversationTable = Settings->ConversationTable.LoadSynchronous();
	const UDataTable* LineTable = Settings->ConversationLineTable.LoadSynchronous();
	if (!ConversationTable || !LineTable)
	{
		// 선택 콘텐츠: NPC 간 대화가 없는 월드도 정상.
		return;
	}

	ConversationTable->ForeachRow<FAmbientConversationRow>(TEXT("AmbientConversation"), [this](const FName& Key, const FAmbientConversationRow& Row)
	{
		FAmbientConversationDef& Def = Conversations.AddDefaulted_GetRef();
		Def.ConversationId = Key;
		Def.ParticipantIds = EmberData::SplitNames(Row.Participants);
		Def.Conditions = EmberData::SplitList(Row.Conditions);
		Def.MaxParticipantDistance = Row.MaxParticipantDistance;
		ConversationIndexById.Add(Key, Conversations.Num() - 1);

		if (Def.ParticipantIds.Num() < 2)
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Data] Conversation '%s' needs at least two participants."), *Key.ToString());
		}
	});

	TMap<FName, TArray<const FAmbientLineRow*>> RowsByConversation;
	TMap<const FAmbientLineRow*, FName> LineRowNames;
	LineTable->ForeachRow<FAmbientLineRow>(TEXT("AmbientLine"), [&RowsByConversation, &LineRowNames](const FName& Key, const FAmbientLineRow& Row)
	{
		RowsByConversation.FindOrAdd(Row.ConversationId).Add(&Row);
		LineRowNames.Add(&Row, Key);
	});

	for (TPair<FName, TArray<const FAmbientLineRow*>>& Pair : RowsByConversation)
	{
		const int32* Index = ConversationIndexById.Find(Pair.Key);
		if (!Index)
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Data] ConversationLine rows refer to unknown ConversationId '%s'."), *Pair.Key.ToString());
			continue;
		}

		FAmbientConversationDef& Def = Conversations[*Index];
		Pair.Value.StableSort([](const FAmbientLineRow& A, const FAmbientLineRow& B) { return A.Order < B.Order; });
		for (const FAmbientLineRow* Row : Pair.Value)
		{
			if (!Def.ParticipantIds.Contains(Row->Speaker))
			{
				UE_LOG(LogEmberlune, Warning, TEXT("[Data] Conversation '%s': speaker '%s' is not a participant."), *Pair.Key.ToString(), *Row->Speaker.ToString());
				continue;
			}
			Def.Lines.Add({ Row->Speaker, Row->Text, LineRowNames.FindRef(Row) });
		}
	}

	for (const FAmbientConversationDef& Def : Conversations)
	{
		if (Def.Lines.Num() == 0)
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Data] Conversation '%s' has no lines in the ConversationLine table."), *Def.ConversationId.ToString());
		}
	}
}

void UAmbientConversationSubsystem::Deinitialize()
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ScanTimer);
		World->GetTimerManager().ClearTimer(SubtitleRangeTimer);
		for (FActiveConversation& Conversation : Active)
		{
			World->GetTimerManager().ClearTimer(Conversation.LineTimer);
		}
	}
	Active.Reset();
	ReservedNPCs.Reset();
	NPCsById.Reset();

	Super::Deinitialize();
}

// ---------------------------------------------------------------- NPC 등록

void UAmbientConversationSubsystem::RegisterNPC(ANPCCharacter* NPC)
{
	if (NPC && !NPC->GetNPCId().IsNone())
	{
		NPCsById.Add(NPC->GetNPCId(), NPC);
	}
}

void UAmbientConversationSubsystem::UnregisterNPC(ANPCCharacter* NPC)
{
	if (!NPC)
	{
		return;
	}

	Interrupt(NPC);

	const TWeakObjectPtr<ANPCCharacter>* Existing = NPCsById.Find(NPC->GetNPCId());
	if (Existing && Existing->Get() == NPC)
	{
		NPCsById.Remove(NPC->GetNPCId());
	}
}

ANPCCharacter* UAmbientConversationSubsystem::FindNPC(FName NPCId) const
{
	const TWeakObjectPtr<ANPCCharacter>* Found = NPCsById.Find(NPCId);
	return Found ? Found->Get() : nullptr;
}

// ---------------------------------------------------------------- 진행

FActiveConversation* UAmbientConversationSubsystem::FindActive(FName ConversationId)
{
	return Active.FindByPredicate([ConversationId](const FActiveConversation& Conversation)
	{
		return Conversation.ConversationId == ConversationId;
	});
}

void UAmbientConversationSubsystem::SayLine(ANPCCharacter* Speaker, const FText& Line, const TArray<FName>& LineIds)
{
	if (!IsValid(Speaker) || Line.IsEmpty() || Speaker->IsInAmbientConversation())
	{
		return;
	}

	float Duration = FMath::Clamp(Line.ToString().Len() * 0.07f, 2.f, 7.f);
	if (const float VoiceSeconds = PlayVoice(Speaker, LineIds); VoiceSeconds > 0.f)
	{
		Duration = VoiceSeconds + VoicePadding;
	}
	ShowHeardLine(Speaker, Line, Duration);
}

float UAmbientConversationSubsystem::PlayVoice(ANPCCharacter* Speaker, const TArray<FName>& LineIds) const
{
	const UWorld* World = GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UEmberSoundSubsystem* Sound = GameInstance ? GameInstance->GetSubsystem<UEmberSoundSubsystem>() : nullptr;
	return (Sound && Speaker && LineIds.Num() > 0) ? Sound->PlayVoice(Speaker, Speaker->GetNPCId(), LineIds) : 0.f;
}

bool UAmbientConversationSubsystem::IsPlayerWithin(const FVector& Location, float Range) const
{
	const UWorld* World = GetWorld();
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	return PlayerPawn && FVector::DistSquared(PlayerPawn->GetActorLocation(), Location) <= FMath::Square(Range);
}

void UAmbientConversationSubsystem::ScanConversations()
{
	for (const FAmbientConversationDef& Def : Conversations)
	{
		TryStart(Def.ConversationId);
	}
}

bool UAmbientConversationSubsystem::TryStart(FName ConversationId)
{
	const UWorld* World = GetWorld();
	const int32* DefIndex = ConversationIndexById.Find(ConversationId);
	if (!World || !DefIndex || FindActive(ConversationId))
	{
		return false;
	}

	const FAmbientConversationDef& Def = Conversations[*DefIndex];
	if (Def.ParticipantIds.Num() < 2 || Def.Lines.Num() == 0)
	{
		return false;
	}

	if (const double* LastEnd = LastEndTimes.Find(ConversationId))
	{
		if (World->GetTimeSeconds() - *LastEnd < CooldownSeconds)
		{
			return false;
		}
	}

	if (!FEmberConditions::EvaluateAll(World->GetGameInstance(), Def.Conditions))
	{
		return false;
	}

	// 모든 참가자가 로드되어 있고, 비어 있고, 서로 가까워야 함.
	TArray<ANPCCharacter*> Participants;
	for (const FName& NPCId : Def.ParticipantIds)
	{
		ANPCCharacter* NPC = FindNPC(NPCId);
		if (!NPC || NPC->IsTalking() || ReservedNPCs.Contains(NPC))
		{
			return false;
		}
		Participants.Add(NPC);
	}

	const FVector Anchor = Participants[0]->GetActorLocation();
	for (const ANPCCharacter* NPC : Participants)
	{
		if (FVector::DistSquared(Anchor, NPC->GetActorLocation()) > FMath::Square(Def.MaxParticipantDistance))
		{
			return false;
		}
	}

	if (!IsPlayerWithin(Anchor, ActivationRange))
	{
		return false;
	}

	FActiveConversation& Conversation = Active.AddDefaulted_GetRef();
	Conversation.ConversationId = ConversationId;
	Conversation.Lines = Def.Lines;

	for (ANPCCharacter* NPC : Participants)
	{
		Conversation.Participants.Add(NPC);
		ReservedNPCs.Add(NPC);
		NPC->SetInAmbientConversation(true);

		if (ANPCAIController* AI = Cast<ANPCAIController>(NPC->GetController()))
		{
			AI->PauseForConversation(true);
		}
	}

	AdvanceLine(ConversationId);
	return true;
}

void UAmbientConversationSubsystem::AdvanceLine(FName ConversationId)
{
	FActiveConversation* Conversation = FindActive(ConversationId);
	UWorld* World = GetWorld();
	if (!Conversation || !World)
	{
		return;
	}

	// 참가자가 언로드됨.
	for (const TWeakObjectPtr<ANPCCharacter>& Participant : Conversation->Participants)
	{
		if (!Participant.IsValid())
		{
			EndConversation(ConversationId, true);
			return;
		}
	}

	++Conversation->LineIndex;
	if (!Conversation->Lines.IsValidIndex(Conversation->LineIndex))
	{
		EndConversation(ConversationId, false);
		return;
	}

	// 대사는 화자를 NPCId로 지정함 (로드 시 참가자인지 검사).
	const FAmbientLineDef& Line = Conversation->Lines[Conversation->LineIndex];
	int32 SpeakerIndex = Conversation->Participants.IndexOfByPredicate([&Line](const TWeakObjectPtr<ANPCCharacter>& Participant)
	{
		return Participant.IsValid() && Participant->GetNPCId() == Line.Speaker;
	});
	SpeakerIndex = FMath::Max(SpeakerIndex, 0);
	ANPCCharacter* Speaker = Conversation->Participants[SpeakerIndex].Get();

	// 듣는 쪽은 화자를 보고, 화자는 첫 번째 다른 참가자를 봄.
	for (int32 Index = 0; Index < Conversation->Participants.Num(); ++Index)
	{
		ANPCCharacter* NPC = Conversation->Participants[Index].Get();
		ANPCAIController* AI = Cast<ANPCAIController>(NPC->GetController());
		if (!AI)
		{
			continue;
		}

		if (NPC != Speaker)
		{
			AI->FocusOn(Speaker);
		}
		else
		{
			const int32 OtherIndex = (SpeakerIndex + 1) % Conversation->Participants.Num();
			AI->FocusOn(Conversation->Participants[OtherIndex].Get());
		}
	}

	// 음성이 있으면 음성 길이만큼, 없으면 글자 수로 시간을 정함.
	float Duration = FMath::Clamp(Line.Text.ToString().Len() * 0.07f, 2.f, 7.f);
	if (const float VoiceSeconds = PlayVoice(Speaker, { Line.LineId }); VoiceSeconds > 0.f)
	{
		Duration = VoiceSeconds + VoicePadding;
	}

	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle,
		FTimerDelegate::CreateUObject(this, &UAmbientConversationSubsystem::AdvanceLine, ConversationId), Duration, false);
	Conversation->LineTimer = Handle;

	// 자막은 화자 이름을 붙이고, 플레이어가 엿들을 만큼 가까울 때만 보임.
	ShowHeardLine(Speaker, Line.Text, Duration);
}

void UAmbientConversationSubsystem::Interrupt(ANPCCharacter* NPC)
{
	if (!NPC)
	{
		return;
	}

	for (const FActiveConversation& Conversation : Active)
	{
		if (Conversation.Participants.Contains(NPC))
		{
			EndConversation(Conversation.ConversationId, true);
			return;
		}
	}
}

void UAmbientConversationSubsystem::EndConversation(FName ConversationId, bool bInterrupted)
{
	const int32 Index = Active.IndexOfByPredicate([ConversationId](const FActiveConversation& Conversation)
	{
		return Conversation.ConversationId == ConversationId;
	});
	if (Index == INDEX_NONE)
	{
		return;
	}

	// 목록에서 먼저 빼서 참가자 해제가 정확히 한 번만 일어나게 함.
	FActiveConversation Conversation = Active[Index];
	Active.RemoveAt(Index);

	UWorld* World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(Conversation.LineTimer);
		LastEndTimes.Add(ConversationId, World->GetTimeSeconds());
	}

	for (const TWeakObjectPtr<ANPCCharacter>& Participant : Conversation.Participants)
	{
		ReservedNPCs.Remove(Participant);

		ANPCCharacter* NPC = Participant.Get();
		if (!NPC)
		{
			continue;
		}

		NPC->SetInAmbientConversation(false);

		// 끊긴 대화면 말하던 음성도 멈춤.
		if (bInterrupted)
		{
			const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
			if (UEmberSoundSubsystem* Sound = GameInstance ? GameInstance->GetSubsystem<UEmberSoundSubsystem>() : nullptr)
			{
				Sound->StopVoice(NPC);
			}
		}

		// 일정으로 복귀.
		if (ANPCAIController* AI = Cast<ANPCAIController>(NPC->GetController()))
		{
			AI->FocusOn(nullptr);
			AI->PauseForConversation(false);
		}
		NPC->GetSchedule()->ApplyCurrentSchedule();
	}

	// 더 이상 존재하지 않는 NPC의 예약을 정리.
	for (auto It = ReservedNPCs.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}

	if (Conversation.Participants.Contains(SubtitleSpeaker))
	{
		ClearSubtitle();
	}
}

double UAmbientConversationSubsystem::DistanceToPlayer(const AActor* Actor) const
{
	const UWorld* World = GetWorld();
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	return (PlayerPawn && Actor) ? FVector::Dist(PlayerPawn->GetActorLocation(), Actor->GetActorLocation()) : TNumericLimits<double>::Max();
}

void UAmbientConversationSubsystem::ShowHeardLine(ANPCCharacter* Speaker, const FText& Line, float Duration)
{
	const UWorld* World = GetWorld();
	const double HearingRange = UEmberDataSettings::Get()->HearingRange;
	const double Distance = DistanceToPlayer(Speaker);
	if (!World || Distance > HearingRange)
	{
		return;
	}

	// 아직 표시 중인 다른 화자가 더 가까우면 플레이어에게는 그쪽이 들림.
	const ANPCCharacter* Current = SubtitleSpeaker.Get();
	if (Current && Current != Speaker && World->GetTimeSeconds() < SubtitleEndTime)
	{
		const double CurrentDistance = DistanceToPlayer(Current);
		if (CurrentDistance <= HearingRange && CurrentDistance < Distance)
		{
			return;
		}
	}

	SubtitleSpeaker = Speaker;
	SubtitleEndTime = World->GetTimeSeconds() + Duration;
	OnSubtitle.Broadcast(Speaker->GetDisplayName(), Line, Duration);
}

void UAmbientConversationSubsystem::CheckSubtitleRange()
{
	const UWorld* World = GetWorld();
	if (!World || !SubtitleSpeaker.IsValid() || World->GetTimeSeconds() >= SubtitleEndTime)
	{
		return;
	}

	if (DistanceToPlayer(SubtitleSpeaker.Get()) > UEmberDataSettings::Get()->HearingRange)
	{
		ClearSubtitle();
	}
}

void UAmbientConversationSubsystem::ClearSubtitle()
{
	SubtitleSpeaker.Reset();
	SubtitleEndTime = 0.0;
	OnSubtitleCleared.Broadcast();
}
