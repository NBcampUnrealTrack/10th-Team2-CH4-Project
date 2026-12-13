// 26/12/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// Type include
#include "Lobby/Structs/DDLobbyStruct.h"

// UHT include
#include "DDLobbyHandoffSubsystem.generated.h"

class APawn;
class APlayerState;
struct FDDWeaponRow;
struct FDDArmorRow;

// Server-side store that survives level travel: equipment and team per participant, plus the match type.
// Keys use UDDMatchTravelSubsystem::GetParticipantKey, so the match finds the same entries.
// Replaces UDDGameInstance's loadout storage (SaveLoadout/FindLoadout/ApplySavedLoadout/ApplyEquipment).
UCLASS()
class DONTDROP_API UDDLobbyHandoffSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methods
public:
	// Equipment Data Methods
	//
	// DataTable rows from UDDLobbySettings. nullptr when missing.
	const FDDWeaponRow* FindWeaponRow(FName WeaponId) const;
	const FDDArmorRow* FindArmorRow(FName ArmorId) const;
	//
	// Row exists and passes the combat validation.
	bool IsValidWeaponId(FName WeaponId) const;
	bool IsValidArmorId(FName ArmorId) const;
	//
	// Default equipment from UDDLobbySettings
	FName GetDefaultWeaponId() const;
	FName GetDefaultArmorId() const;

	// Loadout Methods (server)
	//
	// Save / find the participant's equipment
	void SaveLoadout(const APlayerState* PlayerState, FName WeaponId, FName ArmorId);
	bool FindLoadout(const APlayerState* PlayerState, FDDLobbyLoadout& OutLoadout) const;
	//
	// Match level: equip the saved loadout (default equipment if none)
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Lobby|Handoff")
	bool ApplySavedLoadout(APawn* Pawn) const;
	//
	// Equip through ICombatEquipmentInterface. Defers one tick before BeginPlay.
	static bool ApplyEquipment(APawn* Pawn, FName WeaponId, FName ArmorId);

	// Team Methods (server)
	//
	// Save / find the participant's team. ETeam::None when unknown.
	void SaveTeam(const APlayerState* PlayerState, ETeam Team);
	ETeam FindTeam(const APlayerState* PlayerState) const;
	//
	// Match level: team id for FPlayerMatchResult::TeamId (0 Red, 1 Blue, INDEX_NONE solo/unknown)
	UFUNCTION(BlueprintPure, Category = "Lobby|Handoff")
	int32 GetMatchTeamId(const APlayerState* PlayerState) const;
	//
	// Forget every team, e.g. before saving a new match.
	void ClearTeams() { Teams.Reset(); }
	//
	// New lobby: back to solo with no teams. Loadouts are kept (the last pick stays selected).
	void ResetMatchSetup()
	{
		Teams.Reset();
		MatchType = EMatchType::Solo;
	}

	// Match Type Methods
	UFUNCTION(BlueprintPure, Category = "Lobby|Handoff")
	EMatchType GetMatchType() const { return MatchType; }
	void SetMatchType(EMatchType InMatchType) { MatchType = InMatchType; }

	// Participant key (same rule as the match)
	static FString GetParticipantKey(const APlayerState* PlayerState);

	// Properties
private:
	UPROPERTY()
	TMap<FString, FDDLobbyLoadout> Loadouts;

	UPROPERTY()
	TMap<FString, ETeam> Teams;

	EMatchType MatchType = EMatchType::Solo;
};
