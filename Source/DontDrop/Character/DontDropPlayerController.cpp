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
#include "Combat/ArmorComponent.h"
#include "Combat/CombatEquipmentInterface.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"
#include "System/DDLobbyGameMode.h"
#include "System/DDMatchIntroComponent.h"
#include "System/DDUnlockSubsystem.h"
#include "UI/DDUISubsystem.h"

ADontDropPlayerController::ADontDropPlayerController()
{
	MatchIntro = CreateDefaultSubobject<UDDMatchIntroComponent>(TEXT("MatchIntro"));
}

void ADontDropPlayerController::ClientRecordUnlockResult_Implementation(const FGuid& MatchId, int32 Kills, bool bWon)
{
    if (UDDUnlockSubsystem* Unlocks = ULocalPlayer::GetSubsystem<UDDUnlockSubsystem>(GetLocalPlayer()))
    {
        Unlocks->RecordMatchResult(MatchId, Kills, bWon);
    }
}

void ADontDropPlayerController::ClientEnterLobby_Implementation()
{
	MatchIntro->StopIntro(false);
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
    DOREPLIFETIME(ADontDropPlayerController, SelectedLobbyWeaponID);
    DOREPLIFETIME(ADontDropPlayerController, SelectedLobbyArmorID);
}

void ADontDropPlayerController::InitializeEquipment(FName WeaponID, FName ArmorID)
{
    if (IsLocalController() && !UDDUnlockSubsystem::CanSelectWeapon(this, WeaponID))
    {
        OnInitializeEquipmentResult.Broadcast(WeaponID, ArmorID, EDDLobbyWeaponResult::WeaponLocked);
        return;
    }
    if (IsLocalController() || HasAuthority()) ServerInitializeEquipment(WeaponID, ArmorID);
}

void ADontDropPlayerController::ServerInitializeEquipment_Implementation(FName WeaponID, FName ArmorID)
{
    ADDLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<ADDLobbyGameMode>();
    const EDDLobbyWeaponResult Result = Lobby
        ? Lobby->TryInitializeEquipment(this, WeaponID, ArmorID) : EDDLobbyWeaponResult::NotInLobby;
    ClientInitializeEquipmentResult(WeaponID, ArmorID, Result);
}

void ADontDropPlayerController::ClientInitializeEquipmentResult_Implementation(FName WeaponID, FName ArmorID, EDDLobbyWeaponResult Result)
{
    if (Result == EDDLobbyWeaponResult::Success)
    {
        SelectedLobbyWeaponID = WeaponID;
        SelectedLobbyArmorID = ArmorID;
    }
    OnInitializeEquipmentResult.Broadcast(WeaponID, ArmorID, Result);
}

void ADontDropPlayerController::RequestLobbyWeaponSelection(FName NewWeaponID)
{
    if (IsLocalController() && !UDDUnlockSubsystem::CanSelectWeapon(this, NewWeaponID))
    {
        OnLobbyWeaponSelectionResult.Broadcast(NewWeaponID, EDDLobbyWeaponResult::WeaponLocked);
        return;
    }
    if (IsLocalController() || HasAuthority()) ServerSelectLobbyWeapon(NewWeaponID);
}

void ADontDropPlayerController::ServerSelectLobbyWeapon_Implementation(FName NewWeaponID)
{
    ADDLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<ADDLobbyGameMode>();
    const EDDLobbyWeaponResult Result = Lobby
        ? Lobby->TryApplyLobbyWeaponSelection(this, NewWeaponID) : EDDLobbyWeaponResult::NotInLobby;
    ClientLobbyWeaponSelectionResult(NewWeaponID, Result);
}

void ADontDropPlayerController::ClientLobbyWeaponSelectionResult_Implementation(FName RequestedWeaponID, EDDLobbyWeaponResult Result)
{
    // Give the UI the confirmed value immediately, independent of replication ordering.
    if (Result == EDDLobbyWeaponResult::Success) SelectedLobbyWeaponID = RequestedWeaponID;
    OnLobbyWeaponSelectionResult.Broadcast(RequestedWeaponID, Result);
}

