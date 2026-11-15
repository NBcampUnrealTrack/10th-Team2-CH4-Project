// Copyright Epic Games, Inc. All Rights Reserved.


#include "DontDropPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "System/DDGameState.h"
#include "System/DDMatchGameMode.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "Combat/CombatComponent.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"
#include "System/DDLobbyGameMode.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"

void ADontDropPlayerController::DDInputState()
{
	LogInputState(true);
	if (!HasAuthority()) ServerLogInputState();
}

void ADontDropPlayerController::ServerLogInputState_Implementation()
{
	LogInputState(false);
}

void ADontDropPlayerController::LogInputState(bool bShowOnScreen)
{
	APawn* Controlled = GetPawn();
	const ACharacter* ControlledCharacter = Cast<ACharacter>(Controlled);
	const UCharacterMovementComponent* Movement = ControlledCharacter ? ControlledCharacter->GetCharacterMovement() : nullptr;
	const ULocalPlayer* Local = GetLocalPlayer();
	UGameViewportClient* Viewport = Local ? Local->ViewportClient : nullptr;
	const FString Details = FString::Printf(
		TEXT("[DDInputState] Side=%s Map=%s PC=%s State=%s Pawn=%s PawnController=%s Ack=%s LocalPawn=%d Role=%d MoveIgnored=%d LookIgnored=%d MatchLock=%d Mode=%d Speed=%.1f MoveActive=%d ViewportIgnored=%d SpectatorOnly=%d PawnInput=%s"),
		HasAuthority() ? TEXT("Server") : TEXT("Client"), *GetWorld()->GetName(), *GetClass()->GetName(), *GetStateName().ToString(),
		*GetNameSafe(Controlled), *GetNameSafe(Controlled ? Controlled->GetController() : nullptr), *GetNameSafe(AcknowledgedPawn),
		Controlled && Controlled->IsLocallyControlled(), Controlled ? int32(Controlled->GetLocalRole()) : -1,
		IsMoveInputIgnored(), IsLookInputIgnored(), bMatchInputLocked,
		Movement ? int32(Movement->MovementMode) : -1, Movement ? Movement->MaxWalkSpeed : -1.f,
		Movement && Movement->IsActive(), Viewport && Viewport->IgnoreInput(), PlayerState && PlayerState->IsOnlyASpectator(),
		*GetNameSafe(Controlled ? Controlled->InputComponent : nullptr));
	UE_LOG(LogTemp, Display, TEXT("%s"), *Details);
	if (bShowOnScreen && GEngine) GEngine->AddOnScreenDebugMessage(-1, 30.f, FColor::Yellow, Details);
	if (const UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Local))
	{
		for (const UInputMappingContext* Context : DefaultMappingContexts)
		{
			UE_LOG(LogTemp, Display, TEXT("[DDInputState] Mapping=%s Applied=%d"), *GetNameSafe(Context), Context && Input->HasMappingContext(Context));
		}
	}
}

void ADontDropPlayerController::ClientEnterLobby_Implementation()
{
	LobbyWorld = GetWorld();
	InitializedLobbyPawn.Reset();
	MatchSpectateTarget = nullptr;
	ReportedReadyPawn.Reset();
	ChangeState(NAME_Playing); 
	if (bMatchInputLocked)
	{
		SetIgnoreMoveInput(false);
		SetIgnoreLookInput(false);
		bMatchInputLocked = false;
	}
	bAutoManageActiveCameraTarget = true;
	bAwaitingLobbyPawnCamera = true;
	FinishLobbyPossession();
}

void ADontDropPlayerController::FinishLobbyPossession()
{
	APawn* LobbyPawn = GetPawn();
	if (!IsValid(LobbyPawn) || LobbyPawn->GetController() != this || InitializedLobbyPawn.Get() == LobbyPawn) return;
	ResetIgnoreInputFlags();
	bMatchInputLocked = false;
	ChangeState(NAME_Playing);
	bAutoManageActiveCameraTarget = true;
	SetViewTarget(LobbyPawn);
	bAwaitingLobbyPawnCamera = false;
	InitializedLobbyPawn = LobbyPawn;
}

void ADontDropPlayerController::AcknowledgePossession(APawn* P)
{
	Super::AcknowledgePossession(P);
	if (LobbyWorld.Get() == GetWorld()) FinishLobbyPossession();
}

void ADontDropPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADontDropPlayerController, MatchSpectateTarget);
}

void ADontDropPlayerController::SetMatchSpectateTarget(APawn* Target)
{
	if (!HasAuthority()) return;
	MatchSpectateTarget = Target;
	OnRep_MatchSpectateTarget();
	ForceNetUpdate();
}

