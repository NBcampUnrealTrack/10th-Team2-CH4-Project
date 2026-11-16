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

    void StartGame();   // 서버 전용: 접속한 모두와 게임 맵으로 이동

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
    bool bIsTraveling = false;
};
