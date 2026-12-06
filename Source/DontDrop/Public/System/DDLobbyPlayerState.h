#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "DDLobbyPlayerState.generated.h"

// 서버가 장비 변경을 거절한 이유 (클라이언트 안내 문구용)
UENUM()
enum class EDDEquipRejectReason : uint8
{
    Ready,         // 준비 상태
    InvalidItem,   // 테이블에 없거나 검증 실패
    Attacking,     // 공격 중
    ApplyFailed,    // 캐릭터에 입히기 실패
    WeaponLocked
};

DECLARE_MULTICAST_DELEGATE(FOnDDLobbyEquipmentChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDDLobbyEquipmentRejected, EDDEquipRejectReason);

UCLASS()
class DONTDROP_API ADDLobbyPlayerState : public APlayerState
{
    GENERATED_BODY()

public:
    bool IsLobbyReady() const { return bLobbyReady; }

    // 내 PC에서 호출 → 서버에서 실행
    UFUNCTION(Server, Reliable)
    void ServerSetLobbyReady(bool bNewReady);

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    FName GetWeaponId() const { return WeaponId; }
    FName GetArmorId() const { return ArmorId; }

    void RequestSelectEquipment(FName InWeaponId, FName InArmorId);

    // 장비 값이 바뀌었다 (클라이언트: OnRep / 서버(호스트): 직접 호출)
    FOnDDLobbyEquipmentChanged OnEquipmentChanged;

    // 서버가 장비 변경을 거절했다 (이 PlayerState의 주인 PC에서만 불림)
    FOnDDLobbyEquipmentRejected OnEquipmentRejected;

    void ApplyEquipmentToPawn();   // 서버 전용: 지금 캐릭터에 장비 적용 (규동님 함수 전달 후 완성)
    void RestoreSavedLoadout();


protected:
    UFUNCTION(Server, Reliable)
    void ServerSelectEquipment(FName InWeaponId, FName InArmorId);

    UPROPERTY(Replicated)
    bool bLobbyReady = false;   // 매치의 "도착 준비(bReady)"와 구분하기 위해 이름을 다르게

    virtual void BeginPlay() override;

    UPROPERTY(ReplicatedUsing = OnRep_Equipment)
    FName WeaponId;

    UPROPERTY(ReplicatedUsing = OnRep_Equipment)
    FName ArmorId;

    UFUNCTION()
    void OnRep_Equipment();

    // 서버 → 주인 클라이언트: 거절 이유 전달
    UFUNCTION(Client, Reliable)
    void ClientEquipmentRejected(EDDEquipRejectReason Reason);
};
