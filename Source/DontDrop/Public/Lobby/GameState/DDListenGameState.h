// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "GameFramework/GameStateBase.h"

// Struct include
#include "Lobby/Structs/DDLobbyStruct.h"

// UHT include
#include "DDListenGameState.generated.h"

class ADDListenPlayerState;

// Lobby state changed: lobby data, host, countdown, start block, a player joined/left or a player's
// ready/equipment/team changed. Fires on server (listen host) and clients.
DECLARE_MULTICAST_DELEGATE(FOnLobbyStateChanged);

// Lobby-wide state. Replaces ADDLobbyGameState (same host / countdown functions).
// Per-player data lives in ADDListenPlayerState; GetServerPlayerList builds a snapshot from PlayerArray.
UCLASS()
class DONTDROP_API ADDListenGameState : public AGameStateBase
{
	GENERATED_BODY()

	// Methods
public:
	// Life Cycle Methods
	//
	// Replicated
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	//
	// PlayerArray changes (server and clients)
	virtual void AddPlayerState(APlayerState* PlayerState) override;
	virtual void RemovePlayerState(APlayerState* PlayerState) override;

	// Host / Countdown Methods (same as ADDLobbyGameState)
	//
	// Server only
	void SetHostPlayerState(APlayerState* InHostPlayerState);
	APlayerState* GetHostPlayerState() const { return HostPlayerState; }
	bool IsHost(const APlayerState* PlayerState) const { return PlayerState && PlayerState == HostPlayerState; }
	//
	// Server only. -1 means no countdown.
	void SetStartCountdownEndTime(float InEndServerTime);
	float GetStartCountdownEndTime() const { return StartCountdownEndServerTime; }
	//
	// Why the countdown cannot start (None when it can). Server only setter.
	void SetStartBlock(EDDLobbyStartBlock InStartBlock);
	EDDLobbyStartBlock GetStartBlock() const { return StartBlock; }

	// LobbyData Methods
	//
	// Lobby data (replicated)
	const FLobbyData& GetLobbyData() const { return LobbyData; }
	EMatchType GetMatchType() const { return LobbyData.MatchType; }
	bool IsFullLobby() const { return LobbyData.CurPlayer >= LobbyData.MaxPlayer; }
	//
	// Server only
	bool SetMaxPlayer(int32 Value);
	bool SetGameMode(EGameMode Value);
	bool SetMatchType(EMatchType Value);

	// PlayerList Methods (built from PlayerArray)
	//
	// Snapshot of every lobby player
	TArray<FServerPlayerData> GetServerPlayerList() const;
	//
	// Lobby players in join order
	TArray<ADDListenPlayerState*> GetLobbyPlayers() const;
	//
	// Every lobby player is ready (false when empty)
	bool IsAllReady() const;
	//
	// Players on a team
	int32 CountTeam(ETeam Team) const;
	//
	// Player list and lobby data together
	void LobbyState(TArray<FServerPlayerData>& PlayerList, FLobbyData& LobbyInfo) const;

	// Notify Methods
	//
	// Broadcast OnLobbyStateChanged locally (called by players' RepNotifies)
	void NotifyLobbyChanged();

protected:
	// RepNotify
	UFUNCTION()
	void OnRep_LobbyData();

	UFUNCTION()
	void OnRep_LobbyState();

	// Server: keep LobbyData.CurPlayer in step with PlayerArray.
	void UpdateCurPlayer();

	// Properties
public:
	FOnLobbyStateChanged OnLobbyStateChanged;

protected:
	UPROPERTY(ReplicatedUsing = OnRep_LobbyData)
	FLobbyData LobbyData;

	UPROPERTY(ReplicatedUsing = OnRep_LobbyState)
	TObjectPtr<APlayerState> HostPlayerState;

	UPROPERTY(ReplicatedUsing = OnRep_LobbyState)
	float StartCountdownEndServerTime = -1.f;

	UPROPERTY(ReplicatedUsing = OnRep_LobbyState)
	EDDLobbyStartBlock StartBlock = EDDLobbyStartBlock::NotEnoughPlayers;
};
