// Emberlune - Gameplay 계층. 범위 안에서 플레이어가 바라보는 IInteractable을 찾아 포커스를 알려
// HUD가 프롬프트를 보여 주게 하고, 상호작용을 요청함. 인터페이스로만 동작함 (Low Coupling).

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Components/ActorComponent.h"
#include "Interaction/Interactable.h"
#include "InteractionComponent.generated.h"

/** 포커스된 것이 없으면 Target은 null. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnInteractionFocusChanged, AActor*, Target, const FText&, Prompt, bool, bCanInteract);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractFailed, const FText&, Reason);

UCLASS(ClassGroup = (Ember), meta = (BlueprintSpawnableComponent))
class UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInteractionComponent();

	/** 프롬프트 위젯의 이름 줄 (NPC 이름, 오브젝트 이름). Target에 이름이 없으면 빈 값. */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Interaction")
	static FText GetInteractionName(const AActor* Target);

	/** 어떤 상호작용 대상에 포커스가 있는지 다시 계산함. 매 프레임이 아니라 타이머로 실행. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Interaction")
	void UpdateFocus();

	/** 포커스된 대상과 상호작용함. 불가능하면 false를 반환하고 이유를 알림. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Interaction")
	bool TryInteract();

	AActor* GetFocusedActor() const;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Interaction")
	FOnInteractionFocusChanged OnFocusChanged;

	UPROPERTY(BlueprintAssignable, Category = "Emberlune|Interaction")
	FOnInteractFailed OnInteractFailed;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** 소유자 주변 오버랩 검사의 반경. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Interaction")
	float TraceRadius = 220.f;

	/** 이보다 먼 대상은 무시함. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Interaction")
	float MaxDistance = 250.f;

	/** 화면 중앙 레이가 충돌체에 맞으면 그 대상에 포커스함. 레이가 아무것도 맞히지 못하면
	 *  중심이 시야 중앙에서 이 각도(도) 안에 있는 대상을 대신 씀 (얇은 물체). 0 = 레이만 사용. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Interaction", meta = (ClampMin = "0.0", ClampMax = "30.0"))
	float MaxAimAngle = 4.f;

	/** 벽 뒤에 가려진 대상은 건너뜀 (시점에서 가시성 트레이스). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Interaction")
	bool bRequireLineOfSight = true;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Interaction")
	float UpdateInterval = 0.1f;

	/** 소유 플레이어의 카메라 시점. 플레이어가 아닌 소유자는 눈 위치를 씀. */
	void GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const;

	bool HasLineOfSight(const FVector& ViewLocation, const AActor* Target, const FVector& TargetPoint) const;

	UPROPERTY(Transient)
	TScriptInterface<IInteractable> FocusedTarget;

	FString LastPrompt;
	bool bLastCanInteract = false;

	FTimerHandle UpdateTimer;
};
