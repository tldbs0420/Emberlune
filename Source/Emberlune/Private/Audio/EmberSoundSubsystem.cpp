#include "Audio/EmberSoundSubsystem.h"
#include "Emberlune.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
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
