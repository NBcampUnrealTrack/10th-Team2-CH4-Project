#pragma once

#include "CoreMinimal.h"
#include "DDMatchTypes.generated.h"

class ULevelSequence;

UENUM(BlueprintType)
enum class EMatchPhase : uint8
{
	Lobby,
	Playing,
	Result,
	Intro,
	FinalResult
};

UENUM(BlueprintType)
enum class EMatchType : uint8
{
	Solo,
	Team
};

UENUM(BlueprintType)
enum class EEliminationReason : uint8
{
	Fall,
	Disconnected
};

USTRUCT(BlueprintType)
struct DONTDROP_API FPlayerMatchResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 PlayerId = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category = "Match")
    FString ParticipantKey;
    UPROPERTY(BlueprintReadOnly, Category = "Match")
    int32 Kills = 0;
    UPROPERTY(BlueprintReadOnly, Category = "Match")
    int32 Points = 0;

    // Cumulative series points; Points remains the per-round value.
    UPROPERTY(BlueprintReadOnly, Category = "Match|Series")
    int32 TotalScore = 0;

    // Set only when the series enters FinalResult.
    UPROPERTY(BlueprintReadOnly, Category = "Match|Series")
    int32 FinalRank = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	FString PlayerName;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 TeamId = INDEX_NONE;

	// 순위는 1부터 시작하며, INDEX_NONE은 미확정 상태.
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 Rank = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bDisconnected = false;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bEliminated = false;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 KillerPlayerId = INDEX_NONE;
};

// 결과 UI에 전달할 확정 결과. 승자가 없으면 해당 ID는 INDEX_NONE.
USTRUCT(BlueprintType)
struct DONTDROP_API FMatchResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bIsFinal = false;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bDraw = false;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 WinnerPlayerId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 WinnerTeamId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	TArray<FPlayerMatchResult> Players;
};

USTRUCT(BlueprintType)
struct DONTDROP_API FMatchStateData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 RoundId = 0;
    UPROPERTY(BlueprintReadOnly, Category = "Match|Series")
    int32 TotalRounds = 1;
    UPROPERTY(BlueprintReadOnly, Category = "Match|Series")
    int32 RoundNumber = 1;
    UPROPERTY(BlueprintReadOnly, Category = "Match|Series")
    TArray<FPlayerMatchResult> Standings;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	EMatchPhase Phase = EMatchPhase::Lobby;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	EMatchType MatchType = EMatchType::Solo;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 AlivePlayerCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 AliveTeamCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 ExpectedPlayerCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 ReadyPlayerCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	TArray<FPlayerMatchResult> Players;

	// 서버 시각(초). -1이면 종료 예정 시각 없음.
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	float PhaseEndServerTime = -1.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Match|Intro")
	float IntroStartServerTime = -1.f;
	UPROPERTY(BlueprintReadOnly, Category = "Match|Intro")
	float IntroTransitionStartServerTime = -1.f;
	UPROPERTY(BlueprintReadOnly, Category = "Match|Intro")
	float IntroMapEndServerTime = -1.f;
	UPROPERTY(BlueprintReadOnly, Category = "Match|Intro")
	FVector IntroCenter = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Match|Intro")
	TSoftObjectPtr<ULevelSequence> IntroSequence;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	FMatchResult Result;
};
