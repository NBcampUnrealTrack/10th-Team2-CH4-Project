#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "DDLobbyGameState.generated.h"

class APlayerState;

UCLASS()
class DONTDROP_API ADDLobbyGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
    void SetHostPlayerState(APlayerState* InHostPlayerState);   // 서버 전용
    APlayerState* GetHostPlayerState() const { return HostPlayerState; }

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    UPROPERTY(Replicated)
    TObjectPtr<APlayerState> HostPlayerState;
};
