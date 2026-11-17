#include "System/DDMatchIntroComponent.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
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
	if (!Sequence) return;
	FMovieSceneSequencePlaybackSettings Settings;
	Settings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceRestoreState;
	Settings.bPauseAtEnd = true;
	ALevelSequenceActor* CreatedActor = nullptr;
	SequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(this, Sequence, Settings, CreatedActor);
	SequenceActor = CreatedActor;
	if (!SequencePlayer) return;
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
	if (Data.Phase != EMatchPhase::Intro) { StopIntro(); return; }
	if (bActive && (IntroWorld.Get() != GetWorld() || ActiveRoundId != Data.RoundId)) StopIntro();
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
		if (ServerTime < Data.IntroMapEndServerTime) StartMapSequence(Data, ServerTime);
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
