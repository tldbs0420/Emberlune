// Emberlune - Gameplay 계층 / MVC Controller. 플레이어 입력을 처음 받는 곳 (GRASP Controller):
// Enhanced Input을 해석해 캐릭터, 상호작용 컴포넌트, UI로 넘김.
// 캐릭터를 직접 움직이지는 않음.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "EmberPlayerController.generated.h"

class AEmberCharacter;
class ANPCCharacter;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

UENUM(BlueprintType)
enum class EEmberInputMode : uint8
{
	Game,
	GameAndUI
};

UCLASS()
class AEmberPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** 일반 이유로 게임플레이 입력을 잠그거나 풂. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Input")
	void SetInputLocked(bool bLocked);

	/** 시스템마다 자기 이유로 잠그므로 한 시스템이 풀어도 다른 시스템의 잠금은 유지됨. */
	void SetInputLockedFor(FName Reason, bool bLocked);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Input")
	bool IsInputLocked() const { return bInputLocked; }

	/** 첫 화면이 열릴 때 / 마지막 화면이 닫힐 때 UI 매니저가 호출함. */
	void SetUIOpen(bool bOpen);

	/** UI 화면에서 오는 요청 (View -> Controller). 새 게임 / 이어하기는 메인 메뉴 레벨에 있음. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void RequestReturnToMainMenu();

	/** 게임 도중 퀵로드. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void RequestContinue();

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void RequestSave();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;

private:
	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnJumpStarted(const FInputActionValue& Value);
	void OnJumpCompleted(const FInputActionValue& Value);
	void OnSprintStarted(const FInputActionValue& Value);
	void OnSprintCompleted(const FInputActionValue& Value);
	void OnInteract(const FInputActionValue& Value);
	void OnToggleView(const FInputActionValue& Value);
	void OnZoom(const FInputActionValue& Value);
	void OnMenu(const FInputActionValue& Value);
	void OnQuestLog(const FInputActionValue& Value);
	void OnInventory(const FInputActionValue& Value);
	void OnQuickSave(const FInputActionValue& Value);
	void OnQuickLoad(const FInputActionValue& Value);

	UFUNCTION()
	void HandleDialogueStarted(ANPCCharacter* NPC);

	UFUNCTION()
	void HandleDialogueEnded(ANPCCharacter* NPC);

	void HandleWorldReady();

	AEmberCharacter* GetEmberCharacter() const;

	/** 대화 때문에만 잠겨 있음 (대화 화면 외의 다른 잠금 없음). 이때는 시점 둘러보기와 줌을 허용함. */
	bool IsLockedOnlyByDialogue() const;

	/** 대화 동안 마우스 입력을 위젯보다 먼저 받는 Slate 입력 전처리기를 켜고 끔. */
	void SetDialogueCameraInput(bool bEnable);

	/** 이 화면 위치를 좌클릭하면 대화 중 시점 둘러보기를 시작해도 됨 (게임 화면 안, 대화만 열려 있음). */
	bool CanDialogueLookAt(const FVector2D& ScreenPosition) const;

	/** 대화 중 시점을 둘러봄 (좌클릭 드래그). CursorDelta는 화면 픽셀. */
	void ApplyDialogueLook(const FVector2D& CursorDelta);

	/** 대화 중 확대/축소 (휠). 처리했으면 true. */
	bool ApplyDialogueZoom(float WheelDelta);

	friend class FEmberDialogueCameraInput;

	TSharedPtr<class FEmberDialogueCameraInput> DialogueCameraInput;

	/** 대화 중 좌클릭 드래그로 시점을 돌릴 때 커서 1픽셀당 회전 배율. 커서 픽셀은 평소 마우스 입력보다
	 *  5배쯤 커서 0.025 ≈ 평소의 12% 속도. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input", meta = (ClampMin = "0"))
	float DialogueLookScale = 0.025f;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputMappingContext> InputMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> ToggleViewAction;

	/** 마우스 휠 (Axis1D). 위로 굴리면 양수 = 확대. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> ZoomAction;

	/** 메뉴를 열거나, 화면이 열려 있으면 뒤로 가기 / 맨 위 화면 닫기. */
	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> MenuAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> QuestLogAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> InventoryAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> QuickSaveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Emberlune|Input")
	TObjectPtr<UInputAction> QuickLoadAction;

	bool bInputLocked = false;

	EEmberInputMode CurrentInputMode = EEmberInputMode::Game;

	/** 이유가 하나라도 있으면 bInputLocked가 true. */
	TSet<FName> LockReasons;
};
