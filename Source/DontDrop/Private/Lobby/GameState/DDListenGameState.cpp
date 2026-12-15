// 26/11/13 Copyright Jinho Song

// Base include
#include "Lobby/GameState/DDListenGameState.h"

// Lobby include
#include "Lobby/PlayerState/DDListenPlayerState.h"

// Engine include
#include "Net/UnrealNetwork.h"

// Life Cycle Methods
//
// Replicated
void ADDListenGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADDListenGameState, LobbyData);
	DOREPLIFETIME(ADDListenGameState, HostPlayerState);
	DOREPLIFETIME(ADDListenGameState, StartCountdownEndServerTime);
	DOREPLIFETIME(ADDListenGameState, StartBlock);
}
//
// Player Joined
void ADDListenGameState::AddPlayerState(APlayerState* PlayerState)
{
	Super::AddPlayerState(PlayerState);
	UpdateCurPlayer();
	NotifyLobbyChanged();
}
//
// Player Left
void ADDListenGameState::RemovePlayerState(APlayerState* PlayerState)
{
	Super::RemovePlayerState(PlayerState);
	UpdateCurPlayer();
	NotifyLobbyChanged();
}

// Host / Countdown Methods
void ADDListenGameState::SetHostPlayerState(APlayerState* InHostPlayerState)
{
	if (HasAuthority() && HostPlayerState != InHostPlayerState)
	{
		HostPlayerState = InHostPlayerState;
		NotifyLobbyChanged();
	}
}

void ADDListenGameState::SetStartCountdownEndTime(float InEndServerTime)
{
	if (HasAuthority() && StartCountdownEndServerTime != InEndServerTime)
	{
		StartCountdownEndServerTime = InEndServerTime;
		NotifyLobbyChanged();
	}
}

void ADDListenGameState::SetStartBlock(EDDLobbyStartBlock InStartBlock)
{
	if (HasAuthority() && StartBlock != InStartBlock)
	{
		StartBlock = InStartBlock;
		NotifyLobbyChanged();
	}
}

// LobbyData Methods
bool ADDListenGameState::SetMaxPlayer(int32 Value)
{
	if (!HasAuthority() || Value < 2 || Value > 6 || Value < LobbyData.CurPlayer)
	{
		return false;
	}

	if (LobbyData.MaxPlayer != Value)
	{
		LobbyData.MaxPlayer = Value;
		OnRep_LobbyData();
	}
	return true;
}

bool ADDListenGameState::SetGameMode(EGameMode Value)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (LobbyData.GameMode != Value)
	{
		LobbyData.GameMode = Value;
		OnRep_LobbyData();
	}
	return true;
}

bool ADDListenGameState::SetMatchType(EMatchType Value)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (LobbyData.MatchType != Value)
	{
		LobbyData.MatchType = Value;
		OnRep_LobbyData();
	}
	return true;
}

void ADDListenGameState::UpdateCurPlayer()
{
	if (HasAuthority() && LobbyData.CurPlayer != PlayerArray.Num())
	{
		LobbyData.CurPlayer = PlayerArray.Num();
		OnRep_LobbyData();
	}
}

// PlayerList Methods
TArray<FServerPlayerData> ADDListenGameState::GetServerPlayerList() const
{
	TArray<FServerPlayerData> PlayerList;
	for (const ADDListenPlayerState* Player : GetLobbyPlayers())
	{
		FServerPlayerData& Data = PlayerList.AddDefaulted_GetRef();
		Data.IsOnReady = Player->IsLobbyReady();
		Data.bIsHost = IsHost(Player);
		Data.PlayerId = Player->GetPlayerId();
		Data.WeaponId = Player->GetWeaponId();
		Data.ArmorId = Player->GetArmorId();
		Data.Team = Player->GetTeam();
		Data.PlayerName = FText::FromString(Player->GetPlayerName());
	}
	return PlayerList;
}

TArray<ADDListenPlayerState*> ADDListenGameState::GetLobbyPlayers() const
{
	TArray<ADDListenPlayerState*> Players;
	for (APlayerState* PlayerState : PlayerArray)
	{
		ADDListenPlayerState* Player = Cast<ADDListenPlayerState>(PlayerState);
		if (IsValid(Player) && !Player->IsOnlyASpectator())
		{
			Players.Add(Player);
		}
	}
	return Players;
}

bool ADDListenGameState::IsAllReady() const
{
	const TArray<ADDListenPlayerState*> Players = GetLobbyPlayers();
	if (Players.IsEmpty())
	{
		return false;
	}

	for (const ADDListenPlayerState* Player : Players)
	{
		if (!Player->IsLobbyReady())
		{
			return false;
		}
	}
	return true;
}

int32 ADDListenGameState::CountTeam(ETeam Team) const
{
	int32 Count = 0;
	for (const ADDListenPlayerState* Player : GetLobbyPlayers())
	{
		Count += Player->GetTeam() == Team ? 1 : 0;
	}
	return Count;
}

void ADDListenGameState::LobbyState(TArray<FServerPlayerData>& PlayerList, FLobbyData& LobbyInfo) const
{
	PlayerList = GetServerPlayerList();
	LobbyInfo = LobbyData;
}

// Notify Methods
void ADDListenGameState::NotifyLobbyChanged()
{
	OnLobbyStateChanged.Broadcast();
}

void ADDListenGameState::OnRep_LobbyData()
{
	NotifyLobbyChanged();
}

void ADDListenGameState::OnRep_LobbyState()
{
	NotifyLobbyChanged();
}
