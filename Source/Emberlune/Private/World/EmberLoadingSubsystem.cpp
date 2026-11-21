#include "World/EmberLoadingSubsystem.h"
#include "Emberlune.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "MoviePlayer.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SWeakWidget.h"
#include "Core/EmberDataSettings.h"

namespace
{
	/** UI 레이아웃을 포함한 모든 뷰포트 위젯보다 위. */
	constexpr int32 LoadingScreenZOrder = 10000;
}

void UEmberLoadingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	PreLoadMapHandle = FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &UEmberLoadingSubsystem::HandlePreLoadMap);
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UEmberLoadingSubsystem::HandlePostLoadMap);
}

void UEmberLoadingSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PreLoadMap.Remove(PreLoadMapHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	FTSTicker::GetCoreTicker().RemoveTicker(TravelTickerHandle);
	FTSTicker::GetCoreTicker().RemoveTicker(HideTickerHandle);
	TravelTickerHandle.Reset();
	HideTickerHandle.Reset();
	RemoveFromViewport();

	Super::Deinitialize();
}

void UEmberLoadingSubsystem::TravelTo(const TSoftObjectPtr<UWorld>& Map)
{
	if (Map.IsNull())
	{
		UE_LOG(LogEmberlune, Warning, TEXT("[Loading] No map is set in Project Settings > Game > Emberlune."));
		return;
	}

	ShowLoadingScreen();

	// OpenLevel은 같은 프레임에 블로킹 로드를 시작해서 화면이 한 번도 그려지지 않음.
	// 몇 프레임 기다려서 게임 스레드가 멈출 때 로딩 화면이 떠 있게 함.
	PendingMap = Map;
	FramesBeforeTravel = 3;
	if (!TravelTickerHandle.IsValid())
	{
		TravelTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UEmberLoadingSubsystem::TickPendingTravel));
	}
}

bool UEmberLoadingSubsystem::TickPendingTravel(float DeltaTime)
{
	if (--FramesBeforeTravel > 0)
	{
		return true;
	}

	TravelTickerHandle.Reset();

	// Seamless Travel은 현재 월드를 계속 돌리면서 새 맵을 비동기로 로드하므로
	// 로딩 화면 애니메이션이 멈추지 않음. 월드는 로드가 끝났을 때만 교체됨.
	UWorld* World = GetGameInstance()->GetWorld();
	if (World && !World->IsInSeamlessTravel())
	{
		World->SeamlessTravel(PendingMap.GetLongPackageName(), /*bAbsolute*/ true);
	}
	else
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(GetGameInstance(), PendingMap);
	}

	PendingMap.Reset();
	return false;
}

void UEmberLoadingSubsystem::ShowLoadingScreen()
{
	if (HideTickerHandle.IsValid())
	{
		// 지연된 숨기기 전에 다시 표시됨: 현재 화면을 유지함.
		FTSTicker::GetCoreTicker().RemoveTicker(HideTickerHandle);
		HideTickerHandle.Reset();
	}

	if (!bWantsLoadingScreen)
	{
		// 로딩할 때마다 새 위젯을 만들어 Construct에서 새 팁을 고르게 함. 같은 인스턴스를
		// 맵 전환 동안(무비 플레이어 -> 뷰포트) HideLoadingScreen()까지 유지함.
		RemoveFromViewport();
		LoadingWidget = nullptr;
		ShownTime = FPlatformTime::Seconds();
	}

	bWantsLoadingScreen = true;
	AddToViewport();
}

void UEmberLoadingSubsystem::HideLoadingScreen()
{
	if (!bWantsLoadingScreen || HideTickerHandle.IsValid())
	{
		return;
	}

	HideTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UEmberLoadingSubsystem::TickPendingHide));
}

bool UEmberLoadingSubsystem::TickPendingHide(float DeltaTime)
{
	if (FPlatformTime::Seconds() - ShownTime < MinDisplaySeconds)
	{
		return true;
	}

	HideTickerHandle.Reset();
	bWantsLoadingScreen = false;
	RemoveFromViewport();
	return false;
}

void UEmberLoadingSubsystem::HandlePreLoadMap(const FString& MapName)
{
	// 엔진이 LoadMap 중에 뷰포트 위젯을 지우므로 HandlePostLoadMap에서 다시 넣음.
	ViewportContent.Reset();

	if (!bWantsLoadingScreen || GIsEditor || IsRunningDedicatedServer())
	{
		// PIE는 무비 플레이어를 돌리지 않음. 거기서는 뷰포트 위젯이 나머지 로드 동안 화면을 가림.
		return;
	}

	UUserWidget* Widget = GetLoadingWidget();
	if (!Widget)
	{
		return;
	}

	FLoadingScreenAttributes Attributes;
	Attributes.bAutoCompleteWhenLoadingCompletes = true;
	Attributes.bAllowEngineTick = false;
	Attributes.MinimumLoadingScreenDisplayTime = 0.f;
	Attributes.WidgetLoadingScreen = Widget->TakeWidget();
	GetMoviePlayer()->SetupLoadingScreen(Attributes);
}

void UEmberLoadingSubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
	// 맵은 메모리에 올라왔지만 셀과 저장 데이터는 아직 적용 전: 화면을 계속 가림.
	if (bWantsLoadingScreen)
	{
		AddToViewport();
	}
}

UUserWidget* UEmberLoadingSubsystem::GetLoadingWidget()
{
	if (!LoadingWidget)
	{
		const TSubclassOf<UUserWidget> WidgetClass = UEmberDataSettings::Get()->LoadingScreenClass.LoadSynchronous();
		if (WidgetClass)
		{
			// GameInstance가 소유하므로 맵이 바뀌어도 살아남음.
			LoadingWidget = CreateWidget<UUserWidget>(GetGameInstance(), WidgetClass);
		}
	}
	return LoadingWidget;
}

void UEmberLoadingSubsystem::AddToViewport()
{
	if (ViewportContent.IsValid())
	{
		return;
	}

	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	UUserWidget* Widget = GetLoadingWidget();
	if (!Viewport || !Widget)
	{
		return;
	}

	ViewportContent = SNew(SWeakWidget).PossiblyNullContent(Widget->TakeWidget());
	Viewport->AddViewportWidgetContent(ViewportContent.ToSharedRef(), LoadingScreenZOrder);
}

void UEmberLoadingSubsystem::RemoveFromViewport()
{
	if (!ViewportContent.IsValid())
	{
		return;
	}

	if (UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(ViewportContent.ToSharedRef());
	}
	ViewportContent.Reset();
}
