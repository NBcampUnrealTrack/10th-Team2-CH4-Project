#pragma once
#include "CoreMinimal.h"
#include "DDLobbyEquipmentTypes.generated.h"

UENUM(BlueprintType)
enum class EDDLobbyWeaponResult : uint8
{
    Success,
    NotInLobby,
    InvalidPlayer,
    InvalidWeaponID,
    EquipmentUnavailable,
    InvalidArmorID,
    WeaponLocked
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDDLobbyWeaponSelectionResult,
    FName, RequestedWeaponID, EDDLobbyWeaponResult, Result);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FDDInitializeEquipmentResult,
    FName, WeaponID, FName, ArmorID, EDDLobbyWeaponResult, Result);
