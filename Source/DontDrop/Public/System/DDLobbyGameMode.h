#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DDLobbyGameMode.generated.h"

UCLASS()
class DONTDROP_API ADDLobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
    ADDLobbyGameMode();
	virtual TSubclassOf<APlayerController> GetPlayerControllerClassToSpawnForSeamlessTravel(APlayerController* PreviousPlayerController) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

    bool StartGame(); // 서버 전용: 접속한 모두와 게임 맵으로 이동
    void HandleLobbyReadyChanged();   // 준비 상태가 바뀌면 호출 (서버)

protected:
    //virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    int32 MinParticipantsToStart = 2;   // 서준님 PrepareMatchFromLobby 최소 인원과 맞춤
    
    virtual void Logout(AController* Exiting) override;

    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    float StartCountdownSeconds = 3.f;

private:
	UPROPERTY(EditDefaultsOnly, Category = "Lobby")
	TSubclassOf<APawn> LobbyCharacterClass;
    bool bIsTraveling = false;

    void StartCountdown();
    void CancelCountdown();
    void HandleCountdownFinished();

    FTimerHandle StartCountdownTimerHandle;
};
