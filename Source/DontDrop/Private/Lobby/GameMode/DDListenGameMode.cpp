// 26/12/13 Copyright Jinho Song

// Base include
#include "Lobby/GameMode/DDListenGameMode.h"

// Lobby include
#include "Lobby/GameState/DDListenGameState.h"
#include "Lobby/PlayerState/DDListenPlayerState.h"
#include "Lobby/Settings/DDLobbySettings.h"
#include "Lobby/SubSystem/DDLobbyHandoffSubsystem.h"

// Game include
#include "Character/DontDropPlayerController.h"
#include "System/DDMatchTravelSubsystem.h"
#include "System/DDSessionKeys.h"

// Engine include
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

// Online include
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystemUtils.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDListenGameMode, Log, All);

ADDListenGameMode::ADDListenGameMode()
{
	bUseSeamlessTravel = true;
	PlayerControllerClass = ADontDropPlayerController::StaticClass();
	GameStateClass = ADDListenGameState::StaticClass();
	PlayerStateClass = ADDListenPlayerState::StaticClass();

	static ConstructorHelpers::FClassFinder<APawn> Character(TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter"));
	if (Character.Succeeded())
	{
		LobbyPawnClass = Character.Class;
	}
}

// GameMode Methods
//
// Init GameState: capacity from the session, match type kept from the last match.
void ADDListenGameMode::InitGameState()
{
	Super::InitGameState();

	ADDListenGameState* LobbyGameState = GetListenGameState();
	if (!LobbyGameState)
	{
		UE_LOG(LogDDListenGameMode, Error, TEXT("GameStateClass must be ADDListenGameState."));
		return;
	}

	int32 MaxPlayers = UDDLobbySettings::Get().MaxPlayers;
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld());
	if (const FOnlineSessionSettings* Settings = Sessions.IsValid() ? Sessions->GetSessionSettings(NAME_GameSession) : nullptr)
	{
		MaxPlayers = Settings->NumPublicConnections;
	}
	LobbyGameState->SetMaxPlayer(FMath::Clamp(MaxPlayers, 2, 6));

	if (const UDDLobbyHandoffSubsystem* Handoff = GetGameInstance()->GetSubsystem<UDDLobbyHandoffSubsystem>())
	{
		LobbyGameState->SetMatchType(Handoff->GetMatchType());
	}
}
//
// PreLogin: refuse when full or already travelling. The lock is checked by UDDLockLobbySubsystem.
void ADDListenGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty())
	{
		return;
	}

	if (bIsTraveling)
	{
		ErrorMessage = DDLobbyError::MatchStarted;
		return;
	}

	const ADDListenGameState* LobbyGameState = GetListenGameState();
	if (LobbyGameState && LobbyGameState->PlayerArray.Num() >= LobbyGameState->GetLobbyData().MaxPlayer)
	{
		ErrorMessage = DDLobbyError::Full;
	}
}
//
// PostLogin
void ADDListenGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	UpdateSessionPlayerCount(GameState ? GameState->PlayerArray.Num() : 1);
}
//
// Logout
void ADDListenGameMode::Logout(AController* Exiting)
{
	if (!GetWorld() || GetWorld()->bIsTearingDown || (Exiting && Exiting->IsLocalController()))
	{
		Super::Logout(Exiting);
		return;
	}

	// The leaving player is still in PlayerArray here.
	const int32 Remaining = GameState ? GameState->PlayerArray.Num() - 1 : 1;
	UpdateSessionPlayerCount(FMath::Max(1, Remaining));

	Super::Logout(Exiting);

	// Re-check once the PlayerState has left PlayerArray. Teams are not reshuffled (F-04: re-validate only).
	GetWorldTimerManager().SetTimerForNextTick(this, &ADDListenGameMode::HandleLobbyReadyChanged);
}
//
// Starting New Player (first join and return from a match)
void ADDListenGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (!IsValid(NewPlayer) || !NewPlayer->PlayerState)
	{
		return;
	}

	// Eliminated players come back as spectators from the match.
	NewPlayer->PlayerState->SetIsOnlyASpectator(false);
	NewPlayer->PlayerState->SetIsSpectator(false);
	NewPlayer->PlayerState->ForceNetUpdate();
	NewPlayer->ChangeState(NAME_Playing);

	// The local controller on a listen server is the host.
	ADDListenGameState* LobbyGameState = GetListenGameState();
	if (LobbyGameState && NewPlayer->IsLocalController())
	{
		LobbyGameState->SetHostPlayerState(NewPlayer->PlayerState);
	}

	Super::HandleStartingNewPlayer_Implementation(NewPlayer);

	if (ADDListenPlayerState* LobbyPlayer = NewPlayer->GetPlayerState<ADDListenPlayerState>())
	{
		LobbyPlayer->RestoreSavedLoadout();
		LobbyPlayer->ApplyEquipmentToPawn();

		// Team mode: keep the previous team when it still fits, otherwise join the smaller team.
		const bool bTeamMode = LobbyGameState && LobbyGameState->GetMatchType() == EMatchType::Team;
		LobbyPlayer->SetTeamByServer(bTeamMode ? PickTeamFor(LobbyPlayer) : ETeam::None);
	}

	if (ADontDropPlayerController* Player = Cast<ADontDropPlayerController>(NewPlayer))
	{
		Player->SetMatchSpectateTarget(nullptr);
		Player->ClientEnterLobby();
	}
	else
	{
		NewPlayer->ClientGotoState(NAME_Playing);
	}

	HandleLobbyReadyChanged();
}
//
// Returning players get the lobby controller, not the replay spectator class.
TSubclassOf<APlayerController> ADDListenGameMode::GetPlayerControllerClassToSpawnForSeamlessTravel(APlayerController* PreviousPlayerController)
{
	return PlayerControllerClass;
}
//
// Lobby character
UClass* ADDListenGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	return LobbyPawnClass ? LobbyPawnClass.Get() : Super::GetDefaultPawnClassForController_Implementation(InController);
}

