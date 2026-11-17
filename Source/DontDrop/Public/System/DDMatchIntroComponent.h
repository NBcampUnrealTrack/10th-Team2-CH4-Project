#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Types/DDMatchTypes.h"
#include "DDMatchIntroComponent.generated.h"

class ACameraActor;
class ALevelSequenceActor;
class ULevelSequencePlayer;

UCLASS(ClassGroup = (Match), meta = (BlueprintSpawnableComponent))
class DONTDROP_API UDDMatchIntroComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UDDMatchIntroComponent();
	void UpdateIntro(const FMatchStateData& Data, float ServerTime);
	void StopIntro(bool bRestoreCamera = true);
	bool IsIntroActive() const { return bActive; }

protected:
	UPROPERTY(EditAnywhere, Category = "Match|Waiting", meta = (Units = "deg/s"))
	float WaitingOrbitSpeed = 12.f;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	UPROPERTY(EditAnywhere, Category = "Match|Intro")
	FVector MapCameraStartOffset = FVector(-1800, -1800, 1400);
	UPROPERTY(EditAnywhere, Category = "Match|Intro")
	FVector MapCameraEndOffset = FVector(-1100, -1100, 800);
	UPROPERTY(EditAnywhere, Category = "Match|Intro", meta = (ClampMin = "50", Units = "cm"))
	float PlayerCameraDistance = 280.f;
	UPROPERTY(EditAnywhere, Category = "Match|Intro", meta = (Units = "cm"))
	float PlayerCameraHeight = 60.f;
	UPROPERTY(EditAnywhere, Category = "Match|Intro", meta = (Units = "cm"))
	float PlayerFocusHeight = 30.f;

private:
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> IntroCamera;
	UPROPERTY(Transient)
	TObjectPtr<ALevelSequenceActor> SequenceActor;
	UPROPERTY(Transient)
	TObjectPtr<ULevelSequencePlayer> SequencePlayer;
	TWeakObjectPtr<AActor> PreviousViewTarget;
	TWeakObjectPtr<UWorld> IntroWorld;
	int32 ActiveRoundId = INDEX_NONE;
	bool bActive = false;
	bool bWaiting = false;
	bool bMapPrepared = false;
	bool bMapPlaying = false;
	bool bOwnsFade = false;
	FVector WaitingCenter = FVector::ZeroVector;
	bool bPersonalShot = false;
	bool bReturningCamera = false;
	bool bPreviousAutoCamera = true;
	void StartMapSequence(const FMatchStateData& Data, float ServerTime);
	void StopMapSequence();
};
