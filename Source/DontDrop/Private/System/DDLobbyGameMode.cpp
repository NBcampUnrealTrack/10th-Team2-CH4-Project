#include "System/DDLobbyGameMode.h"
#include "System/DDGameInstance.h"
#include "System/DDMatchTravelSubsystem.h" 
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Character/DontDropPlayerController.h"
#include "UObject/ConstructorHelpers.h"

TSubclassOf<APlayerController> ADDLobbyGameMode::GetPlayerControllerClassToSpawnForSeamlessTravel(APlayerController* PreviousPlayerController)
{
	// Eliminated players return as lobby participants. The engine otherwise selects
	// ReplaySpectatorPlayerControllerClass before HandleStartingNewPlayer clears their flag.
	UE_LOG(LogTemp, Display, TEXT("[DDLobbyTravel] Previous=%s SpectatorOnly=%d SelectedClass=%s"),
		*GetNameSafe(PreviousPlayerController),
		PreviousPlayerController && PreviousPlayerController->PlayerState && PreviousPlayerController->PlayerState->IsOnlyASpectator(),
		*GetNameSafe(PlayerControllerClass.Get()));
	return PlayerControllerClass;
}

void ADDLobbyGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (!IsValid(NewPlayer) || !NewPlayer->PlayerState) return;
	NewPlayer->PlayerState->SetIsOnlyASpectator(false);
	NewPlayer->PlayerState->SetIsSpectator(false);
	NewPlayer->PlayerState->ForceNetUpdate();
	NewPlayer->ChangeState(NAME_Playing);
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	if (ADontDropPlayerController* PC = Cast<ADontDropPlayerController>(NewPlayer))
	{
		PC->SetMatchSpectateTarget(nullptr);
		PC->ClientEnterLobby();
	}
	else NewPlayer->ClientGotoState(NAME_Playing);
}

ADDLobbyGameMode::ADDLobbyGameMode()
{
    bUseSeamlessTravel = true;
	static ConstructorHelpers::FClassFinder<APawn> Character(TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter"));
	if (Character.Succeeded()) LobbyCharacterClass = Character.Class;
}

UClass* ADDLobbyGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	return LobbyCharacterClass ? LobbyCharacterClass.Get() : Super::GetDefaultPawnClassForController_Implementation(InController);
}

bool ADDLobbyGameMode::StartGame()
{
    if (bIsTraveling)
    {
        return false;   // 중복 요청 방지
    }

    const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    UDDMatchTravelSubsystem* TravelSubsystem = GameInstance ? GetGameInstance()->GetSubsystem<UDDMatchTravelSubsystem>() : nullptr;

    if (!HasAuthority() || !GameInstance || !TravelSubsystem || !GameState)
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
    if (!GetWorld()->ServerTravel(TravelURL))
    {
        bIsTraveling = false;
        TravelSubsystem->ClearPendingMatch();
        UE_LOG(LogTemp, Error, TEXT("Lobby ServerTravel rejected: %s"), *TravelURL);
        return false;
    }
    return true;
}
