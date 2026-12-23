#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Character/DDLobbyEquipmentTypes.h"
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

    virtual void Tick(float DeltaSeconds) override;
    virtual void Logout(AController* Exiting) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;

    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    float StartCountdownSeconds = 3.f;

public:
    // Server-side entry point. Client UI must use its owning PlayerController request.
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Lobby|Equipment")
    EDDLobbyWeaponResult TryApplyLobbyWeaponSelection(class ADontDropPlayerController* Player, FName NewWeaponID);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Lobby|Equipment")
    TObjectPtr<class UDataTable> LobbyWeaponTable;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Lobby|Equipment")
    TObjectPtr<class UDataTable> LobbyArmorTable;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Lobby|Equipment")
    EDDLobbyWeaponResult TryInitializeEquipment(class ADontDropPlayerController* Player, FName WeaponID, FName ArmorID);

private:
	UPROPERTY(EditDefaultsOnly, Category = "Lobby")
	TSubclassOf<APawn> LobbyCharacterClass;
    bool bIsTraveling = false;

    void StartCountdown();
    void CancelCountdown();
    void HandleCountdownFinished();

    FTimerHandle StartCountdownTimerHandle;

    // 세션 Extra Settings에 현재 인원을 올린다 (Steam 검색 결과 인원이 갱신되지 않는 문제 우회)
    void UpdateSessionPlayerCount(int32 PlayerCount);
};
