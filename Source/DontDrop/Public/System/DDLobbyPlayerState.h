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

protected:
    UPROPERTY(Replicated)
    bool bLobbyReady = false;   // 매치의 "도착 준비(bReady)"와 구분하기 위해 이름을 다르게
};