#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "DDUnlockSaveGame.generated.h"

UCLASS()
class UDDUnlockSaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(SaveGame)
    int32 LifetimeKills = 0;

    UPROPERTY(SaveGame)
    int32 LifetimeWins = 0;

    UPROPERTY(SaveGame)
    TSet<FGuid> RecordedMatchIds;

    UPROPERTY(SaveGame)
    FName EquippedCapeId;

    UPROPERTY(SaveGame)
    FName EquippedHatId;
};
