// 26/12/13 Copyright Jinho Song

// Base include
#include "Lobby/PlayerState/DDListenPlayerState.h"

// Lobby include
#include "Lobby/GameMode/DDListenGameMode.h"
#include "Lobby/GameState/DDListenGameState.h"
#include "Lobby/SubSystem/DDLobbyHandoffSubsystem.h"

// Game include
#include "Combat/CombatComponent.h"
#include "System/DDUnlockSubsystem.h"

// Engine include
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDListenPlayerState, Log, All);

namespace
{
UDDLobbyHandoffSubsystem* GetListenPlayerHandoff(const AActor* Actor)
{
	const UGameInstance* Instance = Actor ? Actor->GetGameInstance() : nullptr;
	return Instance ? Instance->GetSubsystem<UDDLobbyHandoffSubsystem>() : nullptr;
}
} // namespace

// Life Cycle Methods
//
// Replication
void ADDListenPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADDListenPlayerState, bLobbyReady);
	DOREPLIFETIME(ADDListenPlayerState, WeaponId);
	DOREPLIFETIME(ADDListenPlayerState, ArmorId);
	DOREPLIFETIME(ADDListenPlayerState, Team);
}
//
// BeginPlay
void ADDListenPlayerState::BeginPlay()
{
	Super::BeginPlay();

	// Server: start with the default equipment.
	if (HasAuthority() && WeaponId.IsNone())
	{
		if (const UDDLobbyHandoffSubsystem* Handoff = GetListenPlayerHandoff(this))
		{
			WeaponId = Handoff->GetDefaultWeaponId();
			ArmorId = Handoff->GetDefaultArmorId();
		}
	}
}

// Ready Methods
//
// Server Ready
void ADDListenPlayerState::ServerSetLobbyReady_Implementation(bool bNewReady)
{
	if (bLobbyReady == bNewReady)
	{
		return;
	}

	ADDListenGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<ADDListenGameMode>();
	if (!LobbyGameMode || LobbyGameMode->IsTraveling())
	{
		return;
	}

	SetLobbyReadyByServer(bNewReady);
	LobbyGameMode->HandleLobbyReadyChanged();
}
//
// Server Setter
void ADDListenPlayerState::SetLobbyReadyByServer(bool bNewReady)
{
	if (!HasAuthority() || bLobbyReady == bNewReady)
	{
		return;
	}
	bLobbyReady = bNewReady;
	ForceNetUpdate();

	// OnRep does not run on the server. Call it for the listen host's UI.
	OnRep_LobbyReady();
}

