#include "System/DDMatchGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Map/DDArenaManager.h"
#include "System/DDGameState.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDMatch, Log, All);

ADDMatchGameMode::ADDMatchGameMode()
{
	GameStateClass = ADDGameState::StaticClass();
}

void ADDMatchGameMode::BeginPlay()
{
	Super::BeginPlay();
	SetupPIEAutoStart();
}

bool ADDMatchGameMode::IsPIEAutoStartEnabled() const
{
#if WITH_EDITOR
	return HasAuthority() && bAutoStartInPIE && GetWorld() && GetWorld()->WorldType == EWorldType::PIE;
#else
	return false;
#endif
}

void ADDMatchGameMode::SetupPIEAutoStart()
{
	if (!IsPIEAutoStartEnabled() || MatchData.Phase != EMatchPhase::Lobby) return;
	UE_LOG(LogDDMatch, Display, TEXT("Arena PIE test: waiting for %d ready player(s)."), FMath::Max(1, PIETestPlayerCount));
	GetWorldTimerManager().SetTimer(PIEStartTimer, this, &ThisClass::TryPIEAutoStart, 0.5f, true);
}

void ADDMatchGameMode::TryPIEAutoStart()
{
	if (!IsPIEAutoStartEnabled() || MatchData.Phase != EMatchPhase::Lobby)
	{
		GetWorldTimerManager().ClearTimer(PIEStartTimer);
		return;
	}
	if (RequestStartRound())
	{
		GetWorldTimerManager().ClearTimer(PIEStartTimer);
		UE_LOG(LogDDMatch, Display, TEXT("Arena PIE test: round started."));
	}
}

bool ADDMatchGameMode::RegisterArena(ADDArenaManager* InArena)
{
	if (!HasAuthority() || IsRoundInProgress() || !IsValid(InArena)
		|| InArena->GetWorld() != GetWorld() || !InArena->IsArenaReady())
	{
		return false;
	}
	Arena = InArena;
	return true;
}

bool ADDMatchGameMode::RequestStartRound()
{
	if (!HasAuthority() || MatchData.Phase != EMatchPhase::Lobby || !GetGameState<ADDGameState>())
	{
		return false;
	}
	// Also supports a start request before the placed manager's BeginPlay.
	if (!IsValid(Arena))
	{
		for (TActorIterator<ADDArenaManager> It(GetWorld()); It; ++It)
		{
			if (!It->InitializeArena() || !RegisterArena(*It)) return false;
			break;
		}
	}
	if ((bRequireReadyArena || IsValid(Arena)) && (!IsValid(Arena) || !Arena->IsArenaReady()))
	{
		UE_LOG(LogDDMatch, Warning, TEXT("Round start rejected: a ready arena is required."));
		return false;
	}

	TArray<APlayerState*> Candidates;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!IsValid(PC)) continue;
		APlayerState* PS = PC->GetPlayerState<APlayerState>();
		if (!IsValid(PS)) return false;
		if (PS->IsSpectator() || PS->IsOnlyASpectator()) continue;
		// Do not silently omit a connected participant whose pawn is not ready.
		if (!IsValid(PC->GetPawn())) return false;
		Candidates.AddUnique(PS);
	}
	const int32 RequiredPlayers = IsPIEAutoStartEnabled()
		? FMath::Max(1, PIETestPlayerCount) : FMath::Max(2, MinimumPlayers);
	if (Candidates.Num() < RequiredPlayers) return false;

	PlayerResults.Reset();
	ParticipantIndices.Reset();
	AliveParticipants.Reset();
	for (APlayerState* PS : Candidates)
	{
		FPlayerMatchResult Result;
		Result.PlayerId = PS->GetPlayerId();
		Result.PlayerName = PS->GetPlayerName();
		const int32 Index = PlayerResults.Add(Result);
		ParticipantIndices.Add(TWeakObjectPtr<APlayerState>(PS), Index);
		AliveParticipants.Add(Index);
	}
	BeginRound();
	return true;
}

void ADDMatchGameMode::BeginRound()
{
	GetWorldTimerManager().ClearTimer(PIEStartTimer);
	GetWorldTimerManager().ClearTimer(EliminationTimer);
	PendingEliminations.Reset();
	const int32 NextRoundId = MatchData.RoundId + 1;
	MatchData = FMatchStateData();
	MatchData.RoundId = NextRoundId;
	MatchData.Phase = EMatchPhase::Playing;
	MatchData.MatchType = EMatchType::Solo;
	PublishMatchState();
	if (IsValid(Arena) && Arena->IsArenaReady())
	{
		Arena->StartShrink(GetGameState<ADDGameState>()->GetServerWorldTimeSeconds());
	}
}

