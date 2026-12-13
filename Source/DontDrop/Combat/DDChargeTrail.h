#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UProceduralMeshComponent;

/** Local, cosmetic rush wake. Only the owner's movement and attack state need replication. */
class FDDChargeTrail
{
public:
    void Update(ACharacter& Character, UProceduralMeshComponent& Trail, double Now, float Intensity);
    void Reset();

private:
    struct FSample
    {
        double Time;
        FVector Location;
        FVector Right;
    };

    double StartedAt = 0.;
    TArray<FSample> History;
    TArray<FVector> Vertices;
    TArray<FLinearColor> Colors;
};
