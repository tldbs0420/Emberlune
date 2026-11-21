// Emberlune - 설정 화면의 MVC Model. Saved/Config/<Platform>/GameUserSettings.ini에 저장됨.
// Config/DefaultEngine.ini의 GameUserSettingsClassName으로 활성화됨.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "EmberGameUserSettings.generated.h"

/** 편집을 취소했을 때 돌아갈 값. */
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

	/** Cast 없이 블루프린트에서 접근 (설정 화면, 자막 위젯). */
	UFUNCTION(BlueprintPure, Category = "Emberlune|Settings", meta = (DisplayName = "Get Ember Game User Settings"))
	static UEmberGameUserSettings* GetEmberGameUserSettings() { return Get(); }

	/** 현재 값을 기억해서 Revert()가 복원할 수 있게 함. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Settings")
	void BeginEdit();

	/** 값을 게임에 적용하고 디스크에 씀. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Settings")
	void ApplyAndSave();

	/** BeginEdit() 이후의 변경을 버림. */
	UFUNCTION(BlueprintCallable, Category = "Emberlune|Settings")
	void Revert();

	UFUNCTION(BlueprintPure, Category = "Emberlune|Settings")
	float GetMasterVolume() const { return MasterVolume; }

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Settings")
	void SetMasterVolume(float InVolume) { MasterVolume = FMath::Clamp(InVolume, 0.f, 1.f); }

	UFUNCTION(BlueprintPure, Category = "Emberlune|Settings")
	float GetMouseSensitivity() const { return MouseSensitivity; }

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Settings")
	void SetMouseSensitivity(float InSensitivity) { MouseSensitivity = FMath::Clamp(InSensitivity, 0.1f, 3.f); }

	UFUNCTION(BlueprintPure, Category = "Emberlune|Settings")
	bool ShouldShowSubtitles() const { return bShowSubtitles; }

	UFUNCTION(BlueprintCallable, Category = "Emberlune|Settings")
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
