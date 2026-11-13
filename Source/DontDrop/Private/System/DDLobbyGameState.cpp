#include "System/DDLobbyGameState.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

void ADDLobbyGameState::SetHostPlayerState(APlayerState* InHostPlayerState)
{
    if (HasAuthority())
    {
        HostPlayerState = InHostPlayerState;
    }
}

void ADDLobbyGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ADDLobbyGameState, HostPlayerState);
    DOREPLIFETIME(ADDLobbyGameState, StartCountdownEndServerTime);
}

void ADDLobbyGameState::SetStartCountdownEndTime(float InEndServerTime)
{
    if (HasAuthority())
    {
        StartCountdownEndServerTime = InEndServerTime;
    }
}