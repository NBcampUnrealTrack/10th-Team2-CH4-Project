#include "System/DDMatchIntroComponent.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "Map/DDArenaZone.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "System/DDGameState.h"

UDDMatchIntroComponent::UDDMatchIntroComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UDDMatchIntroComponent::StartMapSequence(const FMatchStateData& Data, float ServerTime)
{
	ULevelSequence* Sequence = Data.IntroSequence.LoadSynchronous();
	if (!Sequence)
	{
		UE_LOG(LogTemp, Error, TEXT("[DDIntro] Failed to load intro sequence: %s"), *Data.IntroSequence.ToSoftObjectPath().ToString());
		return;
	}
	FMovieSceneSequencePlaybackSettings Settings;
	Settings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceRestoreState;
	Settings.bPauseAtEnd = true;
	ALevelSequenceActor* CreatedActor = nullptr;
	SequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(this, Sequence, Settings, CreatedActor);
	SequenceActor = CreatedActor;
	if (!SequencePlayer)
	{
		UE_LOG(LogTemp, Error, TEXT("[DDIntro] Failed to create sequence player: %s"), *Sequence->GetPathName());
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("[DDIntro] Loaded intro sequence: %s"), *Sequence->GetPathName());
	CreatedActor->SetReplicatePlayback(false);
	CreatedActor->SetReplicates(false);
	const float MapDuration = FMath::Max(.1f, Data.IntroMapEndServerTime - Data.IntroStartServerTime);
	const float SequenceDuration = SequencePlayer->GetDuration().AsSeconds();
	SequencePlayer->SetPlayRate(FMath::Max(.01f, SequenceDuration / MapDuration));
	SequencePlayer->Play();
	const float Elapsed = FMath::Clamp((ServerTime - Data.IntroStartServerTime) / MapDuration, 0.f, 1.f);
	SequencePlayer->SetPlaybackPosition(FMovieSceneSequencePlaybackParams(
		static_cast<float>(SequencePlayer->GetStartTime().AsSeconds()) + Elapsed * FMath::Max(0.f, SequenceDuration - .001f), EUpdatePositionMethod::Jump));
}