void ADontDropPlayerController::OnRep_MatchSpectateTarget()
{
	if (IsValid(MatchSpectateTarget))
	{
		bAutoManageActiveCameraTarget = false;
		SetViewTarget(MatchSpectateTarget);
	}
}

void ADontDropPlayerController::BeginPlay()
{
	Super::BeginPlay();
	StartMatchPolling();
}

void ADontDropPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ThisClass::SpectateNextPlayer);

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}
		}
	}
}

void ADontDropPlayerController::PollArenaState()
{
	const AGameStateBase* WorldState = GetWorld()->GetGameState();
	if (LobbyWorld.Get() == GetWorld()
		|| (WorldState && WorldState->GetDefaultGameMode<ADDLobbyGameMode>()))
	{
		LobbyWorld = GetWorld();
		FinishLobbyPossession();
		return; // Never apply arena waiting/result input locks in the lobby.
	}
	// Wait for the replicated mode class before applying arena rules on remote clients.
	if (!WorldState || !WorldState->GetDefaultGameMode<ADDMatchGameMode>()) return;
	ADDGameState* State = GetWorld()->GetGameState<ADDGameState>();
	if (!State || !PlayerState) return;
	const FMatchStateData Data = State->GetMatchData();
	const FPlayerMatchResult* Me = Data.Players.FindByPredicate([this](const FPlayerMatchResult& P)
	{
		return P.PlayerId == PlayerState->GetPlayerId();
	});
	const bool bAlive = Data.Phase == EMatchPhase::Playing && Me && !Me->bEliminated;
	const bool bLockInput = !bAlive;
	if (bLockInput != bMatchInputLocked)
	{
		//SetIgnoreMoveInput(bLockInput);
		//SetIgnoreLookInput(bLockInput);
		bMatchInputLocked = bLockInput;
	}
	if (Data.Phase == EMatchPhase::Lobby && bAutomaticallyReportArenaReady) NotifyArenaReady();
	if (bAlive && GetPawn())
	{
		const bool bRestorePawnCamera = !bAutoManageActiveCameraTarget;
		bAutoManageActiveCameraTarget = true;
		if (bRestorePawnCamera) AutoManageActiveCameraTarget(GetPawn());
	}
	else if (Data.Phase != EMatchPhase::Lobby)
	{
		bAutoManageActiveCameraTarget = false;
		// Pawn destruction/state replication may arrive after the camera RPC.
		if (IsValid(MatchSpectateTarget) && GetViewTarget() != MatchSpectateTarget) OnRep_MatchSpectateTarget();
	}
}

void ADontDropPlayerController::StartMatchPolling()
{
	if (LobbyWorld.Get() != GetWorld()) InitializedLobbyPawn.Reset();
	bAwaitingLobbyPawnCamera = false;
	ReportedReadyPawn.Reset();
	if (bMatchInputLocked)
	{
		SetIgnoreMoveInput(false);
		SetIgnoreLookInput(false);
		bMatchInputLocked = false;
	}
	if (IsLocalController()) GetWorldTimerManager().SetTimer(MatchPollTimer, this, &ThisClass::PollArenaState, 0.2f, true);
}

void ADontDropPlayerController::PostSeamlessTravel()
{
	Super::PostSeamlessTravel();
	StartMatchPolling();
}

void ADontDropPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();
	StartMatchPolling();
}

void ADontDropPlayerController::NotifyArenaReady()
{
	if (!IsLocalController() || !PlayerState || !GetWorld()->GetGameState<ADDGameState>()) return;
	APawn* ReadyPawn = GetPawn();
	if (!IsValid(ReadyPawn) || !ReadyPawn->HasActorBegunPlay() || ReportedReadyPawn.Get() == ReadyPawn) return;
	if (const UCombatComponent* Combat = ReadyPawn->FindComponentByClass<UCombatComponent>())
	{
		if (!Combat->IsEquipmentReady()) return;
	}
	ReportedReadyPawn = ReadyPawn;
	ServerConfirmArenaReady(ReadyPawn);
}

void ADontDropPlayerController::ServerConfirmArenaReady_Implementation(APawn* ReadyPawn)
{
	if (ADDMatchGameMode* Mode = GetWorld()->GetAuthGameMode<ADDMatchGameMode>()) Mode->ReportPlayerReady(this, ReadyPawn);
}

void ADontDropPlayerController::SpectateNextPlayer()
{
	if (IsLocalController()) ServerSpectateNextPlayer();
}

void ADontDropPlayerController::ServerSpectateNextPlayer_Implementation()
{
	if (ADDMatchGameMode* Mode = GetWorld()->GetAuthGameMode<ADDMatchGameMode>())
	{
		if (Mode->IsRoundInProgress()) Mode->UpdateSpectatorView(this, true);
	}
}

void ADontDropPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(MatchPollTimer);
	Super::EndPlay(EndPlayReason);
}
