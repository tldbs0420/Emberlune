// Emberlune - Gameplay 계층. 바닥 재질에 맞는 발소리를 냄 (플레이어와 NPC 공용).
// 언제 낼지는 애니메이션 시퀀스의 UAnimNotify_Footstep이 정하고, 착지 소리만 여기서 직접 냄.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FootstepComponent.generated.h"

UCLASS()
class UFootstepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** 발이 땅에 닿음 (UAnimNotify_Footstep이 호출). */
	void HandleStep();

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleLanded(const FHitResult& Hit);

	/** Suffix: 걷기 = 없음, 달리기 = _Run, 착지 = _Land (예: Footstep_Grass_Run). */
	void PlayFootstep(const TCHAR* Suffix);

	/** 발밑 바닥에 맞는 소리 ID. 바닥이 없으면 None. */
	FName FindSurfaceSound(FVector& OutLocation) const;

	/** 이 속도보다 빠르면 달리기 소리를 냄. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Footstep", meta = (ClampMin = "0"))
	float RunSoundSpeed = 450.f;

	/** 걷기와 달리기가 섞일 때 두 시퀀스의 노티파이가 겹쳐 나지 않게 하는 최소 간격(초). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Footstep", meta = (ClampMin = "0"))
	float MinStepInterval = 0.2f;

	double LastStepTime = -1.0;
};
