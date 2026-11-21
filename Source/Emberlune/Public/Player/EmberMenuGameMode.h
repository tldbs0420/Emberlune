// Emberlune - Gameplay 계층. 메인 메뉴 레벨의 게임 모드: 폰 없이 타이틀 UI만 있음.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "EmberMenuGameMode.generated.h"

UCLASS()
class AEmberMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AEmberMenuGameMode();
};
