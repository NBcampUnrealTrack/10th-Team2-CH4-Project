// 26/11/13 Copyright Jinho Song

#pragma once

#include "CoreMinimal.h"
#include "Lobby/Enums/DDLobbyEnums.h"
#include "Types/DDMatchTypes.h"
#include "DDLobbyStruct.generated.h"

// Read-only snapshot of one lobby player. Built from ADDListenPlayerState, not replicated by itself.
USTRUCT(BlueprintType)
struct FServerPlayerData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool IsOnReady = false;

	UPROPERTY(BlueprintReadOnly)
	bool bIsHost = false;

	UPROPERTY(BlueprintReadOnly)
	int32 PlayerId = INDEX_NONE;

	// DataTable row names (DT_Weaponss / DT_Armors)
	UPROPERTY(BlueprintReadOnly)
	FName WeaponId;

	UPROPERTY(BlueprintReadOnly)
	FName ArmorId;

	UPROPERTY(BlueprintReadOnly)
	ETeam Team = ETeam::None;

	UPROPERTY(BlueprintReadOnly)
	FText PlayerName;
};

// Lobby-wide settings replicated by ADDListenGameState.
USTRUCT(BlueprintType)
struct FLobbyData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	EGameMode GameMode = EGameMode::Original;

	// Solo or Team
	UPROPERTY(BlueprintReadOnly)
	EMatchType MatchType = EMatchType::Solo;

	UPROPERTY(BlueprintReadOnly)
	int32 MaxPlayer = 6;

	UPROPERTY(BlueprintReadOnly)
	int32 CurPlayer = 0;
};

// Equipment kept per participant across lobby and match levels.
USTRUCT(BlueprintType)
struct FDDLobbyLoadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName WeaponId;

	UPROPERTY(BlueprintReadOnly)
	FName ArmorId;
};