bool ADDMatchGameMode::RequestElimination(APlayerState* Target, EEliminationReason Reason, int32 ExpectedRoundId)
{
	if (!HasAuthority() || !IsRoundInProgress() || !IsValid(Target) || ExpectedRoundId != MatchData.RoundId
		|| (Reason != EEliminationReason::Fall && Reason != EEliminationReason::Disconnected))
	{
		return false;
	}
	const int32* Index = ParticipantIndices.Find(TWeakObjectPtr<APlayerState>(Target));
	if (!Index || !AliveParticipants.Contains(*Index)) return false;
	if (Reason == EEliminationReason::Disconnected)
	{
		// Preserve a disconnect even when a fall was already queued.
		PlayerResults[*Index].bDisconnected = true;
	}
	if (PendingEliminations.Contains(*Index)) return false;

	PendingEliminations.Add(*Index, Reason);
	if (PendingEliminations.Num() == 1)
	{
		EliminationTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ProcessPendingEliminations);
	}
	return true;
}

void ADDMatchGameMode::ProcessPendingEliminations()
{
	GetWorldTimerManager().ClearTimer(EliminationTimer);
	if (!IsRoundInProgress())
	{
		PendingEliminations.Reset();
		return;
	}
	if (PendingEliminations.IsEmpty()) return;

	TArray<int32> Eliminated;
	PendingEliminations.GenerateKeyArray(Eliminated);
	PendingEliminations.Reset();
	for (const int32 Index : Eliminated)
	{
		AliveParticipants.Remove(Index);
	}
	// Batch elimination uses competition ranking: two of four eliminated share third.
	const int32 Rank = AliveParticipants.Num() + 1;
	for (const int32 Index : Eliminated)
	{
		PlayerResults[Index].Rank = Rank;
	}

	EvaluateSoloResult();
	if (IsRoundInProgress()) PublishMatchState();
}

void ADDMatchGameMode::EvaluateSoloResult()
{
	if (!IsRoundInProgress() || AliveParticipants.Num() > 1) return;
	FMatchResult Result;
	Result.bDraw = AliveParticipants.IsEmpty();
	for (const int32 WinnerIndex : AliveParticipants)
	{
		PlayerResults[WinnerIndex].Rank = 1;
		Result.WinnerPlayerId = PlayerResults[WinnerIndex].PlayerId;
	}
	Result.Players = PlayerResults;
	Result.Players.Sort([](const FPlayerMatchResult& A, const FPlayerMatchResult& B)
	{
		return A.Rank == B.Rank ? A.PlayerId < B.PlayerId : A.Rank < B.Rank;
	});
	FinishRound(Result);
}

void ADDMatchGameMode::FinishRound(const FMatchResult& InResult)
{
	if (!HasAuthority() || !IsRoundInProgress()) return;
	MatchData.Result = InResult;
	MatchData.Result.bIsFinal = true;
	MatchData.Phase = EMatchPhase::Result;
	MatchData.PhaseEndServerTime = -1.0f;
	GetWorldTimerManager().ClearTimer(EliminationTimer);
	PendingEliminations.Reset();
	if (IsValid(Arena)) Arena->StopShrink();
	PublishMatchState();
}

void ADDMatchGameMode::Logout(AController* Exiting)
{
	if (Exiting)
	{
		RequestElimination(Exiting->GetPlayerState<APlayerState>(), EEliminationReason::Disconnected, GetRoundId());
	}
	Super::Logout(Exiting);
}

void ADDMatchGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (MatchData.Phase != EMatchPhase::Lobby)
	{
		if (IsValid(NewPlayer) && IsValid(NewPlayer->PlayerState))
		{
			NewPlayer->StartSpectatingOnly();
			NewPlayer->ClientGotoState(NAME_Spectating);
		}
		return;
	}
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
}

int32 ADDMatchGameMode::GetRoundId() const { return MatchData.RoundId; }
bool ADDMatchGameMode::IsRoundInProgress() const { return MatchData.Phase == EMatchPhase::Playing; }

void ADDMatchGameMode::PublishMatchState()
{
	MatchData.AlivePlayerCount = AliveParticipants.Num();
	if (ADDGameState* DDState = GetGameState<ADDGameState>())
	{
		DDState->SetMatchData(MatchData);
	}
}

void ADDMatchGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PIEStartTimer);
	GetWorldTimerManager().ClearTimer(EliminationTimer);
	Super::EndPlay(EndPlayReason);
}

// Team assignment and lobby travel will be integrated separately.
void ADDMatchGameMode::EvaluateTeamResult() {}
bool ADDMatchGameMode::RequestReturnToLobby() { return false; }
void ADDMatchGameMode::ReturnToLobby() {}
