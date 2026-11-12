#include "System/DDLobbyGameMode.h"
#include "Character/DDCharacterPlayerState.h"
#include "System/DDGameInstance.h"
#include "System/DDMatchTravelSubsystem.h" 
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

ADDLobbyGameMode::ADDLobbyGameMode()
{
	PlayerStateClass = ADDCharacterPlayerState::StaticClass();
    bUseSeamlessTravel = true;
    DefaultPawnClass = nullptr;   // 로비에서는 캐릭터가 필요 없음. 로비 방식 변경 시 변경
}

bool ADDLobbyGameMode::StartGame()
{
    if (bIsTraveling)
    {
        return false;   // 중복 요청 방지
    }

    const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    UDDMatchTravelSubsystem* TravelSubsystem = GetGameInstance()->GetSubsystem<UDDMatchTravelSubsystem>();

    if (!GameInstance)
    {
        return false;
    }

    TArray<APlayerState*> Participants;
    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        Participants.Add(PlayerState);
    }

    if (!TravelSubsystem->PrepareMatchFromLobby(Participants))
    {
        UE_LOG(LogTemp, Warning, TEXT("[DDLobbyGameMode::StartGame] PrepareMatchFromLobby failed (Players: %d)"),
            Participants.Num());
        return false;
    }

    bIsTraveling = true;
    const FString TravelURL = FString::Printf(TEXT("%s?listen"), *GameInstance->GameLevelName.ToString());
    UE_LOG(LogTemp, Log, TEXT("[DDLobbyGameMode::StartGame] ServerTravel: %s"), *TravelURL);
    GetWorld()->ServerTravel(TravelURL);
    return true;
}