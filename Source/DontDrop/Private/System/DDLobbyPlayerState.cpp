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
    const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    if (!GameInstance || !GameInstance->FindWeaponRow(InWeaponId) || !GameInstance->FindArmorRow(InArmorId))
    {
        UE_LOG(LogTemp, Warning, TEXT("[LobbyPlayerState::ServerSelectEquipment] Invalid: %s / %s"),
            *InWeaponId.ToString(), *InArmorId.ToString());
        return;
    }

    WeaponId = InWeaponId;
    ArmorId = InArmorId;
    ApplyEquipmentToPawn();
}

void ADDLobbyPlayerState::ApplyEquipmentToPawn()
{
    if (!HasAuthority())
    {
        return;
    }

    APawn* Pawn = GetPawn();
    if (!Pawn)
    {
        return;
    }

    if (!Pawn->Implements<UCombatEquipmentInterface>())
    {
        UE_LOG(LogTemp, Warning, TEXT("[DDLobbyPlayerState] %s 는 장비 인터페이스가 없습니다"), *GetNameSafe(Pawn));
        return;
    }

    const bool bApplied = ICombatEquipmentInterface::Execute_InitializeCombatEquipment(Pawn, WeaponId, ArmorId);
    if (!bApplied)
    {
        UE_LOG(LogTemp, Warning, TEXT("[DDLobbyPlayerState] 장비 적용 실패 Weapon=%s Armor=%s"),
            *WeaponId.ToString(), *ArmorId.ToString());
    }

    //// TODO: 규동님 장비 적용 함수 호출
    //UE_LOG(LogTemp, Log, TEXT("[LobbyPlayerState::ApplyEquipmentToPawn] %s -> %s / %s"),
    //    *GetNameSafe(GetPawn()), *WeaponId.ToString(), *ArmorId.ToString());
}
