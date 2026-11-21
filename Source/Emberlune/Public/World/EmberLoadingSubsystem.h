// Emberlune - Service 계층. 로딩 화면이 있는 레벨 이동 (팁만, 진행 바 없음).
// GameInstance 수명이라 맵 전환을 넘어 유지됨:
//   1) 화면을 바로 띄운 뒤 Seamless Travel로 새 맵을 비동기 로드함. 현재 월드가 계속
//      틱하므로 화면 애니메이션이 멈추지 않음 (PIE에서도
//      net.AllowPIESeamlessTravel=1이면). 로드가 끝나면 월드를 교체함;
//   2) 게임 모드가 월드 준비 완료를 알릴 때까지 같은 위젯이 뷰포트에 남음
//      (셀 스트리밍, 저장 적용 완료).
// 대비책: 블로킹 OpenLevel이 일어나면 그동안 MoviePlayer가 화면을 그림 (스탠드얼론에서만).

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EmberLoadingSubsystem.generated.h"

class SWidget;
class UUserWidget;
class UWorld;

UCLASS()
class UEmberLoadingSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 화면을 가리고 맵을 엶. 화면은 HideLoadingScreen()까지 유지됨. */
	void TravelTo(const TSoftObjectPtr<UWorld>& Map);

	/** 현재 뷰포트를 가림 (게임 맵을 PIE에서 바로 시작할 때도 사용). */
	void ShowLoadingScreen();

	/** 새 월드가 플레이어를 받을 준비가 되면 호출됨. */
	void HideLoadingScreen();

	UFUNCTION(BlueprintPure, Category = "Emberlune|Loading")
	bool IsLoadingScreenShown() const { return bWantsLoadingScreen; }

private:
	/** 로딩 화면이 몇 프레임 그려진 뒤 PendingMap을 엶. */
	bool TickPendingTravel(float DeltaTime);

	/** 화면이 MinDisplaySeconds 동안 보인 뒤에 제거함. */
	bool TickPendingHide(float DeltaTime);

	void HandlePreLoadMap(const FString& MapName);
	void HandlePostLoadMap(UWorld* LoadedWorld);

	/** 프로젝트 설정의 위젯을 필요할 때 만듦. 클래스가 지정되지 않으면 null. */
	UUserWidget* GetLoadingWidget();

	void AddToViewport();
	void RemoveFromViewport();

	UPROPERTY()
	TObjectPtr<UUserWidget> LoadingWidget;

	/** 뷰포트에 추가한 래퍼. 정확히 이것만 다시 제거할 수 있도록 보관함. */
	TSharedPtr<SWidget> ViewportContent;

	bool bWantsLoadingScreen = false;

	/** 맵 로드가 게임 스레드를 막으므로 시작 전에 화면이 그려져 있어야 함. */
	TSoftObjectPtr<UWorld> PendingMap;
	int32 FramesBeforeTravel = 0;

	/** 새 월드가 거의 바로 준비될 때 한 프레임 번쩍이는 것을 막음. */
	float MinDisplaySeconds = 1.f;
	double ShownTime = 0.0;

	FTSTicker::FDelegateHandle TravelTickerHandle;
	FTSTicker::FDelegateHandle HideTickerHandle;

	FDelegateHandle PreLoadMapHandle;
	FDelegateHandle PostLoadMapHandle;
};
