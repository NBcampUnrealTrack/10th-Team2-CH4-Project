// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DontDropPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;

/**
 *  Basic PlayerController class for a third person game
 *  Manages input mappings
 */
UCLASS(abstract)
class ADontDropPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	UFUNCTION(Exec)
	void DDInputState();
	UFUNCTION(Client, Reliable)
	void ClientEnterLobby();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void SetMatchSpectateTarget(APawn* Target);
	virtual void PostSeamlessTravel() override;
	virtual void ReceivedPlayer() override;
	virtual void AcknowledgePossession(APawn* P) override;
	// Call after additional local BP initialization when automatic readiness is disabled.
	UFUNCTION(BlueprintCallable, Category = "Match")
	void NotifyArenaReady();
	UFUNCTION(BlueprintCallable, Category = "Match")
	void SpectateNextPlayer();
	
protected:
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	bool bAutomaticallyReportArenaReady = true;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category ="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;
	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

private:
	void LogInputState(bool bShowOnScreen);
	UFUNCTION(Server, Reliable)
	void ServerLogInputState();
	friend struct FDDMatchTestAccess;
	UPROPERTY(ReplicatedUsing = OnRep_MatchSpectateTarget)
	TObjectPtr<APawn> MatchSpectateTarget;
	UFUNCTION()
	void OnRep_MatchSpectateTarget();
	FTimerHandle MatchPollTimer;
	TWeakObjectPtr<APawn> ReportedReadyPawn;
	bool bMatchInputLocked = false;
	bool bAwaitingLobbyPawnCamera = false;
	TWeakObjectPtr<UWorld> LobbyWorld;
	TWeakObjectPtr<APawn> InitializedLobbyPawn;
	void FinishLobbyPossession();
	void PollArenaState();
	void StartMatchPolling();
	UFUNCTION(Server, Reliable)
	void ServerConfirmArenaReady(APawn* ReadyPawn);
	UFUNCTION(Server, Reliable)
	void ServerSpectateNextPlayer();

};
