// Emberlune - Service 계층. 소리를 ID로 재생함. 어떤 파일을 쓸지는 DT_Sound가 정하고,
// 같은 SoundId를 가진 행이 여럿이면 하나를 무작위로 고름 (발소리).
// 퀘스트 소리는 UQuestSubsystem의 이벤트를 구독해 재생하므로 퀘스트 쪽은 소리를 모름 (Observer).

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/EmberTypes.h"
#include "EmberSoundSubsystem.generated.h"

class AActor;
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

/** 한 화자가 말하고 있는 음성 (대사 여러 개면 차례로). */
struct FVoicePlayback
{
	TArray<USoundBase*> Queue;
	int32 Index = INDEX_NONE;
	TWeakObjectPtr<UAudioComponent> Component;
	FTimerHandle NextTimer;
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

	/** Speaker가 대사를 소리 내어 말함. 음성은 VoiceDirectory의 VO_<NPCId>_<LineId>이고,
	 *  여러 개면 이어서 재생함. Speaker가 말하던 음성은 끊음.
	 *  반환: 전체 길이(초). 음성 파일이 하나도 없으면 0 (호출한 쪽은 글자 수로 시간을 정함). */
	float PlayVoice(AActor* Speaker, FName NPCId, const TArray<FName>& LineIds);

	/** Speaker가 말하던 음성을 멈춤. */
	void StopVoice(AActor* Speaker);

private:
	UFUNCTION()
	void HandleQuestProgressed(FName QuestId, EQuestProgress Progress);

	/** Sound 표를 읽고 소리를 미리 로드함 (첫 재생이 늦지 않게). */
	void LoadContent();

	const FLoadedSound* Pick(FName SoundId) const;

	/** 음성 에셋을 찾음. 없는 파일도 nullptr로 기억해 다시 찾지 않음. */
	USoundBase* FindVoice(FName NPCId, FName LineId);

	void PlayNextVoice(TWeakObjectPtr<AActor> Speaker);

	UPROPERTY()
	TMap<FName, FLoadedSoundGroup> SoundsById;

	/** 월드 소리 공용 감쇠. */
	UPROPERTY()
	TObjectPtr<USoundAttenuation> WorldAttenuation;

	/** 음성 감쇠. 대화 거리에서는 또렷하고, 조금 떨어지면 엿듣는 정도. */
	UPROPERTY()
	TObjectPtr<USoundAttenuation> VoiceAttenuation;

	/** 에셋 이름(VO_...) → 음성. 로드한 음성을 붙잡아 둠 (FVoicePlayback은 이 캐시를 가리킴). */
	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> VoiceCache;

	TMap<TWeakObjectPtr<AActor>, FVoicePlayback> Voices;

	/** 한 화자가 대사 여러 개를 이어 말할 때 사이 쉼(초). */
	float VoiceGap = 0.25f;
};
