#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;
class UStaticMeshComponent;
struct FDDWeaponRow;

// Cosmetic history only. World-space samples keep old strokes where the hammer passed.
struct FDDMeshSwingTrail
{
    void Reset();
    void Update(UProceduralMeshComponent& Trail, const UStaticMeshComponent& Weapon,
        const FDDWeaponRow& Row, int32 AttackID, double Now, bool bActive);

private:
    struct FSample
    {
        double Time;
        FTransform Transform;
    };

    int32 SampleAttackID = INDEX_NONE;
    TArray<FSample> Samples;
    TArray<FVector> Vertices;
    TArray<FLinearColor> Colors;
};
