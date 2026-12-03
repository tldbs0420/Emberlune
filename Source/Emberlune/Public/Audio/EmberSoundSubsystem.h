// Emberlune - Service 계층. 소리를 ID로 재생함. 어떤 파일을 쓸지는 DT_Sound가 정하고,
// 같은 SoundId를 가진 행이 여럿이면 하나를 무작위로 고름 (발소리).
// 퀘스트 소리는 UQuestSubsystem의 이벤트를 구독해 재생하므로 퀘스트 쪽은 소리를 모름 (Observer).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/EmberTypes.h"
#include "EmberSoundSubsystem.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/** 코드에서 재생하는 소리 ID (DT_Sound의 SoundId 열). */
namespace EmberSounds
{
	inline const FName MenuOpen(TEXT("UI_Open"));
	inline const FName MenuClose(TEXT("UI_Close"));
	inline const FName QuestAccept(TEXT("Quest_Accept"));
	inline const FName QuestUpdate(TEXT("Quest_Update"));
	inline const FName QuestComplete(TEXT("Quest_Complete"));
	inline const FName DoorOpen(TEXT("Door_Open"));
	inline const FName DoorClose(TEXT("Door_Close"));
	inline const FName LeverPull(TEXT("Lever_Pull"));
	inline const FName FootstepGrass(TEXT("Footstep_Grass"));
	inline const FName FootstepStone(TEXT("Footstep_Stone"));
	inline const FName MusicMainMenu(TEXT("Music_MainMenu"));
	inline const FName MusicDay(TEXT("Music_Day"));
	inline const FName MusicNight(TEXT("Music_Night"));
}

/** 로드해 둔 소리 하나 (DT_Sound의 한 행). */
USTRUCT()
struct FLoadedSound
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<USoundBase> Sound;

	float Volume = 1.f;
	float PitchVariance = 0.f;
};

USTRUCT()
struct FLoadedSoundGroup
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FLoadedSound> Variants;
};

UCLASS()
class UEmberSoundSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 화면 전체에 들리는 2D 재생. 표에 없는 ID면 아무 소리도 내지 않음. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Sound")
	void PlaySoundById(FName SoundId);

	/** 월드의 한 지점에서 재생. 멀어지면 작아짐. */
	void PlaySoundAt(FName SoundId, const UWorld* World, const FVector& Location);

	/** 배경음악용 컴포넌트를 만듦 (재생은 호출한 쪽이 시작). */
	UAudioComponent* SpawnMusic(FName SoundId, const UWorld* World);

private:
	UFUNCTION()
	void HandleQuestProgressed(FName QuestId, EQuestProgress Progress);

	/** Sound 표를 읽고 소리를 미리 로드함 (첫 재생이 늦지 않게). */
	void LoadContent();

	const FLoadedSound* Pick(FName SoundId) const;

	UPROPERTY()
	TMap<FName, FLoadedSoundGroup> SoundsById;

	/** 월드 소리 공용 감쇠. */
	UPROPERTY()
	TObjectPtr<USoundAttenuation> WorldAttenuation;
};
