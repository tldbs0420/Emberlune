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
	/** Above every other viewport widget, including the UI layout. */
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

	// OpenLevel would start the blocking load in the very same frame, before the screen is ever drawn.
	// Wait a few frames so the loading screen is on screen when the game thread stops.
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

	// Seamless travel loads the new map asynchronously while the current world keeps running,
	// so the loading screen stays animated. The world is swapped only when the load is done.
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
		// Shown again before a delayed hide happened: keep the current screen.
		FTSTicker::GetCoreTicker().RemoveTicker(HideTickerHandle);
		HideTickerHandle.Reset();
	}

	if (!bWantsLoadingScreen)
	{
		// A fresh widget per loading run, so its Construct picks a new tip. The same instance is
		// then kept through the map change (movie player -> viewport) until HideLoadingScreen().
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
	// The engine clears viewport widgets during LoadMap; ours is put back in HandlePostLoadMap.
	ViewportContent.Reset();

	if (!bWantsLoadingScreen || GIsEditor || IsRunningDedicatedServer())
	{
		// PIE does not run the movie player; the viewport widget covers the rest of the load there.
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
	// The map is in memory, but its cells and the save are not applied yet: keep covering the screen.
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
			// Owned by the GameInstance so it survives the map change.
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
