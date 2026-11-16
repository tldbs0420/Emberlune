#include "Dialogue/AmbientConversationSubsystem.h"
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

	ConversationTable = UEmberDataSettings::Get()->ConversationTable.LoadSynchronous();

	if (ConversationTable)
	{
		InWorld.GetTimerManager().SetTimer(ScanTimer, this, &UAmbientConversationSubsystem::ScanConversations, ScanInterval, true);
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
	if (!ConversationTable)
	{
		return;
	}

	for (const FName& ConversationId : ConversationTable->GetRowNames())
	{
		TryStart(ConversationId);
	}
}

bool UAmbientConversationSubsystem::TryStart(FName ConversationId)
{
	const UWorld* World = GetWorld();
	if (!World || !ConversationTable || FindActive(ConversationId))
	{
		return false;
	}

	const FAmbientConversationRow* Row = ConversationTable->FindRow<FAmbientConversationRow>(ConversationId, TEXT("AmbientConversation"), false);
	if (!Row || Row->ParticipantNPCIds.Num() < 2 || Row->Lines.Num() == 0)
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

	if (!FEmberConditions::EvaluateAll(World->GetGameInstance(), Row->Conditions))
	{
		return false;
	}

	// Every participant must be loaded, free and close to the others.
	TArray<ANPCCharacter*> Participants;
	for (const FName& NPCId : Row->ParticipantNPCIds)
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
		if (FVector::DistSquared(Anchor, NPC->GetActorLocation()) > FMath::Square(Row->MaxParticipantDistance))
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
	Conversation.Lines = Row->Lines;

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

	// "SpeakerIndex|Text"
	FString SpeakerString;
	FString Text;
	const FString& Raw = Conversation->Lines[Conversation->LineIndex];
	if (!Raw.Split(TEXT("|"), &SpeakerString, &Text))
	{
		SpeakerString = TEXT("0");
		Text = Raw;
	}
	const int32 SpeakerIndex = FMath::Clamp(FCString::Atoi(*SpeakerString), 0, Conversation->Participants.Num() - 1);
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

	const float Duration = FMath::Clamp(Text.Len() * 0.07f, 2.f, 7.f);

	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle,
		FTimerDelegate::CreateUObject(this, &UAmbientConversationSubsystem::AdvanceLine, ConversationId), Duration, false);
	Conversation->LineTimer = Handle;

	// The subtitle names the speaker and is only shown when the player is near enough to overhear.
	if (IsPlayerWithin(Speaker->GetActorLocation(), SubtitleRange))
	{
		OnSubtitle.Broadcast(Speaker->GetDisplayName(), FText::FromString(Text), Duration);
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
