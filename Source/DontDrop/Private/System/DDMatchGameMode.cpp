#include "System/DDMatchGameMode.h"
#include "DDOcclusionHUD.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Map/DDArenaManager.h"
#include "Map/DDArenaZone.h"
#include "System/DDGameState.h"
#include "System/DDGameInstance.h"
#include "Misc/PackageName.h"
#include "System/DDMatchTravelSubsystem.h"
#include "Combat/CombatComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"
#include "Character/DontDropPlayerController.h"
#include "LevelSequence.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDMatch, Log, All);

ADDMatchGameMode::ADDMatchGameMode()
{
	HUDClass = ADDOcclusionHUD::StaticClass();
	GameStateClass = ADDGameState::StaticClass();
	bUseSeamlessTravel = true;
	ArenaIntroSequence = TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/LevelSequence/LS_ArenaIntro.LS_ArenaIntro")));
}

TSubclassOf<APlayerController> ADDMatchGameMode::GetPlayerControllerClassToSpawnForSeamlessTravel(APlayerController* PreviousPlayerController)
{
    return PlayerControllerClass;
}

void ADDMatchGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// Seamless arrivals can be processed before BeginPlay.
	if (const auto* Travel = UGameInstance::GetSubsystem<UDDMatchTravelSubsystem>(GetGameInstance()))
	{
		ExpectedParticipantKeys = Travel->GetExpectedParticipants();
	}
}

void ADDMatchGameMode::BeginPlay()
{
	Super::BeginPlay();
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
	if (!HasAuthority() || MatchData.Phase != EMatchPhase::Lobby || !IsValid(InArena)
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
	TSet<FString> ArrivedKeys;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!IsValid(PC)) continue;
		APlayerState* PS = PC->GetPlayerState<APlayerState>();
		if (!IsValid(PS)) return false;
		if (PS->IsSpectator() || PS->IsOnlyASpectator()) continue;
		if (!IsExpectedParticipant(PS)) continue;
		// Do not silently omit a connected participant whose pawn is not ready.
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
		Result.ParticipantKey = UDDMatchTravelSubsystem::GetParticipantKey(PS);
        Result.PlayerId = PS->GetPlayerId();
		Result.PlayerName = PS->GetPlayerName();
		const int32 Index = PlayerResults.Add(Result);
		ParticipantIndices.Add(TWeakObjectPtr<APlayerState>(PS), Index);
		AliveParticipants.Add(Index);
	}
	if (bPlayIntro) BeginIntro();
	else BeginRound();
	return true;
}

void ADDMatchGameMode::BeginIntro()
{
	GetWorldTimerManager().ClearTimer(PIEStartTimer);
	++MatchData.RoundId;
	MatchData.Phase = EMatchPhase::Intro;
	const float Now = GetGameState<ADDGameState>()->GetServerWorldTimeSeconds();
	const float MapDuration = FMath::IsFinite(MapIntroDuration) ? FMath::Max(.1f, MapIntroDuration) : 5.f;
	const float PlayerDuration = FMath::IsFinite(PlayerIntroDuration) ? FMath::Max(.5f, PlayerIntroDuration) : 2.f;
	const float TransitionDuration = FMath::IsFinite(IntroTransitionDuration) ? FMath::Max(.1f, IntroTransitionDuration) : 3.f;
	MatchData.IntroTransitionStartServerTime = Now;
	MatchData.IntroStartServerTime = Now + TransitionDuration;
	MatchData.IntroMapEndServerTime = MatchData.IntroStartServerTime + MapDuration;
	MatchData.PhaseEndServerTime = MatchData.IntroMapEndServerTime + PlayerDuration;
	MatchData.IntroSequence = ArenaIntroSequence;
	int32 HighestRing = INDEX_NONE, Count = 0;
	FVector Center = FVector::ZeroVector;
	for (TActorIterator<ADDArenaZone> It(GetWorld()); It; ++It)
	{
		if (It->GetRingIndex() > HighestRing) { HighestRing = It->GetRingIndex(); Count = 0; Center = FVector::ZeroVector; }
		if (It->GetRingIndex() == HighestRing) { Center += It->GetActorLocation(); ++Count; }
	}
	MatchData.IntroCenter = Count ? Center / Count : FVector::ZeroVector;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		if (APlayerController* PC = It->Get()) SetPawnCombatActive(PC->GetPawn(), false);
	PublishMatchState();
	GetWorldTimerManager().SetTimer(IntroTimer, this, &ThisClass::FinishIntro, TransitionDuration + MapDuration + PlayerDuration, false);
}

