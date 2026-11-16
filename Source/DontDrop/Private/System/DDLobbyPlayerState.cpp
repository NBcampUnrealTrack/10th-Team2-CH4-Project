// DDLobbyPlayerState.cpp
#include "System/DDLobbyPlayerState.h"
#include "System/DDLobbyGameMode.h"
#include "Net/UnrealNetwork.h"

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
}