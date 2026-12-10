// Emberlune - Gameplay 계층. 플레이어가 사용할 수 있는 월드 오브젝트의 부모 클래스 (Template Method):
// Interact()가 "확인 -> DoInteract -> 상태 기록 -> 이벤트 발행" 순서를 고정하고, 하위 클래스는 DoInteract()만 구현함.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Core/EmberTypes.h"
#include "Interaction/Interactable.h"
#include "InteractableActor.generated.h"

class UPersistentStateComponent;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

UCLASS(Abstract)
class AInteractableActor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AInteractableActor();

	//~ IInteractable
	virtual bool CanInteract(AActor* Interactor, FText& OutReason) const override;
	virtual void Interact(AActor* Interactor) override final;
	virtual FText GetPrompt() const override;
	virtual FText GetInteractionName() const override { return InteractionName; }

	/** 다른 오브젝트에서 오는 활성화 (예: 버튼이 문을 엶). 기본은 아무것도 안 함. */
	virtual void ReceiveActivation(AActor* Source) {}

	bool IsActivated() const { return bIsActivated; }

	FName GetTargetId() const { return TargetId; }

protected:
	virtual void PostInitializeComponents() override;

	/** 상호작용의 실제 효과. */
	virtual void DoInteract(AActor* Interactor) PURE_VIRTUAL(AInteractableActor::DoInteract, );

	/** 영역 재로드와 저장을 넘어 유지되는 상태. bIsActivated보다 많은 상태가 있는 하위 클래스에서 확장. */
	virtual FObjectStateRecord CaptureState() const;
	virtual void ApplyState(const FObjectStateRecord& Record);

	/** 이 오브젝트 위치에서 DT_Sound의 소리를 냄. 저장을 복원할 때는 부르지 말 것. */
	void PlaySoundHere(FName SoundId) const;

	/** 현재 상태를 월드 상태에 기록함. */
	void CommitState();

	/** 발행할 이벤트의 Count. 기본 1. */
	virtual int32 GetEventCount() const { return 1; }

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UPersistentStateComponent> StateComponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	bool bIsActivated = false;

	/** 1회용 오브젝트는 한 번만 쓸 수 있고, 이후 시도는 거절됨. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	bool bOneShot = false;

	/** 상호작용에 성공한 뒤 발행할 이벤트. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FGameplayTag EventTag;

	/** 그 이벤트의 TargetId. 퀘스트 목표가 이 값으로 매칭함. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FName TargetId;

	/** 프롬프트의 행동 줄. 예: "Open". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FText InteractionPrompt;

	/** 프롬프트의 이름 줄. 예: "Cave Door". 비우면 행동만 표시함. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FText InteractionName;

	/** 선택 조건 (EmberConditions.h 참고). 예: "QuestActive:Q_Cave". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FString RequiredCondition;

	/** RequiredCondition을 통과하지 못했을 때 표시함. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FText ConditionFailedText;

	/** 1회용 오브젝트를 이미 썼을 때 표시함. 예: "이미 당겨진 레버다". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emberlune|Interaction")
	FText AlreadyUsedText;

private:
	void PublishEvent(AActor* Interactor);
};

/** 열리고 닫히는 문. 열림 상태가 유지됨. */
UCLASS()
class ADoorActor : public AInteractableActor
{
	GENERATED_BODY()

public:
	ADoorActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void ReceiveActivation(AActor* Source) override;

protected:
	virtual void DoInteract(AActor* Interactor) override;
	virtual FObjectStateRecord CaptureState() const override;
	virtual void ApplyState(const FObjectStateRecord& Record) override;

private:
	void SetOpen(bool bInOpen, bool bInstant);

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UStaticMeshComponent> DoorMesh;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Door")
	float OpenAngle = 90.f;

	/** 초당 회전 각도. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Door")
	float OpenSpeed = 180.f;

	bool bOpen = false;
	float CurrentAngle = 0.f;
};

/** 다른 오브젝트를 작동시키는 버튼/레버. 쓰면 메시가 넘어가고 표시등 색이 바뀌어 작동 전후가 구분됨.
 *  상태는 bIsActivated로 저장되며, 복원할 때는 움직임 없이 최종 자세로 나타남. */
UCLASS()
class AButtonActor : public AInteractableActor
{
	GENERATED_BODY()

public:
	AButtonActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void DoInteract(AActor* Interactor) override;
	virtual void ApplyState(const FObjectStateRecord& Record) override;

private:
	/** bIsActivated에 맞는 자세로 바꿈. bInstant가 false면 MoveSeconds 동안 움직임. */
	void UpdateVisual(bool bInstant);

	/** MoveAlpha(0 = 작동 전, 1 = 작동 후)를 메시 회전에 적용함. */
	void ApplyPose();

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UStaticMeshComponent> ButtonMesh;

	/** 작동 전후를 색으로 알리는 빛. StatusLightIntensity가 0이면 꺼짐. */
	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UPointLightComponent> StatusLight;

	/** 버튼을 쓰면 ReceiveActivation()을 받는 오브젝트들. */
	UPROPERTY(EditInstanceOnly, Category = "Emberlune|Button")
	TArray<TObjectPtr<AActor>> LinkedTargets;

	/** 작동 전 메시의 회전. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Button")
	FRotator IdleRotation = FRotator::ZeroRotator;

	/** 작동 후 메시의 회전. IdleRotation과 같으면 움직이지 않음. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Button")
	FRotator ActivatedRotation = FRotator::ZeroRotator;

	/** 넘어가는 데 걸리는 초. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Button", meta = (ClampMin = "0"))
	float MoveSeconds = 0.8f;

	/** 표시등 밝기 (칸델라). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Button", meta = (ClampMin = "0"))
	float StatusLightIntensity = 0.f;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Button")
	FLinearColor IdleLightColor = FLinearColor(1.f, 0.15f, 0.05f);

	UPROPERTY(EditAnywhere, Category = "Emberlune|Button")
	FLinearColor ActivatedLightColor = FLinearColor(0.2f, 0.55f, 1.f);

	float MoveAlpha = 0.f;
};
