#include "System/DDMatchGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Map/DDArenaManager.h"
#include "Map/DDArenaZone.h"
#include "System/DDGameState.h"
#include "System/DDMatchTravelSubsystem.h"
#include "Combat/CombatComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"
#include "Character/DontDropPlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDMatch, Log, All);

ADDMatchGameMode::ADDMatchGameMode()
{
	GameStateClass = ADDGameState::StaticClass();
}

void ADDMatchGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (UGameInstance* Instance = GetGameInstance())
	{
		if (const UDDMatchTravelSubsystem* Travel = Instance->GetSubsystem<UDDMatchTravelSubsystem>())
		{
			ExpectedParticipantKeys = Travel->GetExpectedParticipants();
		}
	}
	PublishMatchState();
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
	// if ((!IsPIEAutoStartEnabled() && ExpectedParticipantKeys.IsEmpty()) || MatchData.Phase != EMatchPhase::Lobby) return;
	if (!HasAuthority() || MatchData.Phase != EMatchPhase::Lobby) return;
	UE_LOG(LogDDMatch, Display, TEXT("Arena: waiting for %d participants to finish loading."), GetRequiredPlayerCount());
	GetWorldTimerManager().SetTimer(PIEStartTimer, this, &ThisClass::TryPIEAutoStart, 0.5f, true);
}

void ADDMatchGameMode::TryPIEAutoStart()
{
	// if ((!IsPIEAutoStartEnabled() && ExpectedParticipantKeys.IsEmpty()) || MatchData.Phase != EMatchPhase::Lobby)
	if (!HasAuthority() || MatchData.Phase != EMatchPhase::Lobby)
	{
		GetWorldTimerManager().ClearTimer(PIEStartTimer);
		return;
	}
	PublishMatchState();
	if (RequestStartRound())
	{
		GetWorldTimerManager().ClearTimer(PIEStartTimer);
		UE_LOG(LogDDMatch, Display, TEXT("Arena: all participants ready; round started."));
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
	TSet<FString> ArrivedKeys;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!IsValid(PC)) continue;
		APlayerState* PS = PC->GetPlayerState<APlayerState>();
		if (!IsValid(PS)) return false;
		if (PS->IsSpectator() || PS->IsOnlyASpectator()) continue;
		if (!IsExpectedParticipant(PS)) continue;
		if (!IsPlayerReady(PC)) return false;
		const FString Key = UDDMatchTravelSubsystem::GetParticipantKey(PS);
		if (!ExpectedParticipantKeys.IsEmpty() && ArrivedKeys.Contains(Key)) return false;
		ArrivedKeys.Add(Key);
		Candidates.AddUnique(PS);
	}
	if (Candidates.Num() < GetRequiredPlayerCount()) return false;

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
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && IsParticipantAlive(PC->PlayerState)) SetPawnCombatActive(PC->GetPawn(), true);
	}
	if (GetGameInstance())
	{
		if (UDDMatchTravelSubsystem* Travel = GetGameInstance()->GetSubsystem<UDDMatchTravelSubsystem>()) Travel->ClearPendingMatch();
	}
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
	const int32 Rank = AliveParticipants.Num() + 1;
	for (const int32 Index : Eliminated)
	{
		PlayerResults[Index].Rank = Rank;
		PlayerResults[Index].bEliminated = true;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC) continue;
		const int32* Index = ParticipantIndices.Find(TWeakObjectPtr<APlayerState>(PC->PlayerState));
		if (Index && Eliminated.Contains(*Index)) EnterSpectating(PC);
	}
	UpdateAllSpectators();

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
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get()) SetPawnCombatActive(PC->GetPawn(), false);
	}
	PublishMatchState();
}

void ADDMatchGameMode::Logout(AController* Exiting)
{
	if (Exiting)
	{
		RequestElimination(Exiting->GetPlayerState<APlayerState>(), EEliminationReason::Disconnected, GetRoundId());
	}
	Super::Logout(Exiting);
	ReadyPawns.Remove(Cast<APlayerController>(Exiting));
}

void ADDMatchGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (MatchData.Phase != EMatchPhase::Lobby || (NewPlayer && !IsExpectedParticipant(NewPlayer->PlayerState)))
	{
		if (IsValid(NewPlayer) && IsValid(NewPlayer->PlayerState))
		{
			EnterSpectating(NewPlayer);
			UpdateSpectatorView(NewPlayer);
		}
		return;
	}
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	if (NewPlayer) SetPawnCombatActive(NewPlayer->GetPawn(), false);
}

int32 ADDMatchGameMode::GetRoundId() const { return MatchData.RoundId; }
bool ADDMatchGameMode::IsRoundInProgress() const { return MatchData.Phase == EMatchPhase::Playing; }

void ADDMatchGameMode::PublishMatchState()
{
	MatchData.AlivePlayerCount = AliveParticipants.Num();
	MatchData.Players = PlayerResults;
	MatchData.ExpectedPlayerCount = GetRequiredPlayerCount();
	if (MatchData.Phase == EMatchPhase::Lobby)
	{
		MatchData.ReadyPlayerCount = 0;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && IsPlayerReady(PC)) ++MatchData.ReadyPlayerCount;
		}
	}
	else MatchData.ReadyPlayerCount = PlayerResults.Num();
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

void ADDMatchGameMode::EvaluateTeamResult() {}
bool ADDMatchGameMode::RequestReturnToLobby() { return false; }
void ADDMatchGameMode::ReturnToLobby() {}

int32 ADDMatchGameMode::GetRequiredPlayerCount() const
{
	if (!ExpectedParticipantKeys.IsEmpty()) return ExpectedParticipantKeys.Num();
	return IsPIEAutoStartEnabled() ? FMath::Max(1, PIETestPlayerCount) : FMath::Max(2, MinimumPlayers);
}

bool ADDMatchGameMode::IsExpectedParticipant(const APlayerState* Player) const
{
	return IsValid(Player) && (ExpectedParticipantKeys.IsEmpty()
		|| ExpectedParticipantKeys.Contains(UDDMatchTravelSubsystem::GetParticipantKey(Player)));
}

bool ADDMatchGameMode::IsPlayerReady(APlayerController* Player) const
{
	if (!IsValid(Player) || !IsExpectedParticipant(Player->PlayerState)
		|| Player->PlayerState->IsSpectator() || !IsValid(Player->GetPawn())) return false;
	const TWeakObjectPtr<APawn>* ReadyPawn = ReadyPawns.Find(Player);
	if (!ReadyPawn || ReadyPawn->Get() != Player->GetPawn()) return false;
	const UCombatComponent* Combat = Player->GetPawn()->FindComponentByClass<UCombatComponent>();
	return !Combat || Combat->IsEquipmentReady();
}

void ADDMatchGameMode::ReportPlayerReady(APlayerController* Player, APawn* ReadyPawn)
{
	if (!HasAuthority() || MatchData.Phase != EMatchPhase::Lobby || !IsValid(Player)
		|| Player->GetWorld() != GetWorld() || !IsExpectedParticipant(Player->PlayerState)
		|| !IsValid(ReadyPawn) || Player->GetPawn() != ReadyPawn) return;
	ReadyPawns.Add(Player, ReadyPawn);
	SetPawnCombatActive(ReadyPawn, false);
	PublishMatchState();
}

bool ADDMatchGameMode::IsParticipantAlive(const APlayerState* Player) const
{
	const int32* Index = ParticipantIndices.Find(TWeakObjectPtr<APlayerState>(const_cast<APlayerState*>(Player)));
	return Index && AliveParticipants.Contains(*Index);
}

void ADDMatchGameMode::SetPawnCombatActive(APawn* Pawn, bool bActive, bool bEliminated)
{
	if (!IsValid(Pawn)) return;
	if (UCombatComponent* Combat = Pawn->FindComponentByClass<UCombatComponent>())
	{
		if (bEliminated || bActive) Combat->SetEliminated(bEliminated);
		Combat->SetCombatEnabled(bActive);
	}
	if (ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		if (bActive)
		{
			if (const uint8* Previous = SavedMovementModes.Find(Pawn))
			{
				Movement->SetMovementMode(*Previous == MOVE_None ? MOVE_Walking : static_cast<EMovementMode>(*Previous));
				SavedMovementModes.Remove(Pawn);
			}
		}
		else
		{
			if (!SavedMovementModes.Contains(Pawn)) SavedMovementModes.Add(Pawn, Movement->MovementMode);
			Character->StopJumping();
			Movement->StopMovementImmediately();
			Movement->DisableMovement();
		}
	}
	Pawn->ForceNetUpdate();
}

