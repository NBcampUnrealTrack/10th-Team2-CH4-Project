// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "GameFramework/GameStateBase.h"

//Struct include
#include "Lobby/Structs/DDLobbyStruct.h"

// UHT include
#include "DDListenGameState.generated.h"


// Delegate
//
// PlayerList Delegates
// 
// EquipmentId Delegate
DECLARE_MULTICAST_DELEGATE_ThreeParams(
	FOnEquipmentSelected,
	FText,  // PlayerName
	int32,  // EquipmentId
	bool    // IsWeapon
);
//
// Team Delegate
DECLARE_MULTICAST_DELEGATE_TwoParams(
	FOnTeamAssigned,
	ETeam,  // Team
	FText   // PlayerName
);

// Lobby state changed (server mutation and client RepNotify).
DECLARE_MULTICAST_DELEGATE(FOnLobbyStateChanged);

UCLASS()
class DONTDROP_API ADDListenGameState : public AGameStateBase
{
	GENERATED_BODY()

protected:

	// Methtods
public:

	// Life Cycle Methods
	// 
	// Replicated
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	//
	// BeginPlay
	virtual void BeginPlay() override;

	// RepNotify: notify local UI/listeners after replicated state changes.
	UFUNCTION()
	void OnRep_ServerPlayerList();

	UFUNCTION()
	void OnRep_LobbyData();



	// PlayerList Methods
	// 
	// Insert Player to PlayerList
	bool InsertPlayerToList(const FServerPlayerData& PlayerData);
	//
	// Remove Player from PlayerList
	bool RemovePlayerFromList(int32 PlayerId);
	//
	// Check All Player Ready
	bool IsAllReady() const;
	//
	// OnReady
	bool OnReady(int32 PlayerId);
	//
	// OffReady
	bool OffReady(int32 PlayerId);
	//
	// SelectedEquipment
	bool SelectedEquipment(int32 PlayerId, int32 EquipmentId, bool IsWeapon);
	//
	// Team Assignment
	bool AssignTeam(int32 PlayerId, ETeam Team);
	// 
	// Get Server Player List
	const TArray<FServerPlayerData>& GetServerPlayerList() const { return ServerPlayerList; }



	// LobbyData Methods
	// 
	// Check Lobby Is Full
	bool IsFullLobby() const { return LobbyData.CurPlayer >= LobbyData.MaxPlayer; }
	//
	// MaxPlayer Set
	bool SetMaxPlayer(int32 Value);
	//
	// GameMode Set
	bool SetGameMode(EGameMode Value);
	//
	// Link PlayerList Num To CurPlayer
	void LinkPlayerListNumToCurPlayer() { LobbyData.CurPlayer = ServerPlayerList.Num(); }
	//
	// Get LobbyData
	FLobbyData GetLobbyData() const { return LobbyData; }


	// GameState Methods
	// 
	// LobbyData Interface
	void LobbyState(TArray<FServerPlayerData>& PlayerList, FLobbyData& LobbyInfo) const;


protected:


	// Properties
public:
	// PlayerList Properties
	// 
	// Equipment Delegate Struct
	FOnEquipmentSelected OnEquipmentSelected;
	// 
	// Team Delegate Struct
	FOnTeamAssigned OnTeamAssigned;

	FOnLobbyStateChanged OnLobbyStateChanged;



protected:

	// PlayerList Properties
	// 
	// PlayerList
	UPROPERTY(ReplicatedUsing = OnRep_ServerPlayerList)
	TArray<FServerPlayerData> ServerPlayerList;

	// LobbyData Properties
	// 
	// LobbyData
	UPROPERTY(ReplicatedUsing = OnRep_LobbyData)
	FLobbyData LobbyData;
};
