#include "System/DDLobbyPlayerState.h"
#include "System/DDLobbyGameMode.h"
#include "System/DDGameInstance.h"
#include "GameFramework/Pawn.h"
#include "Combat/CombatComponent.h"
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
    ForceNetUpdate(); 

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
    if (!GameInstance || !GameInstance->IsValidWeaponId(InWeaponId) || !GameInstance->IsValidArmorId(InArmorId))
    {
        UE_LOG(LogTemp, Warning, TEXT("[LobbyPlayerState::ServerSelectEquipment] 규칙에 안 맞는 장비: %s / %s"),
            *InWeaponId.ToString(), *InArmorId.ToString());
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
                UE_LOG(LogTemp, Log, TEXT("[LobbyPlayerState::ServerSelectEquipment] 공격 중이라 거절"));
                // TODO: 클라이언트에 "공격 중에는 바꿀 수 없어요" 안내
                return;
            }
        }

        if (!UDDGameInstance::ApplyEquipment(Pawn, InWeaponId, InArmorId))
        {
            return;
        }
    }

    WeaponId = InWeaponId;
    ArmorId = InArmorId;
    GameInstance->SaveLoadout(this, WeaponId, ArmorId);
    ForceNetUpdate(); 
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
    if (!GameInstance) return;

    FDDEquipmentLoadout Loadout;
    if (GameInstance->FindLoadout(this, Loadout))
    {
        WeaponId = Loadout.WeaponId;
        ArmorId = Loadout.ArmorId;
    }
    else if (WeaponId.IsNone() || ArmorId.IsNone())
    {
        // 호스트는 BeginPlay보다 먼저 여기에 올 수 있음
        WeaponId = GameInstance->DefaultWeaponId;
        ArmorId = GameInstance->DefaultArmorId;
    }
}