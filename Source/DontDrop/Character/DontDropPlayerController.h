// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Character/DDLobbyEquipmentTypes.h"
#include "DontDropPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class UDDMatchIntroComponent;

/**
 *  Basic PlayerController class for a third person game
 *  Manages input mappings
 */
UCLASS()
class ADontDropPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ADontDropPlayerController();
    // Call once from the confirmation button. Selection buttons only update UI-local IDs.
    UFUNCTION(BlueprintCallable, Category="Lobby|Equipment")
    void InitializeEquipment(FName WeaponID, FName ArmorID);
    UPROPERTY(BlueprintAssignable, Category="Lobby|Equipment")
    FDDInitializeEquipmentResult OnInitializeEquipmentResult;
    UFUNCTION(BlueprintPure, Category="Lobby|Equipment")
    FName GetSelectedLobbyArmorID() const { return SelectedLobbyArmorID; }
    // UI calls this on its owning controller, never on another player's pawn.
    UFUNCTION(BlueprintCallable, Category="Lobby|Equipment")
    void RequestLobbyWeaponSelection(FName NewWeaponID);
    UFUNCTION(BlueprintPure, Category="Lobby|Equipment")
    FName GetSelectedLobbyWeaponID() const { return SelectedLobbyWeaponID; }
    UPROPERTY(BlueprintAssignable, Category="Lobby|Equipment")
    FDDLobbyWeaponSelectionResult OnLobbyWeaponSelectionResult;
    virtual void SeamlessTravelTo(APlayerController* NewPC) override;
	UFUNCTION(Client, Reliable)
	void ClientEnterLobby();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void SetMatchSpectateTarget(APawn* Target);
	virtual void PostSeamlessTravel() override;
	virtual void ReceivedPlayer() override;
	virtual void OnRep_PlayerState() override;
	virtual void AcknowledgePossession(APawn* P) override;
	// Call after additional local BP initialization when automatic readiness is disabled.
	UFUNCTION(BlueprintCallable, Category = "Match")
	void NotifyArenaReady();
	UFUNCTION(BlueprintCallable, Category = "Match")
	void SpectateNextPlayer();
	
protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Match|Intro")
	TObjectPtr<UDDMatchIntroComponent> MatchIntro;
    virtual void OnPossess(APawn* InPawn) override;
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
    friend class ADDLobbyGameMode;
    friend class ADDMatchGameMode;
    UFUNCTION(Client, Reliable)
    void ClientRecordUnlockResult(const FGuid& MatchId, int32 Kills, bool bWon);
    UPROPERTY(Replicated)
    FName SelectedLobbyWeaponID;
    UPROPERTY(Replicated)
    FName SelectedLobbyArmorID;
    UFUNCTION(Server, Reliable)
    void ServerInitializeEquipment(FName WeaponID, FName ArmorID);
    UFUNCTION(Client, Reliable)
    void ClientInitializeEquipmentResult(FName WeaponID, FName ArmorID, EDDLobbyWeaponResult Result);
    UFUNCTION(Server, Reliable)
    void ServerSelectLobbyWeapon(FName NewWeaponID);
    UFUNCTION(Client, Reliable)
    void ClientLobbyWeaponSelectionResult(FName RequestedWeaponID, EDDLobbyWeaponResult Result);
    void ApplySelectedLobbyWeaponToPawn();
	friend struct FDDMatchTestAccess;
	UPROPERTY(ReplicatedUsing = OnRep_MatchSpectateTarget)
	TObjectPtr<APawn> MatchSpectateTarget;
	UFUNCTION()
	void OnRep_MatchSpectateTarget();
	FTimerHandle MatchPollTimer;
	TWeakObjectPtr<APawn> ReportedReadyPawn;
	bool bMatchInputLocked = false;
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
