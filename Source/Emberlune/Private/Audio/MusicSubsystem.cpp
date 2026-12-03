#include "Audio/MusicSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Audio/EmberSoundSubsystem.h"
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
	}
}

void UMusicSubsystem::Deinitialize()
{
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

void UMusicSubsystem::PlayMusic(FName SoundId)
{
	if (SoundId == CurrentId)
	{
		return;
	}
	CurrentId = SoundId;

	if (Current)
	{
		Current->FadeOut(MusicFadeSeconds, 0.f);
		Current = nullptr;
	}

	const UGameInstance* GameInstance = GetWorld()->GetGameInstance();
	if (UEmberSoundSubsystem* Sounds = GameInstance ? GameInstance->GetSubsystem<UEmberSoundSubsystem>() : nullptr)
	{
		Current = Sounds->SpawnMusic(SoundId, GetWorld());
		if (Current)
		{
			Current->FadeIn(MusicFadeSeconds);
		}
	}
}
