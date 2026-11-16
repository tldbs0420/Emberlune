#include "Dialogue/AmbientConversationSubsystem.h"
#include "Emberlune.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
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
		// Optional content: a world without NPC-to-NPC conversations is valid.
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
	LineTable->ForeachRow<FAmbientLineRow>(TEXT("AmbientLine"), [&RowsByConversation](const FName& Key, const FAmbientLineRow& Row)
	{
		RowsByConversation.FindOrAdd(Row.ConversationId).Add(&Row);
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
			Def.Lines.Add({ Row->Speaker, Row->Text });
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

// ---------------------------------------------------------------- NPC registry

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

// ---------------------------------------------------------------- Flow

FActiveConversation* UAmbientConversationSubsystem::FindActive(FName ConversationId)
{
	return Active.FindByPredicate([ConversationId](const FActiveConversation& Conversation)
	{
		return Conversation.ConversationId == ConversationId;
	});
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

	// Every participant must be loaded, free and close to the others.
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

	// A participant was unloaded.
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

	// Lines name their speaker by NPCId (checked against the participants at load).
	const FAmbientLineDef& Line = Conversation->Lines[Conversation->LineIndex];
	int32 SpeakerIndex = Conversation->Participants.IndexOfByPredicate([&Line](const TWeakObjectPtr<ANPCCharacter>& Participant)
	{
		return Participant.IsValid() && Participant->GetNPCId() == Line.Speaker;
	});
	SpeakerIndex = FMath::Max(SpeakerIndex, 0);
	ANPCCharacter* Speaker = Conversation->Participants[SpeakerIndex].Get();

	// Listeners look at the speaker; the speaker looks at the first other participant.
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

	const float Duration = FMath::Clamp(Line.Text.ToString().Len() * 0.07f, 2.f, 7.f);

	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle,
		FTimerDelegate::CreateUObject(this, &UAmbientConversationSubsystem::AdvanceLine, ConversationId), Duration, false);
	Conversation->LineTimer = Handle;

	// The subtitle names the speaker and is only shown when the player is near enough to overhear.
	if (IsPlayerWithin(Speaker->GetActorLocation(), SubtitleRange))
	{
		OnSubtitle.Broadcast(Speaker->GetDisplayName(), Line.Text, Duration);
	}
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

	// Take it off the list first: participation is released exactly once.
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

		// Back to the schedule.
		if (ANPCAIController* AI = Cast<ANPCAIController>(NPC->GetController()))
		{
			AI->FocusOn(nullptr);
			AI->PauseForConversation(false);
		}
		NPC->GetSchedule()->ApplyCurrentSchedule();
	}

	// Clean up stale reservations of NPCs that no longer exist.
	for (auto It = ReservedNPCs.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}

	OnSubtitleCleared.Broadcast();
}
