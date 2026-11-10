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

    bool StartGame(); // 서버 전용: 접속한 모두와 게임 맵으로 이동

private:
    bool bIsTraveling = false;
    
};
