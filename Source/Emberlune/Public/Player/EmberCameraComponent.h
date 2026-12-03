// Emberlune - Gameplay 계층. 카메라 모드를 소유하고, 모드 사이를 전환하며 시점을 블렌드함.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Player/CameraMode.h"
#include "EmberCameraComponent.generated.h"

class UPoseableMeshComponent;
class USkeletalMeshComponent;

UCLASS(ClassGroup = (Ember), meta = (BlueprintSpawnableComponent))
class UEmberCameraComponent : public UCameraComponent
{
	GENERATED_BODY()

public:
	UEmberCameraComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 다음 모드로 전환함. 블렌드 중에 다시 누르면 목표만 바뀜: 마지막 입력이 이김. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Camera")
	void ToggleMode();

	/** bInstant면 블렌드를 건너뜀 (저장 복원 시 사용). */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Camera")
	void SetModeById(ECameraModeId ModeId, bool bInstant);

	/** 지금 시점을 확대/축소함. 양수 = 가까이. 1인칭에서는 아무 일도 없음. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Camera")
	void AddZoom(float Amount);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Camera")
	ECameraModeId GetCurrentModeId() const;

protected:
	virtual void BeginPlay() override;

private:
	void SwitchTo(int32 ModeIndex, bool bInstant);

	/** 카메라가 머리에 닿을 만큼 가까우면 머리(와 머리카락)만 숨김. 시점 모드와 상관없이 거리로 정하므로
	 *  1인칭 전환 중이나 3인칭에서 벽에 밀려 다가왔을 때도 머리 안쪽이 보이지 않음. */
	void UpdateHeadVisibility(const FVector& CameraLocation);

	/** 머리를 숨긴 동안 그림자에는 머리가 남도록, 보이지 않는 온전한 몸이 그림자를 대신 드리움. */
	void SetShadowBodyActive(USkeletalMeshComponent* Mesh, bool bActive);

	UPROPERTY(VisibleAnywhere, Instanced, Category = "Emberlune|Camera")
	TObjectPtr<UThirdPersonCameraMode> ThirdPersonMode;

	UPROPERTY(VisibleAnywhere, Instanced, Category = "Emberlune|Camera")
	TObjectPtr<UFirstPersonCameraMode> FirstPersonMode;

	UPROPERTY(Transient)
	TArray<TScriptInterface<ICameraMode>> Modes;

	UPROPERTY(Transient)
	TScriptInterface<ICameraMode> CurrentMode;

	/** 한 모드에서 다음 모드로 블렌드하는 초. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	float BlendTime = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera")
	FName HeadBone = TEXT("head");

	/** 카메라가 머리 중심에서 이 거리(cm) 안에 들어오면 머리를 숨김. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Camera", meta = (ClampMin = "0"))
	float HeadHideDistance = 32.f;

	bool bHeadHidden = false;

	/** 머리를 처음 숨길 때 만듦. 화면에는 그려지지 않고 그림자만 드리움. */
	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> ShadowBody;

	int32 CurrentModeIndex = INDEX_NONE;
	bool bIsBlending = false;
	float BlendAlpha = 1.f;

	/** 블렌드를 시작한 순간의 시점 / 지난 프레임에 적용한 시점. */
	FEmberCameraView BlendFrom;
	FEmberCameraView LastView;
	bool bHasLastView = false;
};
