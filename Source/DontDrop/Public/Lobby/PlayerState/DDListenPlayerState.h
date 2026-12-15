// 26/12/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "GameFramework/PlayerState.h"

// Type include
#include "Lobby/Enums/DDLobbyEnums.h"
#include "Types/DDMatchTypes.h"

// UHT include
#include "DDListenPlayerState.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnDDListenPlayerChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDDListenRequestRejected, EDDLobbyRejectReason);

// Lobby player: ready, equipment and team. Replaces ADDLobbyPlayerState (same function and event names).
// Requests run on the owning client and are validated by the server (ADDListenGameMode).
UCLASS()
class DONTDROP_API ADDListenPlayerState : public APlayerState
{
	GENERATED_BODY()

	// Methods
public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Ready Methods
	//
	// Ready state (replicated)
	bool IsLobbyReady() const { return bLobbyReady; }
	//
	// Owning client -> server
	UFUNCTION(Server, Reliable)
	void ServerSetLobbyReady(bool bNewReady);

	// Equipment Methods
	//
	// DataTable row names (replicated)
	FName GetWeaponId() const { return WeaponId; }
	FName GetArmorId() const { return ArmorId; }
	//
	// Owning client: checks the local unlock state, then asks the server.
	void RequestSelectEquipment(FName InWeaponId, FName InArmorId);
	//
	// Server: equip the current pawn / restore the saved loadout after travel.
	void ApplyEquipmentToPawn();
	void RestoreSavedLoadout();

	// Team Methods
	//
	// Team (replicated). ETeam::None in solo.
	ETeam GetTeam() const { return Team; }
	int32 GetMatchTeamId() const { return DDLobbyTeam::ToMatchTeamId(Team); }
	//
	// Owning client -> server. Only in team mode and while not ready.
	UFUNCTION(Server, Reliable)
	void ServerRequestTeam(ETeam NewTeam);
	//
	// Owning client -> server. Host only.
	UFUNCTION(Server, Reliable)
	void ServerRequestMatchType(EMatchType NewMatchType);

	// Server Setters (ADDListenGameMode)
	void SetLobbyReadyByServer(bool bNewReady);
	void SetTeamByServer(ETeam NewTeam);
	void RejectRequest(EDDLobbyRejectReason Reason) { ClientRequestRejected(Reason); }

	// Properties
public:
	// Equipment changed (client: OnRep, listen host: called directly)
	FOnDDListenPlayerChanged OnEquipmentChanged;
	//
	// Equipment request refused. Owning client only.
	FOnDDListenRequestRejected OnEquipmentRejected;
	//
	// Ready / team changed
	FOnDDListenPlayerChanged OnReadyChanged;
	FOnDDListenPlayerChanged OnTeamChanged;
	//
	// Team or match type request refused. Owning client only.
	FOnDDListenRequestRejected OnRequestRejected;

	// Methods
protected:
	virtual void BeginPlay() override;

	UFUNCTION(Server, Reliable)
	void ServerSelectEquipment(FName InWeaponId, FName InArmorId);

	UFUNCTION(Client, Reliable)
	void ClientEquipmentRejected(EDDLobbyRejectReason Reason);

	UFUNCTION(Client, Reliable)
	void ClientRequestRejected(EDDLobbyRejectReason Reason);

	UFUNCTION()
	void OnRep_LobbyReady();

	UFUNCTION()
	void OnRep_Equipment();

	UFUNCTION()
	void OnRep_Team();

	// Tell the lobby GameState so list widgets refresh once.
	void NotifyLobbyChanged() const;

	// Properties
protected:
	// Separate from the match "arrived" readiness.
	UPROPERTY(ReplicatedUsing = OnRep_LobbyReady)
	bool bLobbyReady = false;

	UPROPERTY(ReplicatedUsing = OnRep_Equipment)
	FName WeaponId;

	UPROPERTY(ReplicatedUsing = OnRep_Equipment)
	FName ArmorId;

	UPROPERTY(ReplicatedUsing = OnRep_Team)
	ETeam Team = ETeam::None;
};
