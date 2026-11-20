#pragma once
#include "CoreMinimal.h"

namespace DDCombat
{
    inline float SwingProgress(double Elapsed, float Windup, float ActiveTime)
    {
        return FMath::Clamp(float((Elapsed - Windup) / FMath::Max(ActiveTime, KINDA_SMALL_NUMBER)), 0.f, 1.f);
    }

    inline float SwingAngle(float Arc, float Progress) { return FMath::Lerp(-Arc * 0.5f, Arc * 0.5f, Progress); }

    // Target centers define the sector; no extra capsule radius expands the configured angle/range.
    inline bool IsInSweptSector(const FVector& Delta, float FacingYaw, float Range, float Arc, float From, float To)
    {
        if (Delta.SizeSquared2D() > FMath::Square(Range)) { return false; }
        const float Angle = FMath::FindDeltaAngleDegrees(FacingYaw, FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
        return Angle >= SwingAngle(Arc, From) - KINDA_SMALL_NUMBER
            && Angle <= SwingAngle(Arc, To) + KINDA_SMALL_NUMBER;
    }
}