void ADontDropPlayerController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    // Component BeginPlay may still initialize default equipment during possession.
    GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ApplySelectedLobbyWeaponToPawn);
}

void ADontDropPlayerController::ApplySelectedLobbyWeaponToPawn()
{
    if (!HasAuthority() || SelectedLobbyWeaponID.IsNone() || !GetPawn()) return;
    if (UCombatComponent* Combat = GetPawn()->FindComponentByClass<UCombatComponent>())
    {
        if (!SelectedLobbyArmorID.IsNone())
        {
            UArmorComponent* Armor = GetPawn()->FindComponentByClass<UArmorComponent>();
            if (Combat->WeaponID != SelectedLobbyWeaponID || !Armor || Armor->ArmorID != SelectedLobbyArmorID)
            {
                if (!GetPawn()->GetClass()->ImplementsInterface(UCombatEquipmentInterface::StaticClass())
                    || !ICombatEquipmentInterface::Execute_InitializeCombatEquipment(GetPawn(), SelectedLobbyWeaponID, SelectedLobbyArmorID))
                    UE_LOG(LogTemp, Warning, TEXT("Could not apply lobby equipment %s / %s"), *SelectedLobbyWeaponID.ToString(), *SelectedLobbyArmorID.ToString());
            }
            return;
        }
        if (Combat->WeaponID != SelectedLobbyWeaponID && !Combat->InitializeWeapon(SelectedLobbyWeaponID))
            UE_LOG(LogTemp, Warning, TEXT("Could not apply lobby weapon %s to %s"), *SelectedLobbyWeaponID.ToString(), *GetNameSafe(GetPawn()));
    }
}

void ADontDropPlayerController::SeamlessTravelTo(APlayerController* NewPC)
{
    Super::SeamlessTravelTo(NewPC);
    if (ADontDropPlayerController* Target = Cast<ADontDropPlayerController>(NewPC))
    {
        Target->SelectedLobbyWeaponID = SelectedLobbyWeaponID;
        Target->SelectedLobbyArmorID = SelectedLobbyArmorID;
        Target->ForceNetUpdate();
    }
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
	if (MatchIntro->IsIntroActive()) return;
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
		MatchIntro->StopIntro(false);
		FinishLobbyPossession();
		return; // Never apply arena waiting/result input locks in the lobby.
	}
	// Wait for the replicated mode class before applying arena rules on remote clients.
	if (!WorldState || !WorldState->GetDefaultGameMode<ADDMatchGameMode>()) return;
	ADDGameState* State = GetWorld()->GetGameState<ADDGameState>();
	if (!State || !PlayerState) return;
	const FMatchStateData Data = State->GetMatchData();
	if (Data.Phase == EMatchPhase::Lobby && bAutomaticallyReportArenaReady) NotifyArenaReady();
	MatchIntro->UpdateIntro(Data, State->GetServerWorldTimeSeconds());
	if (MatchIntro->IsIntroActive()) return;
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
	MatchIntro->StopIntro(false);
	if (LobbyWorld.Get() != GetWorld()) InitializedLobbyPawn.Reset();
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
    if (HasAuthority()) GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ApplySelectedLobbyWeaponToPawn);
}

void ADontDropPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();
	StartMatchPolling();
}

void ADontDropPlayerController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	// The playing-phase snapshot can arrive before our own player identity.
	if (PlayerState && GetWorld()->GetGameState<ADDGameState>())
	{
		if (UDDUISubsystem* UI = ULocalPlayer::GetSubsystem<UDDUISubsystem>(GetLocalPlayer()))
			UI->RefreshScreen();
	}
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
	MatchIntro->StopIntro(false);
	GetWorldTimerManager().ClearTimer(MatchPollTimer);
	Super::EndPlay(EndPlayReason);
}
