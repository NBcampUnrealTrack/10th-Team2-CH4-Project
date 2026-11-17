// 26/11/13 Copyright Jinho Song

#include "Lobby/GameState/DDListenGameState.h"
#include "Net/UnrealNetwork.h"

void ADDListenGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADDListenGameState, ServerPlayerList);
	DOREPLIFETIME(ADDListenGameState, LobbyData);
}

void ADDListenGameState::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority())
	{
		return;
	}

	LobbyData.GameMode = EGameMode::Original;
	LobbyData.MaxPlayer = 6;
	LobbyData.CurPlayer = ServerPlayerList.Num();
}

void ADDListenGameState::OnRep_ServerPlayerList()
{
	OnLobbyStateChanged.Broadcast();
}

void ADDListenGameState::OnRep_LobbyData()
{
	OnLobbyStateChanged.Broadcast();
}

bool ADDListenGameState::InsertPlayerToList(const FServerPlayerData& PlayerData)
{
	if (!HasAuthority() || PlayerData.PlayerId == INDEX_NONE || IsFullLobby())
	{
		return false;
	}

	for (const FServerPlayerData& Player : ServerPlayerList)
	{
		if (Player.PlayerId == PlayerData.PlayerId)
		{
			return false;
		}
	}

	ServerPlayerList.Add(PlayerData);
	LinkPlayerListNumToCurPlayer();
	OnLobbyStateChanged.Broadcast();
	return true;
}

bool ADDListenGameState::RemovePlayerFromList(int32 PlayerId)
{
	if (!HasAuthority())
	{
		return false;
	}

	for (int32 Index = 0; Index < ServerPlayerList.Num(); ++Index)
	{
		if (ServerPlayerList[Index].PlayerId == PlayerId)
		{
			ServerPlayerList.RemoveAt(Index);
			LinkPlayerListNumToCurPlayer();
			OnLobbyStateChanged.Broadcast();
			return true;
		}
	}

	return false;
}

bool ADDListenGameState::IsAllReady() const
{
	if (ServerPlayerList.IsEmpty())
	{
		return false;
	}

	for (const FServerPlayerData& Player : ServerPlayerList)
	{
		if (!Player.IsOnReady)
		{
			return false;
		}
	}

	return true;
}

bool ADDListenGameState::OnReady(int32 PlayerId)
{
	if (!HasAuthority())
	{
		return false;
	}

	for (FServerPlayerData& Player : ServerPlayerList)
	{
		if (Player.PlayerId == PlayerId)
		{
			if (Player.IsOnReady)
			{
				return true;
			}
			Player.IsOnReady = true;
			OnLobbyStateChanged.Broadcast();
			return true;
		}
	}

	return false;
}

bool ADDListenGameState::OffReady(int32 PlayerId)
{
	if (!HasAuthority())
	{
		return false;
	}

	for (FServerPlayerData& Player : ServerPlayerList)
	{
		if (Player.PlayerId == PlayerId)
		{
			if (!Player.IsOnReady)
			{
				return true;
			}
			Player.IsOnReady = false;
			OnLobbyStateChanged.Broadcast();
			return true;
		}
	}

	return false;
}

bool ADDListenGameState::SelectedEquipment(int32 PlayerId, int32 EquipmentId, bool IsWeapon)
{
	if (!HasAuthority() || EquipmentId == INDEX_NONE)
	{
		return false;
	}

	for (FServerPlayerData& Player : ServerPlayerList)
	{
		if (Player.PlayerId == PlayerId)
		{
			if (IsWeapon)
			{
				Player.WeaponId = EquipmentId;
			}
			else
			{
				Player.ArmorId = EquipmentId;
			}

			OnEquipmentSelected.Broadcast(Player.PlayerName, EquipmentId, IsWeapon);
			OnLobbyStateChanged.Broadcast();
			return true;
		}
	}

	return false;
}

bool ADDListenGameState::AssignTeam(int32 PlayerId, ETeam Team)
{
	if (!HasAuthority())
	{
		return false;
	}

	for (FServerPlayerData& Player : ServerPlayerList)
	{
		if (Player.PlayerId == PlayerId)
		{
			Player.Team = Team;
			OnTeamAssigned.Broadcast(Team, Player.PlayerName);
			OnLobbyStateChanged.Broadcast();
			return true;
		}
	}

	return false;
}

bool ADDListenGameState::SetMaxPlayer(int32 Value)
{
	if (!HasAuthority() || Value < 2 || Value > 6 || Value < LobbyData.CurPlayer)
	{
		return false;
	}

	if (LobbyData.MaxPlayer == Value)
	{
		return true;
	}

	LobbyData.MaxPlayer = Value;
	OnLobbyStateChanged.Broadcast();
	return true;
}

bool ADDListenGameState::SetGameMode(EGameMode Value)
{
	if (!HasAuthority())
	{
		return false;
	}

	LobbyData.GameMode = Value;
	OnLobbyStateChanged.Broadcast();
	return true;
}

void ADDListenGameState::LobbyState(TArray<FServerPlayerData>& PlayerList, FLobbyData& LobbyInfo) const
{
	PlayerList = ServerPlayerList;
	LobbyInfo = LobbyData;
}
