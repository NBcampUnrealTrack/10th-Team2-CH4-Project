#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "DDLobbyPlayerState.generated.h"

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

    UFUNCTION(Server, Reliable)
    void ServerSelectEquipment(FName InWeaponId, FName InArmorId);

    void ApplyEquipmentToPawn();   // 서버 전용: 지금 캐릭터에 장비 적용 (규동님 함수 전달 후 완성)
    void RestoreSavedLoadout();


protected:
    UPROPERTY(Replicated)
    bool bLobbyReady = false;   // 매치의 "도착 준비(bReady)"와 구분하기 위해 이름을 다르게

    virtual void BeginPlay() override;

    UPROPERTY(Replicated)
    FName WeaponId;

    UPROPERTY(Replicated)
    FName ArmorId;
};