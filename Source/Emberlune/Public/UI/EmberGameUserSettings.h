// Emberlune - MVC Model of the settings screen. Stored in Saved/Config/<Platform>/GameUserSettings.ini.
// Enabled by GameUserSettingsClassName in Config/DefaultEngine.ini.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "EmberGameUserSettings.generated.h"

/** Values to return to when an edit is cancelled. */
USTRUCT()
struct FSettingsSnapshot
{
	GENERATED_BODY()

	float MasterVolume = 1.f;
	float MouseSensitivity = 1.f;
	bool bShowSubtitles = true;
};

DECLARE_MULTICAST_DELEGATE(FOnEmberSettingsApplied);

UCLASS(BlueprintType)
class UEmberGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static UEmberGameUserSettings* Get();

	/** Blueprint access without a cast (settings screen, subtitle widget). */
	UFUNCTION(BlueprintPure, Category = "Ember|Settings", meta = (DisplayName = "Get Ember Game User Settings"))
	static UEmberGameUserSettings* GetEmberGameUserSettings() { return Get(); }

	/** Remembers the current values so Revert() can restore them. */
	UFUNCTION(BlueprintCallable, Category = "Ember|Settings")
	void BeginEdit();

	/** Applies the values to the game and writes them to disk. */
	UFUNCTION(BlueprintCallable, Category = "Ember|Settings")
	void ApplyAndSave();

	/** Throws away changes made since BeginEdit(). */
	UFUNCTION(BlueprintCallable, Category = "Ember|Settings")
	void Revert();

	UFUNCTION(BlueprintPure, Category = "Ember|Settings")
	float GetMasterVolume() const { return MasterVolume; }

	UFUNCTION(BlueprintCallable, Category = "Ember|Settings")
	void SetMasterVolume(float InVolume) { MasterVolume = FMath::Clamp(InVolume, 0.f, 1.f); }

	UFUNCTION(BlueprintPure, Category = "Ember|Settings")
	float GetMouseSensitivity() const { return MouseSensitivity; }

	UFUNCTION(BlueprintCallable, Category = "Ember|Settings")
	void SetMouseSensitivity(float InSensitivity) { MouseSensitivity = FMath::Clamp(InSensitivity, 0.1f, 3.f); }

	UFUNCTION(BlueprintPure, Category = "Ember|Settings")
	bool ShouldShowSubtitles() const { return bShowSubtitles; }

	UFUNCTION(BlueprintCallable, Category = "Ember|Settings")
	void SetShowSubtitles(bool bInShow) { bShowSubtitles = bInShow; }

	//~ UGameUserSettings
	virtual void ApplyNonResolutionSettings() override;
	virtual void SetToDefaults() override;

	FOnEmberSettingsApplied OnSettingsApplied;

private:
	UPROPERTY(Config)
	float MasterVolume = 1.f;

	UPROPERTY(Config)
	float MouseSensitivity = 1.f;

	UPROPERTY(Config)
	bool bShowSubtitles = true;

	UPROPERTY(Transient)
	FSettingsSnapshot Backup;

	bool bHasBackup = false;
};
