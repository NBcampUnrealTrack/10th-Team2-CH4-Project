// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// UHT Header
#include "DDLobbyEnums.generated.h"

// Lobby team. Red/Blue match FPlayerMatchResult::TeamId 0/1, None maps to INDEX_NONE.
UENUM(BlueprintType)
enum class ETeam : uint8
{
	Red = 0 UMETA(DisplayName = "Red"),
	Blue = 1 UMETA(DisplayName = "Blue"),
	None = 255 UMETA(DisplayName = "None")
};

// Map rule axis (separate from Solo/Team, which is EMatchType).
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
	None UMETA(DisplayName = "None"),
	// 호스트가 로비를 잠금
	LockedLobby UMETA(DisplayName = "LockedLobby"),
	// 게임이 이미 시작됨
	MatchStarted UMETA(DisplayName = "MatchStarted")
};

// Why the server refused a lobby request. The first five match EDDEquipRejectReason.
UENUM(BlueprintType)
enum class EDDLobbyRejectReason : uint8
{
	Ready UMETA(DisplayName = "Ready"),
	InvalidItem UMETA(DisplayName = "InvalidItem"),
	Attacking UMETA(DisplayName = "Attacking"),
	ApplyFailed UMETA(DisplayName = "ApplyFailed"),
	WeaponLocked UMETA(DisplayName = "WeaponLocked"),
	NotInLobby UMETA(DisplayName = "NotInLobby"),
	NotHost UMETA(DisplayName = "NotHost"),
	NotTeamMode UMETA(DisplayName = "NotTeamMode"),
	InvalidTeam UMETA(DisplayName = "InvalidTeam"),
	TeamFull UMETA(DisplayName = "TeamFull"),
	None UMETA(DisplayName = "None")
};

// Why the lobby cannot start the countdown. None means it can start.
UENUM(BlueprintType)
enum class EDDLobbyStartBlock : uint8
{
	None UMETA(DisplayName = "None"),
	Traveling UMETA(DisplayName = "Traveling"),
	NotEnoughPlayers UMETA(DisplayName = "NotEnoughPlayers"),
	NotAllReady UMETA(DisplayName = "NotAllReady"),
	TeamUnassigned UMETA(DisplayName = "TeamUnassigned"),
	TeamEmpty UMETA(DisplayName = "TeamEmpty"),
	TeamUnbalanced UMETA(DisplayName = "TeamUnbalanced")
};

namespace DDLobbyTeam
{
	// Team id used by the match code (FPlayerMatchResult::TeamId, FMatchResult::WinnerTeamId).
	inline int32 ToMatchTeamId(ETeam Team)
	{
		return Team == ETeam::None ? INDEX_NONE : static_cast<int32>(Team);
	}

	inline ETeam FromMatchTeamId(int32 TeamId)
	{
		return TeamId == 0 ? ETeam::Red : TeamId == 1 ? ETeam::Blue : ETeam::None;
	}

	// Player list dot colour. Transparent hides the dot (solo).
	inline FLinearColor GetColor(ETeam Team)
	{
		switch (Team)
		{
		case ETeam::Red:
			return FLinearColor(0.85f, 0.15f, 0.15f);
		case ETeam::Blue:
			return FLinearColor(0.15f, 0.35f, 0.9f);
		default:
			return FLinearColor::Transparent;
		}
	}
}

namespace DDLobbyError
{
	// PreLogin error strings. The client receives them as the network failure message.
	inline const TCHAR* Full = TEXT("DD_LOBBY_FULL");
	inline const TCHAR* MatchStarted = TEXT("DD_LOBBY_MATCH_STARTED");
}
