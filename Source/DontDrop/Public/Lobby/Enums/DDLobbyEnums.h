// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// UHT Header
#include "DDLobbyEnums.generated.h"

UENUM(BlueprintType)
enum class ETeam : uint8
{
	Red UMETA(DisplayName = "Red"),
	Blue UMETA(DisplayName = "Blue")
};

UENUM(BlueprintType)
enum class EGameMode : uint8
{
	Original UMETA(DisplayName = "Original"),
	Flag UMETA(DisplayName = "Flag"),
	Quest UMETA(DisplayName = "Quest")
};

UENUM(BlueprintType)
enum class EJoinState : uint8
{
	Continue UMETA(DisplayName = "Continue"),
	DataCheck UMETA(DisplayName = "DataCheck"),
	MaxCheck UMETA(DisplayName = "MaxCheck"),
	Complete UMETA(DisplayName = "Complete"),
	Fail UMETA(DisplayName = "Fail")
};

UENUM(BlueprintType)
enum class EFailConnect : uint8
{
	// 데이터 검증 실패
	InvalidPlayerData UMETA(DisplayName = "InvalidPlayerData"),
	// 게임 시작, 로비 삭제 등의 이유로 로비가 사라졌을 경우
	InvalidSession UMETA(DisplayName = "InvalidSession"),
	// 인터넷 끊기는 상태
	LostConnect UMETA(DisplayName = "LostConnect"),
	// 이외의 접속 실패
	FailConnect UMETA(DisplayName = "FailConnect"),
	// 최대 인원으로 인한 실패
	FullPlayer UMETA(DisplayName = "FullPlayer"),
	// 시간 초과
	TimeOut UMETA(DisplayName = "TimeOut"),
	// 정상 접속
	None UMETA(DisplayName = "None")
};