#include "System/DDPlayerSettings.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "AudioDeviceManager.h"
#include "Engine/Engine.h"
#include "ActiveSound.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundWave.h"

namespace
{
	TAtomic<float> MusicGain(1.f);

	FString SliderFile()
	{
		return FPaths::Combine(FPaths::GeneratedConfigDir(), TEXT("DontDropSettings.ini"));
	}
}

void UDDPlayerSettings::SaveSliders() const
{
	FConfigFile File;
	File.SetFloat(TEXT("Settings"), TEXT("MasterVolume"), MasterVolume);
	File.SetFloat(TEXT("Settings"), TEXT("MusicVolume"), MusicVolume);
	File.SetFloat(TEXT("Settings"), TEXT("SfxVolume"), SfxVolume);
	File.SetFloat(TEXT("Settings"), TEXT("Sensitivity"), Sensitivity);
	if (!File.Write(SliderFile(), false))
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not save sliders to %s"), *SliderFile());
	}
}

void UDDPlayerSettings::InitializeAudio()
{
	if (++LocalPlayers != 1) return;
	FConfigFile File;
	File.Read(SliderFile());
	auto ReadSlider = [&File](const TCHAR* Key, float Default, float Max)
	{
		float Value = Default;
		File.GetFloat(TEXT("Settings"), Key, Value);
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.f, Max) : Default;
	};
	MasterVolume = ReadSlider(TEXT("MasterVolume"), 80.f, 100.f);
	MusicVolume = ReadSlider(TEXT("MusicVolume"), 80.f, 100.f);
	SfxVolume = ReadSlider(TEXT("SfxVolume"), 80.f, 100.f);
	Sensitivity = ReadSlider(TEXT("Sensitivity"), 5.f, 10.f);

	IAssetRegistry& Registry = IAssetRegistry::GetChecked();
	if (Registry.IsLoadingAssets())
	{
		Registry.OnFilesLoaded().AddUObject(this, &ThisClass::RefreshSounds);
	}
	RefreshSounds();
}

void UDDPlayerSettings::RefreshSounds()
{
	TArray<FAssetData> Waves;
	IAssetRegistry::GetChecked().GetAssetsByClass(USoundWave::StaticClass()->GetClassPathName(), Waves, true);
	for (const FAssetData& Wave : Waves)
	{
		const FString Path = Wave.PackageName.ToString();
		if (Path.StartsWith(TEXT("/Game/")) && !Path.StartsWith(TEXT("/Game/Asset/Musics/")))
		{
			Effects.Add(Wave.AssetName);
		}
	}
	ApplyAudio();
}

void UDDPlayerSettings::ApplyAudio() const
{
	const float Master = MasterVolume / 100.f;
	MusicGain.Store(Master * MusicVolume / 100.f);
	if (FAudioDeviceManager* Manager = GEngine ? GEngine->GetAudioDeviceManager() : nullptr)
	{
		const float Gain = Master * SfxVolume / 100.f;
		for (FName Wave : Effects)
		{
			Manager->SetDynamicSoundVolume(ESoundType::Wave, Wave, Gain);
		}
	}
}

void UDDPlayerSettings::ReleaseAudio()
{
	if (--LocalPlayers != 0) return;
	if (IAssetRegistry* Registry = IAssetRegistry::Get())
	{
		Registry->OnFilesLoaded().RemoveAll(this);
	}
	// Restore editor previews after the last PIE player leaves.
	if (FAudioDeviceManager* Manager = GEngine ? GEngine->GetAudioDeviceManager() : nullptr)
	{
		for (FName Wave : Effects)
		{
			Manager->ResetDynamicSoundVolume(ESoundType::Wave, Wave);
		}
	}
	Effects.Reset();
	MusicGain.Store(1.f);
}

void UDDMusicSubsystem::NotifyActiveSoundCreated(FActiveSound& Sound)
{
	const USoundBase* Asset = Sound.GetSound();
	if (!Asset || Sound.bIsPreviewSound || !Asset->GetOutermost()->GetName().StartsWith(TEXT("/Game/Asset/Musics/")))
	{
		return;
	}

	// Level blueprints use PlaySound2D without a component. Keep the authored volume
	// separate from the slider so returning from mute never requires dividing by zero.
	OriginalVolumes.Add(&Sound, Sound.VolumeMultiplier);
	Sound.SetVolume(Sound.VolumeMultiplier * MusicGain.Load());
}

void UDDMusicSubsystem::NotifyActiveSoundDeleting(const FActiveSound& Sound)
{
	OriginalVolumes.Remove(const_cast<FActiveSound*>(&Sound));
}

void UDDMusicSubsystem::Update()
{
	const float Gain = MusicGain.Load();
	if (Gain == LastGain) return;
	LastGain = Gain;
	for (const auto& Track : OriginalVolumes)
	{
		Track.Key->SetVolume(Track.Value * Gain);
	}
}
