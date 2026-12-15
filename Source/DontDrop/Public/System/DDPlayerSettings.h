#pragma once

#include "CoreMinimal.h"
#include "ActiveSoundUpdateInterface.h"
#include "Subsystems/AudioEngineSubsystem.h"
#include "DDPlayerSettings.generated.h"

UCLASS()
class DONTDROP_API UDDPlayerSettings : public UObject
{
	GENERATED_BODY()

public:
	float MasterVolume = 80.f;
	float MusicVolume = 80.f;
	float SfxVolume = 80.f;
	float Sensitivity = 5.f;

	void SaveSliders() const;
	void InitializeAudio();
	void ApplyAudio() const;
	void ReleaseAudio();

private:
	void RefreshSounds();
	TSet<FName> Effects;
	int32 LocalPlayers = 0;
};

UCLASS()
class DONTDROP_API UDDMusicSubsystem : public UAudioEngineSubsystem, public IActiveSoundUpdateInterface
{
	GENERATED_BODY()

public:
	virtual void NotifyActiveSoundCreated(FActiveSound& Sound) override;
	virtual void NotifyActiveSoundDeleting(const FActiveSound& Sound) override;
	virtual void Update() override;

private:
	// Accessed only on the audio thread, between creation and deletion notifications.
	TMap<FActiveSound*, float> OriginalVolumes;
	float LastGain = 1.f;
};
