// Emberlune - Presentation 계층. CommonUI 레이어 스택을 담는 루트 위젯.
// 이 클래스로 WBP_PrimaryLayout을 만들고 CommonActivatableWidgetStack 위젯 3개를
// GameStack, MenuStack, ModalStack 이름으로 둠 (Overlay에 이 순서로 쌓음).
// HUD 위젯(WBP_Subtitle, WBP_InteractionPrompt)도 같은 레이아웃에 배치함.
// 화면은 모두 위젯 블루프린트로 만듦. Docs/UI_WBP_Guide.md 참고.

#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "Core/EmberTypes.h"
#include "EmberPrimaryLayout.generated.h"

class UCommonActivatableWidgetStack;

UCLASS(Abstract)
class UEmberPrimaryLayout : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	UCommonActivatableWidgetStack* GetStack(EEmberUILayer Layer) const;

private:
	/** 게임 중 화면 (대화). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> GameStack;

	/** 타이틀, 설정, 퀘스트 로그, 인벤토리. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> MenuStack;

	/** 확인 창 등 모든 것 위에 뜨는 팝업. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> ModalStack;
};
