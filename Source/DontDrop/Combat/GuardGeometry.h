#pragma once
#include "CoreMinimal.h"

namespace DDCombat
{
    // Uses horizontal directions; height differences do not change the guard arc.
    inline bool IsWithinGuardArc(const FVector& Forward, const FVector& ToAttacker, float FullAngleDegrees)
    {
        if (!FMath::IsFinite(FullAngleDegrees) || FullAngleDegrees <= 0.f || FullAngleDegrees > 360.f)
        {
            return false;
        }
        if (FullAngleDegrees == 360.f) { return true; }

        const FVector Facing = Forward.GetSafeNormal2D();
        const FVector Incoming = ToAttacker.GetSafeNormal2D();
        // A coincident horizontal position has no front direction: do not block.
        if (Facing.IsNearlyZero() || Incoming.IsNearlyZero()) { return false; }

        const float MinDot = FMath::Cos(FMath::DegreesToRadians(FullAngleDegrees * 0.5f));
        return FVector::DotProduct(Facing, Incoming) >= MinDot - UE_SMALL_NUMBER;
    }
}
