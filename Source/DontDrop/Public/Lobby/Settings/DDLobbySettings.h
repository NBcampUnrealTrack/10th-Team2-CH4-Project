// 26/12/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Engine/DeveloperSettings.h"

// Input include
#include "InputCoreTypes.h"

// UHT include
#include "DDLobbySettings.generated.h"

class UDataTable;
class UWorld;

// Project Settings > Game > DD Lobby. Values live in Config/DefaultGame.ini.
// Lobby subsystems read these instead of GameInstance properties, so they work with any GameInstance class.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DD Lobby"))
class DONTDROP_API UDDLobbySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDDLobbySettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	static const UDDLobbySettings& Get() { return *GetDefault<UDDLobbySettings>(); }

	// Package name of a level setting, e.g. /Game/Level/L_Lobby. Empty if unset.
	FString GetLobbyLevelPackage() const { return LobbyLevel.GetLongPackageName(); }
	FString GetMainMenuLevelPackage() const { return MainMenuLevel.GetLongPackageName(); }

	// Session Properties
	//
	// true: UDDLobbySessionSubsystem runs sessions with the Lobby subsystems (C++).
	// false: it forwards to UDDGameInstance and the BP session graph (the previous path), for fallback.
	UPROPERTY(Config, EditAnywhere, Category = "Session")
	bool bUseLobbySessions = true;
	//
	// Extra setting key/value every DD lobby carries. Search keeps only matching lobbies (app 480 is shared).
	UPROPERTY(Config, EditAnywhere, Category = "Session")
	FName SessionFilterKey = TEXT("TEAM_KEY");

	UPROPERTY(Config, EditAnywhere, Category = "Session")
	FString SessionFilterValue = TEXT("DD");

	// Extra setting key holding the room name (encoded with DDSessionKeys::EncodeText).
	UPROPERTY(Config, EditAnywhere, Category = "Session")
	FName RoomNameKey = TEXT("ROOM_NAME");

	UPROPERTY(Config, EditAnywhere, Category = "Session", meta = (ClampMin = 2, ClampMax = 6))
	int32 MaxPlayers = 6;

	// Level Properties
	UPROPERTY(Config, EditAnywhere, Category = "Level", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> LobbyLevel;

	UPROPERTY(Config, EditAnywhere, Category = "Level", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> MainMenuLevel;

	// Test switch: lobbies created by UDDMakeLobbySubsystem open with ?game=<this class>, overriding the
	// level's GameMode (e.g. a BP child of ADDListenGameMode). Empty keeps the level's own GameMode.
	// Travel back from a match does not carry it; set the level's GameMode Override for the real switch.
	UPROPERTY(Config, EditAnywhere, Category = "Level", meta = (MetaClass = "/Script/Engine.GameModeBase"))
	FSoftClassPath ListenGameModeOverride;

	// Rule Properties
	UPROPERTY(Config, EditAnywhere, Category = "Rules", meta = (ClampMin = 1))
	int32 MinPlayersToStart = 2;

	UPROPERTY(Config, EditAnywhere, Category = "Rules", meta = (ClampMin = 0))
	float StartCountdownSeconds = 3.f;

	// Team mode: true requires equal team sizes (2/4/6), false allows a difference of one.
	UPROPERTY(Config, EditAnywhere, Category = "Rules")
	bool bRequireEvenTeams = true;

	// Input Properties (lobby screen, bound by the UI subsystem without input assets)
	//
	// Move to the other team
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	FKey TeamSwitchKey = EKeys::T;
	//
	// Host: switch solo / team
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	FKey MatchTypeKey = EKeys::M;

	// Equipment Properties
	UPROPERTY(Config, EditAnywhere, Category = "Equipment")
	TSoftObjectPtr<UDataTable> WeaponTable;

	UPROPERTY(Config, EditAnywhere, Category = "Equipment")
	TSoftObjectPtr<UDataTable> ArmorTable;

	UPROPERTY(Config, EditAnywhere, Category = "Equipment")
	FName DefaultWeaponId = TEXT("Bat");

	UPROPERTY(Config, EditAnywhere, Category = "Equipment")
	FName DefaultArmorId = TEXT("Medium");
};
