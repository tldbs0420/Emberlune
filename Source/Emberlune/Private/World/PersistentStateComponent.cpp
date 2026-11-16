#include "World/PersistentStateComponent.h"
#include "Emberlune.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "World/WorldStateSubsystem.h"

namespace
{
	UWorldStateSubsystem* GetWorldState(const UActorComponent* Component)
	{
		const UWorld* World = Component ? Component->GetWorld() : nullptr;
		const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		return GameInstance ? GameInstance->GetSubsystem<UWorldStateSubsystem>() : nullptr;
	}
}

UPersistentStateComponent::UPersistentStateComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UPersistentStateComponent::OnRegister()
{
	Super::OnRegister();

#if WITH_EDITOR
	// Placed instances get their id once, in the editor.
	const UWorld* World = GetWorld();
	if (!PersistentId.IsValid() && !IsTemplate() && World && !World->IsGameWorld())
	{
		PersistentId = FGuid::NewGuid();
		MarkPackageDirty();
	}
#endif
}

void UPersistentStateComponent::PostDuplicate(bool bDuplicateForPIE)
{
	Super::PostDuplicate(bDuplicateForPIE);

	// A duplicated actor is a different object and needs its own id (PIE copies keep theirs).
	if (!bDuplicateForPIE && !IsTemplate())
	{
		PersistentId = FGuid::NewGuid();
	}
}

#if WITH_EDITOR
void UPersistentStateComponent::PostEditImport()
{
	Super::PostEditImport();

	// Copy/paste in the editor.
	if (!IsTemplate())
	{
		PersistentId = FGuid::NewGuid();
	}
}
#endif

void UPersistentStateComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!PersistentId.IsValid())
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[WorldState] %s has no PersistentId; its state will not persist."), *GetNameSafe(GetOwner()));
		return;
	}

	if (UWorldStateSubsystem* WorldState = GetWorldState(this))
	{
		WorldState->Register(this);
	}
}

void UPersistentStateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorldStateSubsystem* WorldState = GetWorldState(this))
	{
		WorldState->Unregister(this);
	}

	Super::EndPlay(EndPlayReason);
}

FObjectStateRecord UPersistentStateComponent::CaptureState() const
{
	return OnCapture.IsBound() ? OnCapture.Execute() : FObjectStateRecord();
}

void UPersistentStateComponent::ApplyState(const FObjectStateRecord& Record)
{
	bRestored = true;
	OnApply.ExecuteIfBound(Record);
}

void UPersistentStateComponent::CommitState()
{
	if (UWorldStateSubsystem* WorldState = GetWorldState(this))
	{
		WorldState->Record(PersistentId, CaptureState());
	}
}
