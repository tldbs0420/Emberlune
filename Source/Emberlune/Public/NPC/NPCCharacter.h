// Emberlune - Gameplay 계층. NPC의 정체성과 외형. 문, 버튼과 같은 상호작용 계약을 쓰고(Polymorphism)
// 플레이어의 상호작용을 대화 요청으로 바꿈.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Interaction/Interactable.h"
#include "NPCCharacter.generated.h"

class UNPCScheduleComponent;
class UFootstepComponent;
class UNavigationInvokerComponent;

UCLASS()
class ANPCCharacter : public ACharacter, public IInteractable
{
	GENERATED_BODY()

public:
	ANPCCharacter();

	//~ IInteractable
	virtual bool CanInteract(AActor* Interactor, FText& OutReason) const override;
	virtual void Interact(AActor* Interactor) override;
	virtual FText GetPrompt() const override;
	virtual FText GetInteractionName() const override { return DisplayName; }

	/** 플레이어와 대화하는 동안 true. */
	void SetTalking(bool bOn) { bIsTalking = bOn; }

	UFUNCTION(BlueprintPure, Category = "Emberlune|NPC")
	bool IsTalking() const { return bIsTalking; }

	/** NPC 간 대화에 참여하는 동안 true. */
	void SetInAmbientConversation(bool bOn) { bInAmbientConversation = bOn; }

	UFUNCTION(BlueprintPure, Category = "Emberlune|NPC")
	bool IsInAmbientConversation() const { return bInAmbientConversation; }

	FName GetNPCId() const { return NPCId; }

	/** 대화 표의 키: DT_NPC의 DialogueId가 있으면 그것(대사를 공유하는 NPC, 예: 경비병), 없으면 NPCId. */
	FName GetDialogueId() const { return DialogueId.IsNone() ? NPCId : DialogueId; }

	/** DT_NPC(Project Settings > Emberlune > NPCTable)에서 이 NPC의 행을 읽어 이름, 대사 그룹,
	 *  메시, 애니메이션을 적용함. 생성 시 실행되므로 배치된 NPC도 에디터에서 제대로 보임. */
	void ApplyNPCData();

	UFUNCTION(BlueprintPure, Category = "Emberlune|NPC")
	FText GetDisplayName() const { return DisplayName; }
	UNPCScheduleComponent* GetSchedule() const { return ScheduleComponent; }

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** 일정, 대화, NPC 간 대화, 퀘스트 표에서 쓰는 키. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|NPC")
	FName NPCId;

	/** DT_NPC에서 가져옴 (FNPCRow::DialogueId 참고). */
	FName DialogueId;

	/** DT_NPC에서 채워짐. 여기 설정한 값은 그 표에 행이 없을 때만 쓰임. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|NPC")
	FText DisplayName;

	/** 상호작용 프롬프트의 행동 줄. NPC 이름은 그 아래에 표시됨. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|NPC")
	FText TalkPrompt;

	/** NPC가 다른 NPC와 이야기 중일 때의 행동 줄. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|NPC")
	FText TalkBusyPrompt;

	/** 걷기 속도를 NPC마다 ±이 비율만큼 다르게 함 (같은 길을 가도 간격이 벌어짐). */
	UPROPERTY(EditAnywhere, Category = "Emberlune|NPC", meta = (ClampMin = "0", ClampMax = "0.5"))
	float WalkSpeedVariation = 0.1f;

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UNPCScheduleComponent> ScheduleComponent;

	/** 내비메시는 인보커 주변에만 생성됨 (Project Settings > Navigation System). */
	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UNavigationInvokerComponent> NavigationInvoker;

	UPROPERTY(VisibleAnywhere, Category = "Emberlune|Components")
	TObjectPtr<UFootstepComponent> FootstepComponent;

	bool bIsTalking = false;
	bool bInAmbientConversation = false;
};
