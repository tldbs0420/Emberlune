// Emberlune - Service layer. Level travel with a loading screen (tips only, no progress bar).
// GameInstance lifetime, so it spans the map change:
//   1) the screen is shown at once, then the new map is loaded with seamless travel: asynchronously,
//      while the current world keeps ticking (the screen stays animated, also in PIE with
//      net.AllowPIESeamlessTravel=1). The world is swapped when the load is done;
//   2) the same widget stays on the viewport until the game mode reports that the world is ready
//      (cells streamed in, save applied).
// Fallback: if a blocking OpenLevel happens, MoviePlayer draws the screen during it (standalone only).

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

	/** Covers the screen and opens the map. The screen stays until HideLoadingScreen(). */
	void TravelTo(const TSoftObjectPtr<UWorld>& Map);

	/** Covers the current viewport (also used when a game map is started directly in PIE). */
	void ShowLoadingScreen();

	/** Called when the new world is ready for the player. */
	void HideLoadingScreen();

	UFUNCTION(BlueprintPure, Category = "Emberlune|Loading")
	bool IsLoadingScreenShown() const { return bWantsLoadingScreen; }

private:
	/** Opens PendingMap once the loading screen has been painted for a few frames. */
	bool TickPendingTravel(float DeltaTime);

	/** Removes the screen once it has been visible for MinDisplaySeconds. */
	bool TickPendingHide(float DeltaTime);

	void HandlePreLoadMap(const FString& MapName);
	void HandlePostLoadMap(UWorld* LoadedWorld);

	/** Lazily creates the widget from the project settings. Null when no class is configured. */
	UUserWidget* GetLoadingWidget();

	void AddToViewport();
	void RemoveFromViewport();

	UPROPERTY()
	TObjectPtr<UUserWidget> LoadingWidget;

	/** The wrapper added to the viewport; kept so exactly this one can be removed again. */
	TSharedPtr<SWidget> ViewportContent;

	bool bWantsLoadingScreen = false;

	/** The map load blocks the game thread, so the screen must be drawn before it starts. */
	TSoftObjectPtr<UWorld> PendingMap;
	int32 FramesBeforeTravel = 0;

	/** Avoids a one-frame flash when the new world is ready almost immediately. */
	float MinDisplaySeconds = 1.f;
	double ShownTime = 0.0;

	FTSTicker::FDelegateHandle TravelTickerHandle;
	FTSTicker::FDelegateHandle HideTickerHandle;

	FDelegateHandle PreLoadMapHandle;
	FDelegateHandle PostLoadMapHandle;
};