void ADDMatchGameMode::FinishIntro()
{
	if (!HasAuthority() || MatchData.Phase != EMatchPhase::Intro) return;
	BeginRound();
	if (PlayerResults.Num() > 1) EvaluateSoloResult();
}

void ADDMatchGameMode::BeginRound()
{
	GetWorldTimerManager().ClearTimer(IntroTimer);
	GetWorldTimerManager().ClearTimer(PIEStartTimer);
	GetWorldTimerManager().ClearTimer(EliminationTimer);
	PendingEliminations.Reset();
	const int32 NextRoundId = MatchData.Phase == EMatchPhase::Intro ? MatchData.RoundId : MatchData.RoundId + 1;
	MatchData = FMatchStateData();
	MatchData.RoundId = NextRoundId;
	MatchData.Phase = EMatchPhase::Playing;
	MatchData.MatchType = EMatchType::Solo;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && IsParticipantAlive(PC->PlayerState)) SetPawnCombatActive(PC->GetPawn(), true);
	}

	// Spectators who travelled here arrived before this round had living targets.
	UpdateAllSpectators();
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
		PlayerResults[*Index].KillerPlayerId = INDEX_NONE;
	}
	if (PendingEliminations.Contains(*Index)) return false;

	PlayerResults[*Index].KillerPlayerId = Reason == EEliminationReason::Fall ? ResolveKillCredit(Target) : INDEX_NONE;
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
		PlayerResults[Index].bEliminated = true;
	}
	// Remove all eliminated pawns before selecting spectator targets or evaluating victory.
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
	FinishSoloRound(AliveParticipants.IsEmpty());
}

void ADDMatchGameMode::OnArenaShrinkCompleted(const ADDArenaManager* CompletedArena, int32 RoundId)
{
	if (!HasAuthority() || !IsRoundInProgress() || CompletedArena != Arena.Get() || RoundId != MatchData.RoundId
		|| GetWorldTimerManager().TimerExists(ShrinkDrawTimer)) return;

	constexpr float SecondsAfterShrink = 120.f;
	GetWorldTimerManager().SetTimer(ShrinkDrawTimer, this, &ThisClass::HandleShrinkDrawTimeout, SecondsAfterShrink, false);
}

void ADDMatchGameMode::HandleShrinkDrawTimeout()
{
	if (!IsRoundInProgress()) return;

	// Resolve falls already queued on this frame before declaring a draw.
	ProcessPendingEliminations();
	if (IsRoundInProgress()) FinishSoloRound(true);
}