// Lobby Methods
//
// Start Game
bool ADDListenGameMode::StartGame()
{
	if (bIsTraveling || !HasAuthority())
	{
		return false;
	}

	ADDListenGameState* LobbyGameState = GetListenGameState();
	UGameInstance* Instance = GetGameInstance();
	UDDMatchTravelSubsystem* Travel = Instance ? Instance->GetSubsystem<UDDMatchTravelSubsystem>() : nullptr;
	UDDLobbyHandoffSubsystem* Handoff = Instance ? Instance->GetSubsystem<UDDLobbyHandoffSubsystem>() : nullptr;
	if (!LobbyGameState || !Travel || !Handoff)
	{
		return false;
	}

	// Hand the lobby result to the match: type, team and equipment per participant.
	Handoff->SetMatchType(LobbyGameState->GetMatchType());
	Handoff->ClearTeams();
	TArray<APlayerState*> Participants;
	for (ADDListenPlayerState* Player : LobbyGameState->GetLobbyPlayers())
	{
		Participants.Add(Player);
		Handoff->SaveTeam(Player, Player->GetTeam());
		Handoff->SaveLoadout(Player, Player->GetWeaponId(), Player->GetArmorId());
	}

	if (!Travel->PrepareMatchFromLobby(Participants))
	{
		UE_LOG(LogDDListenGameMode, Warning, TEXT("PrepareMatchFromLobby failed (players %d)."), Participants.Num());
		return false;
	}

	bIsTraveling = true;
	const FString TravelURL = FString::Printf(TEXT("%s?listen"), *Travel->GetRoundMaps()[0].ToString());
	UE_LOG(LogDDListenGameMode, Display, TEXT("ServerTravel %s (%s, %d players)"), *TravelURL,
		*UEnum::GetDisplayValueAsText(LobbyGameState->GetMatchType()).ToString(), Participants.Num());
	if (!GetWorld()->ServerTravel(TravelURL))
	{
		bIsTraveling = false;
		Travel->ClearPendingMatch();
		UE_LOG(LogDDListenGameMode, Error, TEXT("ServerTravel rejected: %s"), *TravelURL);
		return false;
	}
	return true;
}
//
// Start Condition
void ADDListenGameMode::HandleLobbyReadyChanged()
{
	if (bIsTraveling)
	{
		return;
	}

	const EDDLobbyStartBlock Block = EvaluateStartBlock();
	if (ADDListenGameState* LobbyGameState = GetListenGameState())
	{
		LobbyGameState->SetStartBlock(Block);
	}

	if (Block == EDDLobbyStartBlock::None)
	{
		StartCountdown();
	}
	else
	{
		CancelCountdown();
	}
}
//
// Match Type Request
EDDLobbyRejectReason ADDListenGameMode::RequestMatchType(ADDListenPlayerState* Requester, EMatchType NewMatchType)
{
	ADDListenGameState* LobbyGameState = GetListenGameState();
	if (bIsTraveling || !LobbyGameState)
	{
		return EDDLobbyRejectReason::NotInLobby;
	}
	if (!LobbyGameState->IsHost(Requester))
	{
		return EDDLobbyRejectReason::NotHost;
	}
	if (LobbyGameState->GetMatchType() == NewMatchType)
	{
		return EDDLobbyRejectReason::None;
	}

	LobbyGameState->SetMatchType(NewMatchType);
	if (NewMatchType == EMatchType::Team)
	{
		DealTeams();
	}
	else
	{
		for (ADDListenPlayerState* Player : LobbyGameState->GetLobbyPlayers())
		{
			Player->SetTeamByServer(ETeam::None);
		}
	}

	// Players readied under the old rules confirm again.
	ClearAllReady();
	HandleLobbyReadyChanged();
	return EDDLobbyRejectReason::None;
}
//
// Team Request
EDDLobbyRejectReason ADDListenGameMode::RequestTeamChange(ADDListenPlayerState* Requester, ETeam NewTeam)
{
	const ADDListenGameState* LobbyGameState = GetListenGameState();
	if (bIsTraveling || !LobbyGameState || !IsValid(Requester))
	{
		return EDDLobbyRejectReason::NotInLobby;
	}
	if (LobbyGameState->GetMatchType() != EMatchType::Team)
	{
		return EDDLobbyRejectReason::NotTeamMode;
	}
	if (NewTeam != ETeam::Red && NewTeam != ETeam::Blue)
	{
		return EDDLobbyRejectReason::InvalidTeam;
	}
	if (Requester->IsLobbyReady())
	{
		return EDDLobbyRejectReason::Ready;
	}
	if (Requester->GetTeam() == NewTeam)
	{
		return EDDLobbyRejectReason::None;
	}
	if (LobbyGameState->CountTeam(NewTeam) >= GetTeamCapacity())
	{
		return EDDLobbyRejectReason::TeamFull;
	}

	Requester->SetTeamByServer(NewTeam);
	HandleLobbyReadyChanged();
	return EDDLobbyRejectReason::None;
}

