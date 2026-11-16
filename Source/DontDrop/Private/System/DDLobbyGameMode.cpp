#include "System/DDLobbyGameMode.h"
#include "System/DDGameInstance.h"
#include "Character/DontDropPlayerController.h"
#include "Combat/CombatComponent.h"
#include "Combat/ArmorComponent.h"
#include "Combat/CombatEquipmentInterface.h"
#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"

ADDLobbyGameMode::ADDLobbyGameMode()
{
    bUseSeamlessTravel = true;
    PlayerControllerClass = ADontDropPlayerController::StaticClass();
    static ConstructorHelpers::FObjectFinder<UDataTable> Weapons(TEXT("/Game/CombatData/DT_Weaponss.DT_Weaponss"));
    if (Weapons.Succeeded()) LobbyWeaponTable = Weapons.Object;
    static ConstructorHelpers::FObjectFinder<UDataTable> Armors(TEXT("/Game/CombatData/DT_Armors.DT_Armors"));
    if (Armors.Succeeded()) LobbyArmorTable = Armors.Object;
    DefaultPawnClass = nullptr;   // 로비에서는 캐릭터가 필요 없음. 로비 방식 변경 시 변경
}

EDDLobbyWeaponResult ADDLobbyGameMode::TryApplyLobbyWeaponSelection(ADontDropPlayerController* Player, FName NewWeaponID)
{
    if (!HasAuthority() || !GetWorld() || GetWorld()->GetAuthGameMode() != this || bIsTraveling)
        return EDDLobbyWeaponResult::NotInLobby;
    if (!IsValid(Player) || Player->GetWorld() != GetWorld() || !Player->HasAuthority())
        return EDDLobbyWeaponResult::InvalidPlayer;
    const FDDWeaponRow* Row = !NewWeaponID.IsNone() && LobbyWeaponTable
        && LobbyWeaponTable->GetRowStruct() == FDDWeaponRow::StaticStruct()
        ? LobbyWeaponTable->FindRow<FDDWeaponRow>(NewWeaponID, TEXT("LobbyWeapon"), false) : nullptr;
    if (!Row || !UCombatComponent::ValidateWeapon(*Row)) return EDDLobbyWeaponResult::InvalidWeaponID;
    if (APawn* Pawn = Player->GetPawn())
    {
        UCombatComponent* Combat = Pawn->FindComponentByClass<UCombatComponent>();
        if (!Combat || !Combat->InitializeWeapon(NewWeaponID)) return EDDLobbyWeaponResult::EquipmentUnavailable;
    }
    Player->SelectedLobbyWeaponID = NewWeaponID;
    Player->ForceNetUpdate();
    return EDDLobbyWeaponResult::Success;
}

EDDLobbyWeaponResult ADDLobbyGameMode::TryInitializeEquipment(ADontDropPlayerController* Player, FName WeaponID, FName ArmorID)
{
    if (!HasAuthority() || !GetWorld() || GetWorld()->GetAuthGameMode() != this || bIsTraveling)
        return EDDLobbyWeaponResult::NotInLobby;
    if (!IsValid(Player) || Player->GetWorld() != GetWorld() || !Player->HasAuthority())
        return EDDLobbyWeaponResult::InvalidPlayer;
    const FDDWeaponRow* Weapon = !WeaponID.IsNone() && LobbyWeaponTable
        && LobbyWeaponTable->GetRowStruct() == FDDWeaponRow::StaticStruct()
        ? LobbyWeaponTable->FindRow<FDDWeaponRow>(WeaponID, TEXT("LobbyEquipment"), false) : nullptr;
    if (!Weapon || !UCombatComponent::ValidateWeapon(*Weapon)) return EDDLobbyWeaponResult::InvalidWeaponID;
    const FDDArmorRow* Armor = !ArmorID.IsNone() && LobbyArmorTable
        && LobbyArmorTable->GetRowStruct() == FDDArmorRow::StaticStruct()
        ? LobbyArmorTable->FindRow<FDDArmorRow>(ArmorID, TEXT("LobbyEquipment"), false) : nullptr;
    if (!Armor || !UArmorComponent::ValidateArmor(*Armor)) return EDDLobbyWeaponResult::InvalidArmorID;
    if (APawn* Pawn = Player->GetPawn())
    {
        if (!Pawn->GetClass()->ImplementsInterface(UCombatEquipmentInterface::StaticClass())
            || !ICombatEquipmentInterface::Execute_InitializeCombatEquipment(Pawn, WeaponID, ArmorID))
            return EDDLobbyWeaponResult::EquipmentUnavailable;
    }
    Player->SelectedLobbyWeaponID = WeaponID;
    Player->SelectedLobbyArmorID = ArmorID;
    Player->ForceNetUpdate();
    return EDDLobbyWeaponResult::Success;
}

void ADDLobbyGameMode::StartGame()
{
    if (bIsTraveling)
    {
        return;   // 중복 요청 방지
    }

    const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    if (!GameInstance)
    {
        return;
    }

    bIsTraveling = true;
    const FString TravelURL = FString::Printf(TEXT("%s?listen"), *GameInstance->GameLevelName.ToString());
    UE_LOG(LogTemp, Log, TEXT("[DDLobbyGameMode::StartGame] ServerTravel: %s"), *TravelURL);
    GetWorld()->ServerTravel(TravelURL);
}
