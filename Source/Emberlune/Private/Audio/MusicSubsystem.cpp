#include "Audio/MusicSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Audio/EmberSoundSubsystem.h"
#include "Dialogue/DialogueSubsystem.h"
#include "Player/EmberGameMode.h"
#include "Player/EmberMenuGameMode.h"
#include "World/WorldTimeSubsystem.h"

namespace
{
	constexpr float MusicFadeSeconds = 4.f;
}

bool UMusicSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMusicSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Seamless Travel 중간의 빈 월드처럼 둘 다 아닌 월드는 조용히 둠.
	if (InWorld.GetAuthGameMode<AEmberMenuGameMode>())
	{
		PlayMusic(EmberSounds::MusicMainMenu);
	}
	else if (InWorld.GetAuthGameMode<AEmberGameMode>())
	{
		if (UWorldTimeSubsystem* Time = InWorld.GetSubsystem<UWorldTimeSubsystem>())
		{
			// 첫 곡은 새 게임/불러오기가 시각을 정할 때(SetTime) 오는 알림으로 시작함.
			Time->OnDayPhaseChanged.AddDynamic(this, &UMusicSubsystem::HandleDayPhaseChanged);
		}
		if (UDialogueSubsystem* Dialogue = InWorld.GetGameInstance()->GetSubsystem<UDialogueSubsystem>())
		{
			Dialogue->OnDialogueStarted.AddUniqueDynamic(this, &UMusicSubsystem::HandleDialogueStarted);
			Dialogue->OnDialogueEnded.AddUniqueDynamic(this, &UMusicSubsystem::HandleDialogueEnded);
		}
	}
}

void UMusicSubsystem::Deinitialize()
{
	// 대화 시스템은 GameInstance 수명이라 맵을 넘어 남으므로 구독을 풀어 둠.
	const UWorld* World = GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	if (UDialogueSubsystem* Dialogue = GameInstance ? GameInstance->GetSubsystem<UDialogueSubsystem>() : nullptr)
	{
		Dialogue->OnDialogueStarted.RemoveAll(this);
		Dialogue->OnDialogueEnded.RemoveAll(this);
	}

	if (Current)
	{
		Current->Stop();
		Current = nullptr;
	}
	Super::Deinitialize();
}

void UMusicSubsystem::HandleDayPhaseChanged(EDayPhase Phase)
{
	PlayMusic(Phase == EDayPhase::Day ? EmberSounds::MusicDay : EmberSounds::MusicNight);
}

void UMusicSubsystem::HandleDialogueStarted(ANPCCharacter* NPC)
{
	SetDucked(true);
}

void UMusicSubsystem::HandleDialogueEnded(ANPCCharacter* NPC)
{
	SetDucked(false);
}

void UMusicSubsystem::SetDucked(bool bInDucked)
{
	bDucked = bInDucked;
	if (Current)
	{
		Current->AdjustVolume(DuckFadeSeconds, bDucked ? DuckedVolume : 1.f);
	}
}

void UMusicSubsystem::PlayMusic(FName SoundId)
{
	if (SoundId == CurrentId)
	{
		return;
	}
	CurrentId = SoundId;

	const UGameInstance* GameInstance = GetWorld()->GetGameInstance();
	UEmberSoundSubsystem* Sounds = GameInstance ? GameInstance->GetSubsystem<UEmberSoundSubsystem>() : nullptr;
	UAudioComponent* Next = Sounds ? Sounds->SpawnMusic(SoundId, GetWorld()) : nullptr;

	// 낮과 밤이 같은 곡이면 끊지 않고 이어서 틈.
	if (Current && Next && Current->Sound == Next->Sound)
	{
		Next->DestroyComponent();
		return;
	}

	if (Current)
	{
		Current->FadeOut(MusicFadeSeconds, 0.f);
		Current = nullptr;
	}

	Current = Next;
	if (Current)
	{
		Current->FadeIn(MusicFadeSeconds, bDucked ? DuckedVolume : 1.f);
	}
}