void UDDMatchIntroComponent::UpdateIntro(const FMatchStateData& Data, float ServerTime)
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController()) return;
	const bool bWaitPhase = Data.Phase == EMatchPhase::Lobby;
	if (!bWaitPhase && Data.Phase != EMatchPhase::Intro) { StopIntro(); return; }
	if (bActive && (IntroWorld.Get() != GetWorld() || (!bWaiting && ActiveRoundId != Data.RoundId))) StopIntro();
	if (!bActive)
	{
		PreviousViewTarget = PC->GetViewTarget();
		bPreviousAutoCamera = PC->bAutoManageActiveCameraTarget;
		IntroWorld = GetWorld();
		ActiveRoundId = Data.RoundId;
		bActive = true;
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		PC->bAutoManageActiveCameraTarget = false;
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = PC;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		IntroCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SpawnParams);
		if (IntroCamera)
		{
			IntroCamera->SetReplicates(false);
			IntroCamera->GetCameraComponent()->SetFieldOfView(60.f);
			PC->SetViewTarget(IntroCamera);
		}
		SetComponentTickEnabled(true);
		int32 HighestRing = INDEX_NONE, Count = 0;
		WaitingCenter = FVector::ZeroVector;
		for (TActorIterator<ADDArenaZone> It(GetWorld()); It; ++It)
		{
			if (It->GetRingIndex() > HighestRing) { HighestRing = It->GetRingIndex(); Count = 0; WaitingCenter = FVector::ZeroVector; }
			if (It->GetRingIndex() == HighestRing) { WaitingCenter += It->GetActorLocation(); ++Count; }
		}
		if (Count) WaitingCenter /= Count;
		if (!bWaitPhase && IntroCamera)
		{
			const FVector Location = Data.IntroCenter + MapCameraStartOffset;
			IntroCamera->SetActorLocationAndRotation(Location, (Data.IntroCenter - Location).Rotation());
		}
	}
	bWaiting = bWaitPhase;
	ActiveRoundId = Data.RoundId;
	if (bWaitPhase)
	{
		if (IntroCamera)
		{
			const FVector Location = WaitingCenter + MapCameraStartOffset.RotateAngleAxis(FMath::Fmod(ServerTime * WaitingOrbitSpeed, 360.f), FVector::UpVector);
			IntroCamera->SetActorLocationAndRotation(Location, (WaitingCenter - Location).Rotation());
			PC->SetViewTarget(IntroCamera);
		}
		return;
	}
	const float TransitionDuration = FMath::Max(.1f, Data.IntroStartServerTime - Data.IntroTransitionStartServerTime);
	const float TransitionAlpha = FMath::Clamp((ServerTime - Data.IntroTransitionStartServerTime) / TransitionDuration, 0.f, 1.f);
	// First third: fade to black; middle third: hold; final third: reveal sequence's first frame.
	if (ServerTime < Data.IntroStartServerTime)
	{
		if (PC->PlayerCameraManager)
		{
			const float Fade = TransitionAlpha < 1.f / 3.f ? TransitionAlpha * 3.f :
				TransitionAlpha < 2.f / 3.f ? 1.f : (1.f - TransitionAlpha) * 3.f;
			PC->PlayerCameraManager->SetManualCameraFade(Fade, FLinearColor::Black, false);
			bOwnsFade = true;
		}
		if (TransitionAlpha < 1.f / 3.f) return;
	}
	if (!bMapPrepared && ServerTime < Data.IntroMapEndServerTime)
	{
		if (IntroCamera)
		{
			const FVector Location = Data.IntroCenter + MapCameraStartOffset;
			IntroCamera->SetActorLocationAndRotation(Location, (Data.IntroCenter - Location).Rotation());
			PC->SetViewTarget(IntroCamera);
		}
		StartMapSequence(Data, FMath::Max(ServerTime, Data.IntroStartServerTime));
		bMapPrepared = true;
		if (SequencePlayer && ServerTime < Data.IntroStartServerTime) SequencePlayer->Pause();
	}
	if (ServerTime < Data.IntroStartServerTime) return;
	if (bOwnsFade && PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->StopCameraFade();
		bOwnsFade = false;
	}
	if (!bMapPlaying && SequencePlayer)
	{
		const float MapDuration = FMath::Max(.1f, Data.IntroMapEndServerTime - Data.IntroStartServerTime);
		const float Elapsed = FMath::Clamp((ServerTime - Data.IntroStartServerTime) / MapDuration, 0.f, 1.f);
		SequencePlayer->SetPlaybackPosition(FMovieSceneSequencePlaybackParams(
			static_cast<float>(SequencePlayer->GetStartTime().AsSeconds() + Elapsed * FMath::Max(0.0, SequencePlayer->GetDuration().AsSeconds() - .001)), EUpdatePositionMethod::Jump));
		SequencePlayer->Play();
		bMapPlaying = true;
	}
	if (ServerTime < Data.IntroMapEndServerTime)
	{
		if (SequencePlayer && SequencePlayer->GetActiveCameraComponent()) return;
		if (IntroCamera)
		{
			const float Alpha = FMath::Clamp((ServerTime - Data.IntroStartServerTime) /
				FMath::Max(.1f, Data.IntroMapEndServerTime - Data.IntroStartServerTime), 0.f, 1.f);
			const FVector Location = Data.IntroCenter + FMath::Lerp(MapCameraStartOffset, MapCameraEndOffset, Alpha);
			IntroCamera->SetActorLocationAndRotation(Location, (Data.IntroCenter - Location).Rotation());
			PC->SetViewTarget(IntroCamera);
		}
		return;
	}
	if (!bPersonalShot)
	{
		StopMapSequence();
		bPersonalShot = true;
		if (IntroCamera) PC->SetViewTarget(IntroCamera);
	}
	APawn* OwnPawn = PC->GetPawn();
	if (OwnPawn && IntroCamera && !bReturningCamera)
	{
		const float Alpha = FMath::Clamp((ServerTime - Data.IntroMapEndServerTime) /
			FMath::Max(.1f, Data.PhaseEndServerTime - Data.IntroMapEndServerTime), 0.f, 1.f);
		const FVector Focus = OwnPawn->GetActorLocation() + FVector(0, 0, PlayerFocusHeight);
		const FVector Location = OwnPawn->GetActorLocation() + OwnPawn->GetActorForwardVector() *
			FMath::Lerp(PlayerCameraDistance, PlayerCameraDistance * .8f, Alpha) + FVector(0, 0, PlayerCameraHeight);
		IntroCamera->SetActorLocationAndRotation(Location, (Focus - Location).Rotation());
		if (ServerTime >= Data.PhaseEndServerTime - .3f)
		{
			PC->SetViewTargetWithBlend(OwnPawn, .3f);
			bReturningCamera = true;
		}
	}
}

void UDDMatchIntroComponent::StopMapSequence()
{
	if (SequencePlayer) SequencePlayer->Stop();
	SequencePlayer = nullptr;
	if (IsValid(SequenceActor)) SequenceActor->Destroy();
	SequenceActor = nullptr;
}

void UDDMatchIntroComponent::StopIntro(bool bRestoreCamera)
{
	if (!bActive) return;
	StopMapSequence();
	if (APlayerController* PC = Cast<APlayerController>(GetOwner()))
	{
		if (bOwnsFade && PC->PlayerCameraManager) PC->PlayerCameraManager->StopCameraFade();
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		PC->bAutoManageActiveCameraTarget = bPreviousAutoCamera;
		if (bRestoreCamera && IntroWorld.Get() == GetWorld())
		{
			AActor* RestoreTarget = PC->GetPawn() ? static_cast<AActor*>(PC->GetPawn()) : PreviousViewTarget.Get();
			if (IsValid(RestoreTarget)) PC->SetViewTarget(RestoreTarget);
		}
	}
	if (IsValid(IntroCamera)) IntroCamera->Destroy();
	IntroCamera = nullptr;
	PreviousViewTarget.Reset();
	IntroWorld.Reset();
	bActive = false;
	bWaiting = false;
	bMapPrepared = false;
	bMapPlaying = false;
	bOwnsFade = false;
	bPersonalShot = false;
	bReturningCamera = false;
	SetComponentTickEnabled(false);
}

void UDDMatchIntroComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (const ADDGameState* State = GetWorld()->GetGameState<ADDGameState>())
		UpdateIntro(State->GetMatchData(), State->GetServerWorldTimeSeconds());
	else StopIntro();
}

void UDDMatchIntroComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopIntro(false);
	Super::EndPlay(EndPlayReason);
}
