// 26/12/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "GameFramework/GameModeBase.h"

// Type include
#include "Lobby/Enums/DDLobbyEnums.h"
#include "Types/DDMatchTypes.h"

// UHT include
#include "DDListenGameMode.generated.h"

class ADDListenGameState;
class ADDListenPlayerState;

// Lobby GameMode on the listen host. Replaces ADDLobbyGameMode:
// host, capacity, ready aggregation, start countdown, solo/team rules and travel to the first round.
// Uses ADDListenGameState / ADDListenPlayerState and the existing ADontDropPlayerController.
UCLASS()
class DONTDROP_API ADDListenGameMode : public AGameModeBase
{
	GENERATED_BODY()

	// Methods
public:
	ADDListenGameMode();

	// GameMode Methods
	virtual void InitGameState() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual TSubclassOf<APlayerController> GetPlayerControllerClassToSpawnForSeamlessTravel(APlayerController* PreviousPlayerController) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

	// Lobby Methods (server)
	//
	// Save lobby data for the match and travel to the first round.
	bool StartGame();
	//
	// Re-check the start condition after a ready, team, mode or roster change.
	void HandleLobbyReadyChanged();
	//
	// Host switches Solo/Team. Teams are re-dealt and every ready is cleared.
	EDDLobbyRejectReason RequestMatchType(ADDListenPlayerState* Requester, EMatchType NewMatchType);
	//
	// Player picks a team. Team mode only, not while ready, not into a full team.
	EDDLobbyRejectReason RequestTeamChange(ADDListenPlayerState* Requester, ETeam NewTeam);
	//
	// Travel started
	bool IsTraveling() const { return bIsTraveling; }

protected:
	// Lobby character (BP_DontDropCharacter by default)
	UPROPERTY(EditDefaultsOnly, Category = "Lobby")
	TSubclassOf<APawn> LobbyPawnClass;

private:
	ADDListenGameState* GetListenGameState() const;

	// Rules
	EDDLobbyStartBlock EvaluateStartBlock() const;
	int32 GetTeamCapacity() const;

	// Teams
	void DealTeams();
	ETeam PickTeamFor(const ADDListenPlayerState* Player) const;
	void ClearAllReady();

	// Countdown
	void StartCountdown();
	void CancelCountdown();
	void HandleCountdownFinished();

	// Session
	void UpdateSessionPlayerCount(int32 PlayerCount);

	// Properties
private:
	bool bIsTraveling = false;

	FTimerHandle StartCountdownTimerHandle;
};
