// Emberlune - Gameplay 계층. 세션 흐름을 제어함 (GRASP Controller): 기본 클래스를 지정하고,
// 새로 만들었거나 불러온 월드가 준비된 뒤에만 조작을 허용하며, 플레이어 위치를 저장/복원함.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Save/SaveInterfaces.h"
#include "EmberGameMode.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnEmberWorldReady);

UCLASS()
class AEmberGameMode : public AGameModeBase, public ISaveParticipant
{
	GENERATED_BODY()

public:
	AEmberGameMode();

	/** 새 게임을 시작함. 이미 게임이 진행 중이면 무시함 (중복 시작 금지). */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void StartNewGame();

	/** 슬롯을 복원함. 실패하면 아무것도 바뀌지 않음. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	bool LoadGame(const FString& Slot);

	UFUNCTION(BlueprintPure, Category = "Emberlune|Game")
	bool IsWorldReady() const { return bWorldReady; }

	/** 게임을 떠나 메인 메뉴 레벨로 감. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Game")
	void ReturnToMainMenu();

	/** 조작을 플레이어에게 넘길 때 한 번 발생. */
	FOnEmberWorldReady OnWorldReadyEvent;

	//~ ISaveParticipant
	virtual void WriteTo(UEmberSaveGame& Out) override;
	virtual void ReadFrom(const UEmberSaveGame& In) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/**
	 * BeginPlay 한 틱 뒤에 실행됨(그때는 플레이어 폰이 있음): 메인 메뉴가 예약한 슬롯을 불러오고,
	 * 예약이 없으면 새 게임을 시작함 (맵을 바로 플레이한 경우 포함).
	 */
	void BeginSession();

	/** 주변 셀이 스트리밍될 때까지 플레이어를 붙잡아 두었다가 조작을 넘김. */
	void WaitForStreamingThenReady();
	void PollStreaming();
	void SetPlayerFrozen(bool bFrozen);

	/**
	 * 셀이 로드된 뒤에도 화면이 다 그려지려면 시간이 더 걸림: 텍스처 스트리밍, (에디터) 셰이더·메시 컴파일,
	 * 첫 프레임들의 큰 끊김. 모두 끝나고 프레임이 몇 번 연속 안정적이면 true.
	 */
	bool IsRenderingSettled();

	void OnWorldReady();

	/** 안전장치: 스트리밍 완료가 보고되지 않아도 이 초가 지나면 조작을 넘김. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Game")
	float MaxStreamingWaitSeconds = 20.f;

	/** 안전장치: 스트리밍이 끝난 뒤 화면 안정(텍스처, 컴파일, 프레임)을 기다리는 최대 초. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Game")
	float MaxSettleSeconds = 10.f;

	/** 새 게임에서 PlayerStart 대신 StartLocation으로 플레이어를 옮김. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Game")
	bool bUseStartLocation = false;

	UPROPERTY(EditAnywhere, Category = "Emberlune|Game", meta = (EditCondition = "bUseStartLocation"))
	FVector StartLocation = FVector::ZeroVector;

	/** 새 게임의 시각. */
	UPROPERTY(EditAnywhere, Category = "Emberlune|Game")
	float NewGameHour = 8.f;

	bool bWorldReady = false;

	/** 불러오는 중인 슬롯. 불러오는 중이 아니면 빈 값. */
	FString PendingLoadSlot;

	FTimerHandle StreamingTimer;
	double StreamingWaitStart = 0.0;

	/** 화면 안정 대기를 시작한 시각. 0 = 아직 셀 스트리밍 대기 중. */
	double SettleStart = 0.0;

	/** 연속으로 끊김 없이 지나간 확인 횟수. */
	int32 StableChecks = 0;
};
