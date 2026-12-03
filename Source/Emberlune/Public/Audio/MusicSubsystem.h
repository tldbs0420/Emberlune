// Emberlune - Service 계층. 월드마다 배경음악을 고름: 메인 메뉴 곡, 게임 맵은 낮/밤 곡.
// UWorldTimeSubsystem::OnDayPhaseChanged를 구독해 교차 페이드함 (Observer). 곡은 DT_Sound가 정함.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/EmberTypes.h"
#include "MusicSubsystem.generated.h"

class UAudioComponent;

UCLASS()
class UMusicSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	UFUNCTION()
	void HandleDayPhaseChanged(EDayPhase Phase);

	/** 지금 곡을 서서히 끄고 새 곡을 켬. 같은 곡이면 아무것도 안 함. */
	void PlayMusic(FName SoundId);

	UPROPERTY()
	TObjectPtr<UAudioComponent> Current;

	FName CurrentId;
};
