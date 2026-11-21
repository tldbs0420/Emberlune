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
	// 배치된 인스턴스는 에디터에서 한 번만 id를 받음.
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

	// 복제된 액터는 다른 오브젝트이므로 자기 id가 필요함 (PIE 복사본은 원래 id를 유지).
	if (!bDuplicateForPIE && !IsTemplate())
	{
		PersistentId = FGuid::NewGuid();
	}
}

#if WITH_EDITOR
void UPersistentStateComponent::PostEditImport()
{
	Super::PostEditImport();

	// 에디터에서 복사/붙여넣기.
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