// Equipment Methods
//
// Client Request
void ADDListenPlayerState::RequestSelectEquipment(FName InWeaponId, FName InArmorId)
{
	const APlayerController* Player = GetPlayerController();
	if (!Player || !Player->IsLocalController())
	{
		return;
	}

	// Unlock progress is saved locally, so the owning client checks it first.
	if (!UDDUnlockSubsystem::CanSelectWeapon(Player, InWeaponId))
	{
		OnEquipmentRejected.Broadcast(EDDLobbyRejectReason::WeaponLocked);
		return;
	}
	ServerSelectEquipment(InWeaponId, InArmorId);
}
//
// Server Select
void ADDListenPlayerState::ServerSelectEquipment_Implementation(FName InWeaponId, FName InArmorId)
{
	// Equipment is fixed while ready.
	if (bLobbyReady)
	{
		ClientEquipmentRejected(EDDLobbyRejectReason::Ready);
		return;
	}

	// Only rows that exist in the DataTable and pass the combat validation.
	UDDLobbyHandoffSubsystem* Handoff = GetListenPlayerHandoff(this);
	if (!Handoff || !Handoff->IsValidWeaponId(InWeaponId) || !Handoff->IsValidArmorId(InArmorId))
	{
		UE_LOG(LogDDListenPlayerState, Warning, TEXT("Rejected equipment %s / %s"), *InWeaponId.ToString(), *InArmorId.ToString());
		ClientEquipmentRejected(EDDLobbyRejectReason::InvalidItem);
		return;
	}

	// Unknown unlock rule, or the listen host's own locked weapon.
	const APlayerController* Player = GetPlayerController();
	if (UDDUnlockSubsystem::GetRequiredWeaponMatches(InWeaponId) == INDEX_NONE ||
		(Player && Player->GetLocalPlayer() && !UDDUnlockSubsystem::CanSelectWeapon(Player, InWeaponId)))
	{
		ClientEquipmentRejected(EDDLobbyRejectReason::WeaponLocked);
		return;
	}

	if (InWeaponId == WeaponId && InArmorId == ArmorId)
	{
		return;
	}

	if (APawn* Pawn = GetPawn())
	{
		if (const UCombatComponent* Combat = Pawn->FindComponentByClass<UCombatComponent>())
		{
			if (Combat->GetAttackState().Phase != EAttackState::Idle)
			{
				ClientEquipmentRejected(EDDLobbyRejectReason::Attacking);
				return;
			}
		}

		if (!UDDLobbyHandoffSubsystem::ApplyEquipment(Pawn, InWeaponId, InArmorId))
		{
			ClientEquipmentRejected(EDDLobbyRejectReason::ApplyFailed);
			return;
		}
	}

	WeaponId = InWeaponId;
	ArmorId = InArmorId;
	Handoff->SaveLoadout(this, WeaponId, ArmorId);
	ForceNetUpdate();
	OnRep_Equipment();
}
//
// Apply To Pawn
void ADDListenPlayerState::ApplyEquipmentToPawn()
{
	if (HasAuthority())
	{
		UDDLobbyHandoffSubsystem::ApplyEquipment(GetPawn(), WeaponId, ArmorId);
	}
}
//
// Restore After Travel
void ADDListenPlayerState::RestoreSavedLoadout()
{
	const UDDLobbyHandoffSubsystem* Handoff = HasAuthority() ? GetListenPlayerHandoff(this) : nullptr;
	if (!Handoff)
	{
		return;
	}

	FDDLobbyLoadout Loadout;
	if (Handoff->FindLoadout(this, Loadout))
	{
		WeaponId = Loadout.WeaponId;
		ArmorId = Loadout.ArmorId;
	}
	else if (WeaponId.IsNone() || ArmorId.IsNone())
	{
		// The listen host can get here before BeginPlay.
		WeaponId = Handoff->GetDefaultWeaponId();
		ArmorId = Handoff->GetDefaultArmorId();
	}
	OnRep_Equipment();
}

// Team Methods
//
// Server Team Request
void ADDListenPlayerState::ServerRequestTeam_Implementation(ETeam NewTeam)
{
	ADDListenGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<ADDListenGameMode>();
	const EDDLobbyRejectReason Result = LobbyGameMode ? LobbyGameMode->RequestTeamChange(this, NewTeam) : EDDLobbyRejectReason::NotInLobby;
	if (Result != EDDLobbyRejectReason::None)
	{
		ClientRequestRejected(Result);
	}
}
//
// Server Match Type Request
void ADDListenPlayerState::ServerRequestMatchType_Implementation(EMatchType NewMatchType)
{
	ADDListenGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<ADDListenGameMode>();
	const EDDLobbyRejectReason Result = LobbyGameMode ? LobbyGameMode->RequestMatchType(this, NewMatchType) : EDDLobbyRejectReason::NotInLobby;
	if (Result != EDDLobbyRejectReason::None)
	{
		ClientRequestRejected(Result);
	}
}
//
// Server Setter
void ADDListenPlayerState::SetTeamByServer(ETeam NewTeam)
{
	if (!HasAuthority() || Team == NewTeam)
	{
		return;
	}
	Team = NewTeam;
	ForceNetUpdate();
	OnRep_Team();
}

// Client Methods
void ADDListenPlayerState::ClientEquipmentRejected_Implementation(EDDLobbyRejectReason Reason)
{
	OnEquipmentRejected.Broadcast(Reason);
}

void ADDListenPlayerState::ClientRequestRejected_Implementation(EDDLobbyRejectReason Reason)
{
	OnRequestRejected.Broadcast(Reason);
}

// RepNotify Methods
void ADDListenPlayerState::OnRep_LobbyReady()
{
	OnReadyChanged.Broadcast();
	NotifyLobbyChanged();
}

void ADDListenPlayerState::OnRep_Equipment()
{
	OnEquipmentChanged.Broadcast();
	NotifyLobbyChanged();
}

void ADDListenPlayerState::OnRep_Team()
{
	OnTeamChanged.Broadcast();
	NotifyLobbyChanged();
}

void ADDListenPlayerState::NotifyLobbyChanged() const
{
	if (ADDListenGameState* LobbyGameState = GetWorld() ? GetWorld()->GetGameState<ADDListenGameState>() : nullptr)
	{
		LobbyGameState->NotifyLobbyChanged();
	}
}
