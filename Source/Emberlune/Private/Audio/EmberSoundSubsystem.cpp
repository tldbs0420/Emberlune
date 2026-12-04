#include "Audio/EmberSoundSubsystem.h"
#include "Emberlune.h"
#include "Components/AudioComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Core/EmberDataSettings.h"
#include "Data/EmberDataRows.h"
#include "Quest/QuestSubsystem.h"

void UEmberSoundSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UQuestSubsystem* Quests = Collection.InitializeDependency<UQuestSubsystem>())
	{
		Quests->OnQuestProgressed.AddDynamic(this, &UEmberSoundSubsystem::HandleQuestProgressed);
	}

	WorldAttenuation = NewObject<USoundAttenuation>(this);
	WorldAttenuation->Attenuation.AttenuationShapeExtents = FVector(400.f);
	WorldAttenuation->Attenuation.FalloffDistance = 1600.f;

	VoiceAttenuation = NewObject<USoundAttenuation>(this);
	VoiceAttenuation->Attenuation.AttenuationShapeExtents = FVector(600.f);
	VoiceAttenuation->Attenuation.FalloffDistance = 1400.f;

	LoadContent();
}

void UEmberSoundSubsystem::LoadContent()
{
	const UDataTable* SoundTable = UEmberDataSettings::Get()->SoundTable.LoadSynchronous();
	if (!SoundTable)
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Sound] Sound table is not set in Project Settings > Game > Emberlune."));
		return;
	}

	SoundTable->ForeachRow<FSoundRow>(TEXT("Sound"), [this](const FName& Key, const FSoundRow& Row)
	{
		USoundBase* Sound = Row.Sound.LoadSynchronous();
		if (!Sound || Row.SoundId.IsNone())
		{
			UE_LOG(LogEmberlune, Warning, TEXT("[Data] Sound row '%s' has no SoundId or no valid sound asset."), *Key.ToString());
			return;
		}

		FLoadedSound& Loaded = SoundsById.FindOrAdd(Row.SoundId).Variants.AddDefaulted_GetRef();
		Loaded.Sound = Sound;
		Loaded.Volume = Row.Volume;
		Loaded.PitchVariance = Row.PitchVariance;
	});

	UE_LOG(LogEmberlune, Log, TEXT("[Sound] Loaded %d sounds."), SoundsById.Num());
}

const FLoadedSound* UEmberSoundSubsystem::Pick(FName SoundId) const
{
	const FLoadedSoundGroup* Group = SoundsById.Find(SoundId);
	if (!Group || Group->Variants.IsEmpty())
	{
		UE_LOG(LogEmberlune, Verbose, TEXT("[Sound] Unknown sound '%s'."), *SoundId.ToString());
		return nullptr;
	}
	return &Group->Variants[FMath::RandHelper(Group->Variants.Num())];
}

void UEmberSoundSubsystem::PlaySoundById(FName SoundId)
{
	if (const FLoadedSound* Picked = Pick(SoundId))
	{
		// PlaySound2D는 기본이 UI 소리라 일시정지 중에도 들림.
		UGameplayStatics::PlaySound2D(GetGameInstance(), Picked->Sound, Picked->Volume,
			1.f + FMath::FRandRange(-Picked->PitchVariance, Picked->PitchVariance));
	}
}

void UEmberSoundSubsystem::PlaySoundAt(FName SoundId, const UWorld* World, const FVector& Location)
{
	if (const FLoadedSound* Picked = Pick(SoundId))
	{
		UGameplayStatics::PlaySoundAtLocation(World, Picked->Sound, Location, FRotator::ZeroRotator, Picked->Volume,
			1.f + FMath::FRandRange(-Picked->PitchVariance, Picked->PitchVariance), 0.f, WorldAttenuation);
	}
}

UAudioComponent* UEmberSoundSubsystem::SpawnMusic(FName SoundId, const UWorld* World)
{
	const FLoadedSound* Picked = Pick(SoundId);
	return Picked ? UGameplayStatics::CreateSound2D(World, Picked->Sound, Picked->Volume) : nullptr;
}

