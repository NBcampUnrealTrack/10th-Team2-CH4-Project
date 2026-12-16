// 26/12/13 Copyright Jinho Song

// Base include
#include "Lobby/Settings/DDLobbySettings.h"

// Asset include
#include "Engine/DataTable.h"
#include "Engine/World.h"

UDDLobbySettings::UDDLobbySettings()
{
	// Defaults match the assets the System lobby uses today.
	LobbyLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Level/L_Lobby.L_Lobby")));
	MainMenuLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Level/L_MainMenu.L_MainMenu")));
	WeaponTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/CombatData/DT_Weaponss.DT_Weaponss")));
	ArmorTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/CombatData/DT_Armors.DT_Armors")));
}
