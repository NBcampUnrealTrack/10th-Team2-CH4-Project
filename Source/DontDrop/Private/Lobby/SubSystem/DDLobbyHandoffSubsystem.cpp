// 26/12/13 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDLobbyHandoffSubsystem.h"

// Settings include
#include "Lobby/Settings/DDLobbySettings.h"

// Match include
#include "System/DDMatchTravelSubsystem.h"

// Combat include
#include "Combat/ArmorComponent.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatEquipmentInterface.h"
#include "Combat/DDCombatTypes.h"

// Engine include
#include "Engine/DataTable.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDLobbyHandoff, Log, All);

// Equipment Data Methods
//
// Weapon Row
const FDDWeaponRow* UDDLobbyHandoffSubsystem::FindWeaponRow(FName WeaponId) const
{
	const UDataTable* Table = UDDLobbySettings::Get().WeaponTable.LoadSynchronous();
	if (WeaponId.IsNone() || !Table || Table->GetRowStruct() != FDDWeaponRow::StaticStruct())
	{
		return nullptr;
	}
	return Table->FindRow<FDDWeaponRow>(WeaponId, TEXT("DDLobbyHandoff"), false);
}
//
// Armor Row
const FDDArmorRow* UDDLobbyHandoffSubsystem::FindArmorRow(FName ArmorId) const
{
	const UDataTable* Table = UDDLobbySettings::Get().ArmorTable.LoadSynchronous();
	if (ArmorId.IsNone() || !Table || Table->GetRowStruct() != FDDArmorRow::StaticStruct())
	{
		return nullptr;
	}
	return Table->FindRow<FDDArmorRow>(ArmorId, TEXT("DDLobbyHandoff"), false);
}
//
// Weapon Validation
bool UDDLobbyHandoffSubsystem::IsValidWeaponId(FName WeaponId) const
{
	const FDDWeaponRow* Row = FindWeaponRow(WeaponId);
	return Row && UCombatComponent::ValidateWeapon(*Row);
}
//
// Armor Validation
bool UDDLobbyHandoffSubsystem::IsValidArmorId(FName ArmorId) const
{
	const FDDArmorRow* Row = FindArmorRow(ArmorId);
	return Row && UArmorComponent::ValidateArmor(*Row);
}
//
// Defaults
FName UDDLobbyHandoffSubsystem::GetDefaultWeaponId() const
{
	return UDDLobbySettings::Get().DefaultWeaponId;
}

FName UDDLobbyHandoffSubsystem::GetDefaultArmorId() const
{
	return UDDLobbySettings::Get().DefaultArmorId;
}

// Loadout Methods
//
// Save Loadout
void UDDLobbyHandoffSubsystem::SaveLoadout(const APlayerState* PlayerState, FName WeaponId, FName ArmorId)
{
	const FString Key = GetParticipantKey(PlayerState);
	if (Key.IsEmpty())
	{
		return;
	}

	FDDLobbyLoadout& Loadout = Loadouts.FindOrAdd(Key);
	Loadout.WeaponId = WeaponId;
	Loadout.ArmorId = ArmorId;
}
//
// Find Loadout
bool UDDLobbyHandoffSubsystem::FindLoadout(const APlayerState* PlayerState, FDDLobbyLoadout& OutLoadout) const
{
	const FDDLobbyLoadout* Found = Loadouts.Find(GetParticipantKey(PlayerState));
	if (!Found)
	{
		return false;
	}
	OutLoadout = *Found;
	return true;
}
//
// Apply Saved Loadout
bool UDDLobbyHandoffSubsystem::ApplySavedLoadout(APawn* Pawn) const
{
	if (!IsValid(Pawn) || !Pawn->HasAuthority())
	{
		return false;
	}

	FDDLobbyLoadout Loadout;
	if (!FindLoadout(Pawn->GetPlayerState(), Loadout))
	{
		Loadout.WeaponId = GetDefaultWeaponId();
		Loadout.ArmorId = GetDefaultArmorId();
	}
	return ApplyEquipment(Pawn, Loadout.WeaponId, Loadout.ArmorId);
}
//
// Apply Equipment
bool UDDLobbyHandoffSubsystem::ApplyEquipment(APawn* Pawn, FName WeaponId, FName ArmorId)
{
	if (!IsValid(Pawn) || !Pawn->HasAuthority())
	{
		return false;
	}

	if (!Pawn->Implements<UCombatEquipmentInterface>())
	{
		UE_LOG(LogDDLobbyHandoff, Warning, TEXT("%s has no combat equipment interface."), *GetNameSafe(Pawn));
		return false;
	}

	// Components are not ready before BeginPlay. Retry on the next tick.
	if (!Pawn->HasActorBegunPlay())
	{
		TWeakObjectPtr<APawn> WeakPawn(Pawn);
		Pawn->GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateLambda([WeakPawn, WeaponId, ArmorId]()
		{
			if (APawn* ValidPawn = WeakPawn.Get())
			{
				ApplyEquipment(ValidPawn, WeaponId, ArmorId);
			}
		}));
		return true;
	}

	const bool bApplied = ICombatEquipmentInterface::Execute_InitializeCombatEquipment(Pawn, WeaponId, ArmorId);
	UE_LOG(LogDDLobbyHandoff, Log, TEXT("Equip %s: %s Weapon=%s Armor=%s"), bApplied ? TEXT("succeeded") : TEXT("failed"),
		*GetNameSafe(Pawn), *WeaponId.ToString(), *ArmorId.ToString());
	return bApplied;
}

// Team Methods
//
// Save Team
void UDDLobbyHandoffSubsystem::SaveTeam(const APlayerState* PlayerState, ETeam Team)
{
	const FString Key = GetParticipantKey(PlayerState);
	if (Key.IsEmpty())
	{
		return;
	}

	if (Team == ETeam::None)
	{
		Teams.Remove(Key);
		return;
	}
	Teams.Add(Key, Team);
}
//
// Find Team
ETeam UDDLobbyHandoffSubsystem::FindTeam(const APlayerState* PlayerState) const
{
	const ETeam* Found = Teams.Find(GetParticipantKey(PlayerState));
	return Found ? *Found : ETeam::None;
}
//
// Match Team Id
int32 UDDLobbyHandoffSubsystem::GetMatchTeamId(const APlayerState* PlayerState) const
{
	return MatchType == EMatchType::Team ? DDLobbyTeam::ToMatchTeamId(FindTeam(PlayerState)) : INDEX_NONE;
}

// Participant Key
FString UDDLobbyHandoffSubsystem::GetParticipantKey(const APlayerState* PlayerState)
{
	return PlayerState ? UDDMatchTravelSubsystem::GetParticipantKey(PlayerState) : FString();
}
