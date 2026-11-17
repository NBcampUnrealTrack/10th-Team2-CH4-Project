// 26/11/13 Copyright Jinho Song

#pragma once

#include "CoreMinimal.h"
#include "Lobby/Enums/DDLobbyEnums.h"
#include "DDLobbyStruct.generated.h"

USTRUCT(BlueprintType)
struct FServerPlayerData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool IsOnReady = false;

	UPROPERTY(BlueprintReadOnly)
	int32 PlayerId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	int32 WeaponId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	int32 ArmorId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	double TryTime = 0.0;

	UPROPERTY(BlueprintReadOnly)
	double JoinedTime = 0.0;

	UPROPERTY(BlueprintReadOnly)
	ETeam Team = ETeam::Red;

	UPROPERTY(BlueprintReadOnly)
	EJoinState JoinState = EJoinState::Continue;

	UPROPERTY(BlueprintReadOnly)
	FText PlayerName;
};

USTRUCT(BlueprintType)
struct FLobbyData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	EGameMode GameMode = EGameMode::Original;

	UPROPERTY(BlueprintReadOnly)
	int32 MaxPlayer = 6;

	UPROPERTY(BlueprintReadOnly)
	int32 CurPlayer = 0;
};
