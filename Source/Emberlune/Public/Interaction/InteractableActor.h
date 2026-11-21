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

protected:
	virtual void PostInitializeComponents() override;

	/** 상호작용의 실제 효과. */
	virtual void DoInteract(AActor* Interactor) PURE_VIRTUAL(AInteractableActor::DoInteract, );

	/** 영역 재로드와 저장을 넘어 유지되는 상태. bIsActivated보다 많은 상태가 있는 하위 클래스에서 확장. */
	virtual FObjectStateRecord CaptureState() const;
	virtual void ApplyState(const FObjectStateRecord& Record);

	/** 현재 상태를 월드 상태에 기록함. */
	void CommitState();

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

/** 다른 오브젝트를 작동시키는 버튼/레버. */
UCLASS()
class AButtonActor : public AInteractableActor
{
	GENERATED_BODY()

public:
	AButtonActor();

protected:
	virtual void DoInteract(AActor* Interactor) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UStaticMeshComponent> ButtonMesh;

	/** 버튼을 쓰면 ReceiveActivation()을 받는 오브젝트들. */
	UPROPERTY(EditInstanceOnly, Category = "Emberlune|Button")
	TArray<TObjectPtr<AActor>> LinkedTargets;
};
