#include "UI/EmberGameUserSettings.h"
#include "AudioDevice.h"
#include "AudioDeviceHandle.h"
#include "Engine/Engine.h"

UEmberGameUserSettings* UEmberGameUserSettings::Get()
{
	return GEngine ? Cast<UEmberGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UEmberGameUserSettings::BeginEdit()
{
	Backup.MasterVolume = MasterVolume;
	Backup.MouseSensitivity = MouseSensitivity;
	Backup.bShowSubtitles = bShowSubtitles;
	bHasBackup = true;
}

void UEmberGameUserSettings::Revert()
{
	if (!bHasBackup)
	{
		return;
	}

	MasterVolume = Backup.MasterVolume;
	MouseSensitivity = Backup.MouseSensitivity;
	bShowSubtitles = Backup.bShowSubtitles;
	bHasBackup = false;

	ApplyNonResolutionSettings();
}

void UEmberGameUserSettings::ApplyAndSave()
{
	bHasBackup = false;

	ApplyNonResolutionSettings();
	SaveSettings();
}

void UEmberGameUserSettings::ApplyNonResolutionSettings()
{
	Super::ApplyNonResolutionSettings();

	if (GEngine)
	{
		if (FAudioDeviceHandle AudioDevice = GEngine->GetMainAudioDevice())
		{
			AudioDevice->SetTransientPrimaryVolume(MasterVolume);
		}
	}

	OnSettingsApplied.Broadcast();
}

void UEmberGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();

	MasterVolume = 1.f;
	MouseSensitivity = 1.f;
	bShowSubtitles = true;
}
