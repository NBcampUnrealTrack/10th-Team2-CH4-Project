#include "System/DDLobbyGameMode.h"
#include "System/DDGameInstance.h"

ADDLobbyGameMode::ADDLobbyGameMode()
{
    bUseSeamlessTravel = true;
    DefaultPawnClass = nullptr;   // 로비에서는 캐릭터가 필요 없음. 로비 방식 변경 시 변경
}

void ADDLobbyGameMode::StartGame()
{
    if (bIsTraveling)
    {
        return;   // 중복 요청 방지
    }

    const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    if (!GameInstance)
    {
        return;
    }

    bIsTraveling = true;
    const FString TravelURL = FString::Printf(TEXT("%s?listen"), *GameInstance->GameLevelName.ToString());
    UE_LOG(LogTemp, Log, TEXT("[DDLobbyGameMode::StartGame] ServerTravel: %s"), *TravelURL);
    GetWorld()->ServerTravel(TravelURL);
}