void ADDMatchGameMode::EnterSpectating(APlayerController* Player)
{
	if (!IsValid(Player) || !IsValid(Player->PlayerState)) return;
	APawn* OldPawn = Player->GetPawn();
	SetPawnCombatActive(OldPawn, false, true);
	Player->StartSpectatingOnly();
	Player->ClientGotoState(NAME_Spectating);
	if (IsValid(OldPawn))
	{
		Player->UnPossess();
		SavedMovementModes.Remove(OldPawn);
		OldPawn->Destroy();
	}
}

void ADDMatchGameMode::UpdateSpectatorView(APlayerController* Viewer, bool bNext)
{
	if (!HasAuthority() || !IsValid(Viewer) || IsParticipantAlive(Viewer->PlayerState)) return;
	TArray<APawn*> Targets;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && IsParticipantAlive(PC->PlayerState) && IsValid(PC->GetPawn())) Targets.Add(PC->GetPawn());
	}
	if (Targets.IsEmpty()) return;
	const int32 Current = Targets.IndexOfByKey(Cast<APawn>(Viewer->GetViewTarget()));
	const int32 Next = bNext && Current != INDEX_NONE ? (Current + 1) % Targets.Num() : 0;
	APawn* Target = Targets[Next];
	if (ADontDropPlayerController* MatchViewer = Cast<ADontDropPlayerController>(Viewer)) MatchViewer->SetMatchSpectateTarget(Target);
	Viewer->SetViewTarget(Target);
	Viewer->ClientSetViewTarget(Target);
}

void ADDMatchGameMode::UpdateAllSpectators()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->PlayerState && PC->PlayerState->IsOnlyASpectator()) UpdateSpectatorView(PC);
	}
}

bool ADDMatchGameMode::CanSpectate_Implementation(APlayerController* Viewer, APlayerState* ViewTarget)
{
	return Viewer && !IsParticipantAlive(Viewer->PlayerState) && IsParticipantAlive(ViewTarget);
}

void ADDMatchGameMode::RestartPlayer(AController* NewPlayer)
{
	if (MatchData.Phase != EMatchPhase::Lobby) return;
	Super::RestartPlayer(NewPlayer);
	if (NewPlayer) SetPawnCombatActive(NewPlayer->GetPawn(), false);
}

bool ADDMatchGameMode::FindArenaCenter(FVector& OutCenter) const
{
	if (!ArenaCenterTag.IsNone())
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(ArenaCenterTag))
			{
				OutCenter = It->GetActorLocation();
				return true;
			}
		}
	}
	int32 InnerRing = INDEX_NONE;
	int32 Count = 0;
	FVector Sum = FVector::ZeroVector;
	for (TActorIterator<ADDArenaZone> It(GetWorld()); It; ++It)
	{
		const int32 Ring = It->GetRingIndex();
		if (Ring > InnerRing)
		{
			InnerRing = Ring;
			Count = 0;
			Sum = FVector::ZeroVector;
		}
		if (Ring == InnerRing)
		{
			Sum += It->GetActorLocation();
			++Count;
		}
	}
	if (Count == 0) return false;
	OutCenter = Sum / Count;
	return true;
}

void ADDMatchGameMode::FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation)
{
	FRotator FacingRotation = StartRotation;
	FVector Center;
	if (HasAuthority() && bFaceArenaCenterOnSpawn && IsValid(NewPlayer)
		&& IsValid(NewPlayer->GetPawn()) && FindArenaCenter(Center))
	{
		FVector Direction = Center - NewPlayer->GetPawn()->GetActorLocation();
		Direction.Z = 0.f;
		if (!Direction.IsNearlyZero())
		{
			FacingRotation = FRotator(0.f, Direction.Rotation().Yaw, 0.f);
			NewPlayer->GetPawn()->SetActorRotation(FacingRotation);
		}
	}
	Super::FinishRestartPlayer(NewPlayer, FacingRotation);
}