USoundBase* UEmberSoundSubsystem::FindVoice(FName NPCId, FName LineId)
{
	const FString AssetName = FString::Printf(TEXT("VO_%s_%s"), *NPCId.ToString(), *LineId.ToString());
	const FName Key(*AssetName);
	if (const TObjectPtr<USoundBase>* Cached = VoiceCache.Find(Key))
	{
		return *Cached;
	}

	FString Directory = UEmberDataSettings::Get()->VoiceDirectory;
	Directory.RemoveFromEnd(TEXT("/"));
	const FString PackageName = FString::Printf(TEXT("%s/%s/%s"), *Directory, *NPCId.ToString(), *AssetName);

	// 아직 녹음하지 않은 대사가 많으니, 없는 패키지는 로드를 시도하지 않음 (경고 로그 방지).
	USoundBase* Sound = nullptr;
	if (FPackageName::DoesPackageExist(PackageName))
	{
		Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s.%s"), *PackageName, *AssetName));
	}
	VoiceCache.Add(Key, Sound);
	return Sound;
}

float UEmberSoundSubsystem::PlayVoice(AActor* Speaker, FName NPCId, const TArray<FName>& LineIds)
{
	StopVoice(Speaker);
	if (!IsValid(Speaker))
	{
		return 0.f;
	}

	// 사라진 화자의 기록 정리.
	for (auto It = Voices.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	FVoicePlayback Playback;
	float TotalSeconds = 0.f;
	for (const FName LineId : LineIds)
	{
		if (USoundBase* Sound = FindVoice(NPCId, LineId))
		{
			TotalSeconds += Sound->GetDuration() + (Playback.Queue.IsEmpty() ? 0.f : VoiceGap);
			Playback.Queue.Add(Sound);
		}
	}

	if (Playback.Queue.IsEmpty())
	{
		return 0.f;
	}

	Voices.Add(Speaker, MoveTemp(Playback));
	PlayNextVoice(Speaker);
	return TotalSeconds;
}

void UEmberSoundSubsystem::PlayNextVoice(TWeakObjectPtr<AActor> Speaker)
{
	FVoicePlayback* Playback = Voices.Find(Speaker);
	AActor* Actor = Speaker.Get();
	if (!Playback || !Actor)
	{
		Voices.Remove(Speaker);
		return;
	}

	++Playback->Index;
	if (!Playback->Queue.IsValidIndex(Playback->Index))
	{
		Voices.Remove(Speaker);
		return;
	}

	// 머리 높이쯤에서 들리게 하고, 화자를 따라 움직임.
	USoundBase* Sound = Playback->Queue[Playback->Index];
	Playback->Component = UGameplayStatics::SpawnSoundAttached(Sound, Actor->GetRootComponent(), NAME_None,
		FVector(0.f, 0.f, 60.f), EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed*/ true,
		UEmberDataSettings::Get()->VoiceVolume, 1.f, 0.f, VoiceAttenuation);

	if (Playback->Queue.IsValidIndex(Playback->Index + 1))
	{
		Actor->GetWorldTimerManager().SetTimer(Playback->NextTimer,
			FTimerDelegate::CreateUObject(this, &UEmberSoundSubsystem::PlayNextVoice, Speaker),
			Sound->GetDuration() + VoiceGap, false);
	}
}

void UEmberSoundSubsystem::StopVoice(AActor* Speaker)
{
	FVoicePlayback Playback;
	if (!Speaker || !Voices.RemoveAndCopyValue(Speaker, Playback))
	{
		return;
	}

	Speaker->GetWorldTimerManager().ClearTimer(Playback.NextTimer);
	if (UAudioComponent* Component = Playback.Component.Get())
	{
		Component->Stop();
	}
}

void UEmberSoundSubsystem::HandleQuestProgressed(FName QuestId, EQuestProgress Progress)
{
	switch (Progress)
	{
	case EQuestProgress::Accepted:
		PlaySoundById(EmberSounds::QuestAccept);
		break;
	case EQuestProgress::ObjectiveUpdated:
		PlaySoundById(EmberSounds::QuestUpdate);
		break;
	case EQuestProgress::Completed:
		PlaySoundById(EmberSounds::QuestComplete);
		break;
	}
}
