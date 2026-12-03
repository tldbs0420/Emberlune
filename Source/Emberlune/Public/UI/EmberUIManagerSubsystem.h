// Emberlune - Presentation 계층 / MVC Controller. 화면을 레이어 스택에 올리고 내리며,
// 그에 맞춰 입력 모드를 바꿈. 게임 로직은 위젯을 직접 만들지 않음 (Indirection):
// 예를 들어 대화 화면은 이 클래스가 UDialogueSubsystem::OnDialogueStarted를 구독하기 때문에 나타남.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Templates/SubclassOf.h"
#include "Input/UIActionBindingHandle.h"
#include "Core/EmberTypes.h"
#include "EmberUIManagerSubsystem.generated.h"

class ANPCCharacter;
class UInputAction;
class UCommonActivatableWidget;
class UEmberPrimaryLayout;

UCLASS()
class UEmberUIManagerSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 레이어 맨 위에 화면을 추가함. 레이아웃이나 클래스가 없으면 nullptr을 반환함. */
	UCommonActivatableWidget* PushScreen(EEmberUILayer Layer, TSubclassOf<UCommonActivatableWidget> WidgetClass);

	/** 화면을 제거함. 그 아래 화면(또는 게임)이 입력을 돌려받음. */
	void PopScreen(UCommonActivatableWidget* Widget);

	/** 프로젝트 설정에 지정한 논리 화면 중 하나를 엶. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|UI")
	UCommonActivatableWidget* OpenScreen(EEmberScreen Screen);

	UFUNCTION(BlueprintCallable, Category = "Emberlune|UI")
	void CloseScreen(EEmberScreen Screen);

	/**
	 * 화면을 열거나, 열려 있으면 닫음. ToggleAction(화면을 연 키)도 열린 화면에 UI 액션으로
	 * 등록함. CommonUI는 메뉴가 활성화된 동안 게임 입력을 막기 때문에, 이게 없으면
	 * 같은 키로 화면을 다시 닫을 수 없음.
	 */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|UI")
	void ToggleScreen(EEmberScreen Screen, const UInputAction* ToggleAction = nullptr);

	UFUNCTION(BlueprintPure, Category = "Emberlune|UI")
	bool IsScreenOpen(EEmberScreen Screen) const;

	/** 게임 메뉴를 Tab이 선택된 상태로 열거나, 열려 있으면 닫음. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|UI")
	void ToggleGameMenu(EEmberMenuTab Tab, const UInputAction* ToggleAction = nullptr);

	/** 메뉴를 연 키가 원한 탭. 메뉴 화면이 On Activated에서 읽음. */
	UFUNCTION(BlueprintPure, Category = "Emberlune|UI")
	EEmberMenuTab GetRequestedMenuTab() const { return RequestedMenuTab; }

	/** 맨 위 화면에서 "뒤로". 열린 화면이 없으면 false를 반환함. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|UI")
	bool HandleBack();

	/** 필요하면 현재 월드용 PrimaryLayout을 만듦 (HUD도 여기 있음). */
	bool EnsureLayout();

private:

	/** 레이어 전체에서 맨 위의 활성 화면 (Modal > Menu > Game). */
	UCommonActivatableWidget* GetTopScreen() const;

	/** 열린 화면이 없으면 게임 입력, 있으면 게임 + UI(커서 표시). */
	void UpdateInputMode();

	/** 메뉴 레이어가 열리거나 모두 닫히면 소리를 냄. 타이틀 화면은 메뉴로 치지 않음. */
	void UpdateMenuSound(bool bJustPushed);

	static EEmberUILayer GetLayerFor(EEmberScreen Screen);

	UFUNCTION()
	void HandleDialogueStarted(ANPCCharacter* NPC);

	UFUNCTION()
	void HandleDialogueEnded(ANPCCharacter* NPC);

	UPROPERTY()
	TObjectPtr<UEmberPrimaryLayout> PrimaryLayout;

	TMap<EEmberScreen, TWeakObjectPtr<UCommonActivatableWidget>> ScreenInstances;

	/** "같은 키로 닫기" 바인딩. 위젯이 풀링되므로 다시 추가하기 전에 이전 바인딩을 지움. */
	TMap<EEmberScreen, FUIActionBindingHandle> ToggleBindings;

	EEmberMenuTab RequestedMenuTab = EEmberMenuTab::Quests;

	bool bUIOpen = false;

	/** 마지막으로 소리를 낸 메뉴 상태. */
	bool bMenuOpen = false;

	/** 마지막으로 올린 실제 시간. 갓 올린 화면은 스택이 활성화하기 전에도 열린 것으로 봄. */
	double LastPushTime = -1.0;

	FTimerHandle InputModeTimer;
};