// Helpers
ADDListenGameState* ADDListenGameMode::GetListenGameState() const
{
	return GetGameState<ADDListenGameState>();
}

// Rules
//
// Start Block
EDDLobbyStartBlock ADDListenGameMode::EvaluateStartBlock() const
{
	const ADDListenGameState* LobbyGameState = GetListenGameState();
	if (bIsTraveling)
	{
		return EDDLobbyStartBlock::Traveling;
	}
	if (!LobbyGameState)
	{
		return EDDLobbyStartBlock::NotEnoughPlayers;
	}

	const TArray<ADDListenPlayerState*> Players = LobbyGameState->GetLobbyPlayers();
	if (Players.Num() < FMath::Max(2, UDDLobbySettings::Get().MinPlayersToStart))
	{
		return EDDLobbyStartBlock::NotEnoughPlayers;
	}
	if (!LobbyGameState->IsAllReady())
	{
		return EDDLobbyStartBlock::NotAllReady;
	}
	if (LobbyGameState->GetMatchType() != EMatchType::Team)
	{
		return EDDLobbyStartBlock::None;
	}

	// Team rules (F-01): every player assigned, both teams present, balanced.
	const int32 Red = LobbyGameState->CountTeam(ETeam::Red);
	const int32 Blue = LobbyGameState->CountTeam(ETeam::Blue);
	if (Red + Blue != Players.Num())
	{
		return EDDLobbyStartBlock::TeamUnassigned;
	}
	if (Red == 0 || Blue == 0)
	{
		return EDDLobbyStartBlock::TeamEmpty;
	}
	const int32 AllowedGap = UDDLobbySettings::Get().bRequireEvenTeams ? 0 : 1;
	if (FMath::Abs(Red - Blue) > AllowedGap)
	{
		return EDDLobbyStartBlock::TeamUnbalanced;
	}
	return EDDLobbyStartBlock::None;
}
//
// Team Capacity: half the lobby, rounded up (6 -> 3, 5 -> 3).
int32 ADDListenGameMode::GetTeamCapacity() const
{
	const ADDListenGameState* LobbyGameState = GetListenGameState();
	const int32 MaxPlayers = LobbyGameState ? LobbyGameState->GetLobbyData().MaxPlayer : UDDLobbySettings::Get().MaxPlayers;
	return (MaxPlayers + 1) / 2;
}

