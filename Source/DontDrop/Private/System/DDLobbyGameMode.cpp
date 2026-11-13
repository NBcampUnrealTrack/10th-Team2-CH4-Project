#include "System/DDLobbyGameMode.h"
#include "System/DDGameInstance.h"
#include "System/DDLobbyGameState.h"
#include "System/DDMatchTravelSubsystem.h" 
#include "System/DDLobbyPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

ADDLobbyGameMode::ADDLobbyGameMode()
{
    bUseSeamlessTravel = true;
    DefaultPawnClass = nullptr;   // 로비에서는 캐릭터가 필요 없음. 로비 방식 변경 시 변경
    GameStateClass = ADDLobbyGameState::StaticClass();
    PlayerStateClass = ADDLobbyPlayerState::StaticClass(); 
}

void ADDLobbyGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    // 리슨 서버에서 로컬 컨트롤러 = 호스트 (처음 접속, 경기 후 복귀 모두 여기를 지남)
    if (NewPlayer && NewPlayer->IsLocalController())
    {
        if (ADDLobbyGameState* LobbyGameState = GetGameState<ADDLobbyGameState>())
        {
            LobbyGameState->SetHostPlayerState(NewPlayer->PlayerState);
        }
    }

    Super::HandleStartingNewPlayer_Implementation(NewPlayer);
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

void ADDLobbyGameMode::HandleLobbyReadyChanged()
{
    if (bIsTraveling)
    {
        return;
    }

    int32 TotalCount = 0;
    int32 ReadyCount = 0;
    for (const APlayerState* PlayerState : GameState->PlayerArray)
    {
        if (const ADDLobbyPlayerState* LobbyPlayerState = Cast<ADDLobbyPlayerState>(PlayerState))
        {
            ++TotalCount;
            if (LobbyPlayerState->IsLobbyReady())
            {
                ++ReadyCount;
            }
        }
    }

    UE_LOG(LogTemp, Log, TEXT("[DDLobbyGameMode::HandleLobbyReadyChanged] Ready %d / %d"), ReadyCount, TotalCount);

    // TODO: 바로 시작 대신 카운트다운
    if (TotalCount >= MinParticipantsToStart && ReadyCount == TotalCount)
    {
        if (!StartGame())
        {
            UE_LOG(LogTemp, Warning, TEXT("[DDLobbyGameMode::HandleLobbyReadyChanged] StartGame failed"));
        }
    }
}