void ADDMatchGameMode::FinishSoloRound(bool bDraw)
{
	FMatchResult Result;
	Result.bDraw = bDraw;
	for (const int32 Index : AliveParticipants)
	{
		PlayerResults[Index].Rank = 1;
		if (!bDraw) Result.WinnerPlayerId = PlayerResults[Index].PlayerId;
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
	MatchData.Result.bIsFinal = false;
    for (FPlayerMatchResult& Player : MatchData.Result.Players)
    {
        for (const FPlayerMatchResult& Victim : InResult.Players)
            if (Victim.KillerPlayerId == Player.PlayerId && Victim.PlayerId != Player.PlayerId) ++Player.Kills;
        Player.Points = (PlacementPoints.IsValidIndex(Player.Rank - 1) ? PlacementPoints[Player.Rank - 1] : 0) + Player.Kills * FMath::Max(0, PointsPerKill);
    }
    UDDMatchTravelSubsystem* Travel = GetGameInstance()->GetSubsystem<UDDMatchTravelSubsystem>();
    Travel->RecordRound(MatchData.Result);
    for (FPlayerMatchResult& Player : MatchData.Result.Players)
    {
        const FPlayerMatchResult* Total = Travel->GetStandings().FindByPredicate([&](const FPlayerMatchResult& Entry) { return Entry.ParticipantKey == Player.ParticipantKey; });
        if (Total) Player.TotalScore = Total->TotalScore;
    }
	MatchData.Phase = EMatchPhase::Result;
	const float Delay = FMath::IsFinite(ResultDisplayDuration) ? FMath::Max(.1f, ResultDisplayDuration) : 10.f;
	MatchData.PhaseEndServerTime = GetGameState<ADDGameState>()->GetServerWorldTimeSeconds() + Delay;
	GetWorldTimerManager().SetTimer(ReturnLobbyTimer, this, &ThisClass::ReturnToLobby, Delay, false);
	GetWorldTimerManager().ClearTimer(EliminationTimer);
	GetWorldTimerManager().ClearTimer(ShrinkDrawTimer);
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
	if (Exiting && MatchData.Phase == EMatchPhase::Intro)
	{
		if (const int32* Index = ParticipantIndices.Find(Exiting->GetPlayerState<APlayerState>()))
		{
			AliveParticipants.Remove(*Index);
			PlayerResults[*Index].bDisconnected = true;
			PlayerResults[*Index].bEliminated = true;
			PlayerResults[*Index].Rank = AliveParticipants.Num() + 1;
			PublishMatchState();
		}
	}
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
    if (NewPlayer && NewPlayer->PlayerState)
    {
        NewPlayer->PlayerState->SetIsOnlyASpectator(false);
        NewPlayer->PlayerState->SetIsSpectator(false);
        NewPlayer->ChangeState(NAME_Playing);
        NewPlayer->ClientGotoState(NAME_Playing);
        if (ADontDropPlayerController* PC = Cast<ADontDropPlayerController>(NewPlayer)) PC->SetMatchSpectateTarget(nullptr);
    }
    Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	if (NewPlayer) SetPawnCombatActive(NewPlayer->GetPawn(), false);
}

int32 ADDMatchGameMode::GetRoundId() const { return MatchData.RoundId; }
bool ADDMatchGameMode::IsRoundInProgress() const { return MatchData.Phase == EMatchPhase::Playing; }

void ADDMatchGameMode::PublishMatchState()
{
	if (const UDDMatchTravelSubsystem* Travel = GetGameInstance()->GetSubsystem<UDDMatchTravelSubsystem>())
    {
        MatchData.RoundNumber = Travel->GetRoundIndex() + 1;
        MatchData.TotalRounds = FMath::Max(1, Travel->GetRoundMaps().Num());
        MatchData.Standings = Travel->GetStandings();
    }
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
	GetWorldTimerManager().ClearTimer(IntroTimer);
	GetWorldTimerManager().ClearTimer(ReturnLobbyTimer);
	GetWorldTimerManager().ClearTimer(PIEStartTimer);
	GetWorldTimerManager().ClearTimer(EliminationTimer);
	GetWorldTimerManager().ClearTimer(ShrinkDrawTimer);
	Super::EndPlay(EndPlayReason);
}

// Team assignment and lobby travel will be integrated separately.
void ADDMatchGameMode::EvaluateTeamResult() {}
bool ADDMatchGameMode::RequestAdvanceResult()
{
    if (!HasAuthority() || bReturningToLobby) return false;
    if (MatchData.Phase == EMatchPhase::FinalResult) return RequestReturnToLobby();
    if (MatchData.Phase != EMatchPhase::Result) return false;
    UDDMatchTravelSubsystem* Travel = GetGameInstance()->GetSubsystem<UDDMatchTravelSubsystem>();
    TArray<FString> Connected;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        if (const APlayerController* PC = It->Get())
            if (IsExpectedParticipant(PC->PlayerState)) Connected.Add(UDDMatchTravelSubsystem::GetParticipantKey(PC->PlayerState));
    const int32 Next = Connected.Num() >= 2 ? Travel->GetRoundIndex() + 1 : Travel->GetRoundMaps().Num();
    if (!Travel->GetRoundMaps().IsValidIndex(Next))
    {
        GetWorldTimerManager().ClearTimer(ReturnLobbyTimer);
        MatchData.Phase = EMatchPhase::FinalResult;
        MatchData.Result.bIsFinal = true;
        Travel->FinalizeSeries();
        MatchData.Result.Players = Travel->GetStandings();
        MatchData.Result.WinnerPlayerId = INDEX_NONE;
        MatchData.Result.bDraw = Travel->GetStandings().Num() > 1 && Travel->GetStandings()[1].FinalRank == 1;
        if (!MatchData.Result.bDraw && !Travel->GetStandings().IsEmpty()) MatchData.Result.WinnerPlayerId = Travel->GetStandings()[0].PlayerId;
        if (Travel->GetMatchId().IsValid())
        {
            for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
            {
                ADontDropPlayerController* PC = Cast<ADontDropPlayerController>(It->Get());
                if (!PC || !IsExpectedParticipant(PC->PlayerState)) continue;

                const FString Key = UDDMatchTravelSubsystem::GetParticipantKey(PC->PlayerState);
                const FPlayerMatchResult* Player = MatchData.Result.Players.FindByPredicate([&Key](const FPlayerMatchResult& Entry)
                {
                    return Entry.ParticipantKey == Key;
                });
                if (Player)
                {
                    const bool bWon = !MatchData.Result.bDraw && Player->FinalRank == 1;
                    PC->ClientRecordUnlockResult(Travel->GetMatchId(), Player->Kills, bWon);
                }
            }
        }
        const float Delay = FMath::IsFinite(FinalResultDisplayDuration) ? FMath::Max(.1f, FinalResultDisplayDuration) : 10.f;
        MatchData.PhaseEndServerTime = GetGameState<ADDGameState>()->GetServerWorldTimeSeconds() + Delay;
        PublishMatchState();
        GetWorldTimerManager().SetTimer(ReturnLobbyTimer, this, &ThisClass::ReturnToLobby, Delay, false);
        return true;
    }
    FString Package;
    if (!FPackageName::SearchForPackageOnDisk(Travel->GetRoundMaps()[Next].ToString(), &Package)) return false;
    bReturningToLobby = true;
    Travel->SetRoundIndex(Next);
    if (!GetWorld()->ServerTravel(Package))
    {
        Travel->SetRoundIndex(Next - 1);
        bReturningToLobby = false;
        return false;
    }
    Travel->RetainConnectedParticipants(Connected);
    GetWorldTimerManager().ClearTimer(ReturnLobbyTimer);
    return true;
}

bool ADDMatchGameMode::RequestReturnToLobby()
{
	if (!HasAuthority() || MatchData.Phase != EMatchPhase::FinalResult || bReturningToLobby) return false;
	const UDDGameInstance* Instance = GetGameInstance<UDDGameInstance>();
	const FString Lobby = Instance ? Instance->LobbyLevelName.ToString() : TEXT("/Game/Level/L_Lobby");
	// Cooked builds cannot reliably discover packages by short name.
	// Preserve the short GameInstance name used by UI screen detection.
	FString Package = FPackageName::ObjectPathToPackageName(Lobby);
	if (!Package.IsEmpty() && Package != TEXT("None") && FPackageName::IsShortPackageName(Package))
	{
		Package = TEXT("/Game/Level/") + Package;
	}
	if (!FPackageName::IsValidLongPackageName(Package) || !FPackageName::DoesPackageExist(Package))
	{
		UE_LOG(LogDDMatch, Error, TEXT("Lobby return failed: map not found: %s"), *Lobby);
		return false;
	}
	bReturningToLobby = true;
	GetWorldTimerManager().ClearTimer(ReturnLobbyTimer);
	UE_LOG(LogDDMatch, Log, TEXT("Returning to lobby: %s (NetMode=%d)"), *Package, static_cast<int32>(GetNetMode()));
	const bool bAccepted = GetWorld()->ServerTravel(Package);
	if (!bAccepted)
	{
		bReturningToLobby = false;
		UE_LOG(LogDDMatch, Error, TEXT("Lobby ServerTravel rejected: %s"), *Package);
	}
	if (bAccepted) GetGameInstance()->GetSubsystem<UDDMatchTravelSubsystem>()->ClearPendingMatch();
	return bAccepted;
}

void ADDMatchGameMode::ReturnToLobby()
{
	RequestAdvanceResult();
}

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
	if (MatchData.Phase != EMatchPhase::Lobby || !IsValid(NewPlayer)) return;
	if (const APlayerController* PC = Cast<APlayerController>(NewPlayer))
	{
		if (!IsExpectedParticipant(PC->PlayerState) || PC->PlayerState->IsOnlyASpectator()) return;
	}
	Super::RestartPlayer(NewPlayer);
	if (NewPlayer)
	{
		if (UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>())
		{
			GameInstance->ApplySavedLoadout(NewPlayer->GetPawn());
		}
		SetPawnCombatActive(NewPlayer->GetPawn(), false);
	}
}
