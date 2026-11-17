#include "System/DDLobbyPlayerState.h"
#include "System/DDLobbyGameMode.h"
#include "System/DDGameInstance.h"
#include "Character/DontDropCharacter.h"
#include "Combat/CombatEquipmentInterface.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

void ADDLobbyPlayerState::BeginPlay()
{
    Super::BeginPlay();

    // 서버: 입장하면 기본 장비로 시작
    if (HasAuthority() && WeaponId.IsNone())
    {
        if (const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>())
        {
            WeaponId = GameInstance->DefaultWeaponId;
            ArmorId = GameInstance->DefaultArmorId;
        }
    }
}

void ADDLobbyPlayerState::ServerSetLobbyReady_Implementation(bool bNewReady)
{
    if (bLobbyReady == bNewReady)
    {
        return;
    }

    bLobbyReady = bNewReady;

    if (ADDLobbyGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<ADDLobbyGameMode>())
    {
        LobbyGameMode->HandleLobbyReadyChanged();
    }
}

void ADDLobbyPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ADDLobbyPlayerState, bLobbyReady);
    DOREPLIFETIME(ADDLobbyPlayerState, WeaponId);
    DOREPLIFETIME(ADDLobbyPlayerState, ArmorId);
}

void ADDLobbyPlayerState::ServerSelectEquipment_Implementation(FName InWeaponId, FName InArmorId)
{
    // 준비 상태에서는 변경 불가 (기획 규칙)
    if (bLobbyReady)
    {
        return;
    }

    // 데이터 테이블에 있는 장비인지 서버에서 검증
    UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    if (!GameInstance || !GameInstance->FindWeaponRow(InWeaponId) || !GameInstance->FindArmorRow(InArmorId))
    {
        UE_LOG(LogTemp, Warning, TEXT("[LobbyPlayerState::ServerSelectEquipment] Invalid: %s / %s"),
            *InWeaponId.ToString(), *InArmorId.ToString());
        return;
    }

    WeaponId = InWeaponId;
    ArmorId = InArmorId;

    GameInstance->SaveLoadout(this, WeaponId, ArmorId);

    ApplyEquipmentToPawn();
}

void ADDLobbyPlayerState::ApplyEquipmentToPawn()
{
    if (HasAuthority())
    {
        UDDGameInstance::ApplyEquipment(GetPawn(), WeaponId, ArmorId);
    }

    //// TODO: 규동님 장비 적용 함수 호출
    //UE_LOG(LogTemp, Log, TEXT("[LobbyPlayerState::ApplyEquipmentToPawn] %s -> %s / %s"),
    //    *GetNameSafe(GetPawn()), *WeaponId.ToString(), *ArmorId.ToString());

}


void ADDLobbyPlayerState::RestoreSavedLoadout()
{
    if (!HasAuthority()) return;

    const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    FDDEquipmentLoadout Loadout;
    if (GameInstance && GameInstance->FindLoadout(this, Loadout))
    {
        WeaponId = Loadout.WeaponId;
        ArmorId = Loadout.ArmorId;
    }
}