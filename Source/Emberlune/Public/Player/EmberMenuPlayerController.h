// Emberlune - Gameplay 계층 / 메인 메뉴 레벨의 MVC Controller.
// 타이틀 화면을 열고 그 요청을 레벨 이동으로 바꿈. 새 게임과 "이어하기" 중 무엇을 골랐는지는
// USaveSubsystem을 통해 다음 월드로 넘김 (맵보다 오래 살아 있음).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "EmberMenuPlayerController.generated.h"

UCLASS()
class AEmberMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** 타이틀 화면에서 오는 요청 (View -> Controller). */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void RequestNewGame();

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void RequestContinue();

protected:
	virtual void BeginPlay() override;
};