// Teams
//
// Deal Teams: alternate in join order (Red, Blue, Red, ...).
void ADDListenGameMode::DealTeams()
{
	const ADDListenGameState* LobbyGameState = GetListenGameState();
	if (!LobbyGameState)
	{
		return;
	}

	int32 Index = 0;
	for (ADDListenPlayerState* Player : LobbyGameState->GetLobbyPlayers())
	{
		Player->SetTeamByServer(Index++ % 2 == 0 ? ETeam::Red : ETeam::Blue);
	}
}
//
// Pick Team: saved team if it has room, otherwise the smaller team (Red on a tie).
ETeam ADDListenGameMode::PickTeamFor(const ADDListenPlayerState* Player) const
{
	const ADDListenGameState* LobbyGameState = GetListenGameState();
	if (!LobbyGameState || !Player)
	{
		return ETeam::None;
	}

	// The player itself may already count towards a team; ignore that.
	auto CountOthers = [LobbyGameState, Player](ETeam Team)
	{
		return LobbyGameState->CountTeam(Team) - (Player->GetTeam() == Team ? 1 : 0);
	};

	const UDDLobbyHandoffSubsystem* Handoff = GetGameInstance()->GetSubsystem<UDDLobbyHandoffSubsystem>();
	const ETeam Saved = Handoff ? Handoff->FindTeam(Player) : ETeam::None;
	if (Saved != ETeam::None && CountOthers(Saved) < GetTeamCapacity())
	{
		return Saved;
	}
	return CountOthers(ETeam::Red) <= CountOthers(ETeam::Blue) ? ETeam::Red : ETeam::Blue;
}
//
// Clear Ready
void ADDListenGameMode::ClearAllReady()
{
	if (const ADDListenGameState* LobbyGameState = GetListenGameState())
	{
		for (ADDListenPlayerState* Player : LobbyGameState->GetLobbyPlayers())
		{
			Player->SetLobbyReadyByServer(false);
		}
	}
}

// Countdown
void ADDListenGameMode::StartCountdown()
{
	if (GetWorldTimerManager().IsTimerActive(StartCountdownTimerHandle))
	{
		return;
	}

	const float Seconds = UDDLobbySettings::Get().StartCountdownSeconds;
	if (ADDListenGameState* LobbyGameState = GetListenGameState())
	{
		LobbyGameState->SetStartCountdownEndTime(LobbyGameState->GetServerWorldTimeSeconds() + Seconds);
	}
	GetWorldTimerManager().SetTimer(StartCountdownTimerHandle, this, &ADDListenGameMode::HandleCountdownFinished,
		FMath::Max(Seconds, KINDA_SMALL_NUMBER), false);
	UE_LOG(LogDDListenGameMode, Log, TEXT("Start countdown %.1f s"), Seconds);
}

void ADDListenGameMode::CancelCountdown()
{
	if (!GetWorldTimerManager().IsTimerActive(StartCountdownTimerHandle))
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(StartCountdownTimerHandle);
	if (ADDListenGameState* LobbyGameState = GetListenGameState())
	{
		LobbyGameState->SetStartCountdownEndTime(-1.f);
	}
	UE_LOG(LogDDListenGameMode, Log, TEXT("Start countdown cancelled"));
}

void ADDListenGameMode::HandleCountdownFinished()
{
	if (StartGame())
	{
		return;
	}

	UE_LOG(LogDDListenGameMode, Warning, TEXT("StartGame failed after the countdown."));
	if (ADDListenGameState* LobbyGameState = GetListenGameState())
	{
		LobbyGameState->SetStartCountdownEndTime(-1.f);
	}
}

// Session
//
// Steam search results do not refresh the player count, so the lobby advertises it.
void ADDListenGameMode::UpdateSessionPlayerCount(int32 PlayerCount)
{
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld());
	FOnlineSessionSettings* Settings = Sessions.IsValid() ? Sessions->GetSessionSettings(NAME_GameSession) : nullptr;
	if (!Settings)
	{
		return;
	}

	Settings->Set(DDSessionKeys::PlayerCount, PlayerCount, EOnlineDataAdvertisementType::ViaOnlineService);
	Sessions->UpdateSession(NAME_GameSession, *Settings, true);
}
