#include "DDChargeTrail.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "ProceduralMeshComponent.h"

void FDDChargeTrail::Reset()
{
    History.Reset();
    StartedAt = 0.;
}

void FDDChargeTrail::Update(ACharacter& Character, UProceduralMeshComponent& Trail, double Now, float Intensity)
{
    const FVector Velocity = Character.GetVelocity();
    const FVector Origin = Character.GetActorLocation();
    if (Velocity.SizeSquared2D() < FMath::Square(40.) || Intensity <= KINDA_SMALL_NUMBER)
    {
        Reset();
        Trail.SetVisibility(false);
        return;
    }

    // Use the replicated horizontal velocity so spectators see the curve of the actual run.
    const FVector Forward = Velocity.GetSafeNormal2D();
    const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
    const float Power = FMath::Clamp(Intensity, 0.f, 1.f);
    const double Lifetime = FMath::Lerp(.12, .23, double(Power));
    if (!History.IsEmpty() && (Now < History.Last().Time || Now - History.Last().Time > Lifetime
        || FVector::DistSquared(Origin, History.Last().Location) > FMath::Square(300.)))
    {
        Reset(); // Do not draw through a teleport or a long network correction.
    }
    if (History.IsEmpty()) { StartedAt = Now; }
    if (!History.IsEmpty() && History.Last().Time == Now) { History.Pop(EAllowShrinking::No); }
    History.Add({Now, Origin, Right});
    int32 First = FMath::Max(0, History.Num() - 64);
    while (First + 1 < History.Num() && History[First + 1].Time <= Now - Lifetime) { ++First; }
    if (First > 0) { History.RemoveAt(0, First, EAllowShrinking::No); }

    Trail.SetWorldLocationAndRotation(Origin, FQuat::Identity);
    const float Age = float(Now - StartedAt);
    const float Fade = (.38f + .62f * Power) * FMath::SmoothStep(0.f, .09f, Age);
    const float Pulse = FMath::Sin(Age * 18.f);
    const float Radius = 68.f + Power * 16.f + Pulse * 2.f;
    const double Floor = -Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 9.;

    // Reuse the section and buffers across charges. Each strip has a hot core and red falloff.
    constexpr int32 Steps = 14;
    constexpr int32 Across = 5;
    constexpr int32 Strips = 1 + 2 * (1 + 3 + 2);
    constexpr int32 Count = Strips * (Steps + 1) * Across;
    const FProcMeshSection* Section = Trail.GetProcMeshSection(0);
    const bool bCreate = !Section || Section->ProcVertexBuffer.Num() != Count;
    Vertices.Reset(Count);
    Colors.Reset(Count);
    TArray<int32> Indices;
    TArray<FVector2D> UV;
    if (bCreate)
    {
        Indices.Reserve(Strips * Steps * (Across - 1) * 6);
        UV.Reserve(Count);
    }
    auto Stroke = [&](int32 Step, const FVector& Center, const FVector& HalfWidth, float Opacity, float Heat)
    {
        const int32 Base = Vertices.Num();
        for (int32 K = 0; K < Across; ++K)
        {
            const float V = K * .5f - 1.f;
            const float Alpha = Fade * Opacity * (1.f - FMath::Abs(V));
            Vertices.Add(Center + HalfWidth * V);
            Colors.Add(K == 2 ? FLinearColor(1.f, .12f + .51f * Heat, .085f * Heat, Alpha)
                              : FLinearColor(1.f, .025f, .01f, Alpha));
            if (bCreate)
            {
                UV.Add(FVector2D(float(Step) / Steps, .5f + .5f * V));
                if (Step < Steps && K < Across - 1)
                {
                    const int32 I = Base + K;
                    Indices.Append({I, I + Across, I + 1, I + 1, I + Across, I + Across + 1});
                }
            }
        }
    };

    // Curved pressure front, flanked by two rising crests that leave the centre unobstructed.
    for (int32 I = 0; I <= Steps; ++I)
    {
        const float U = 2.f * I / Steps - 1.f;
        const float Arch = 1.f - U * U;
        const FVector Center = Forward * (21.f + 71.f * Arch) + Right * (Radius * U)
            + FVector::UpVector * (24.f * Arch - 10.f);
        const FVector Width = Forward + Right * (1.7f * U) + FVector::UpVector * .75f;
        Stroke(I, Center, Width.GetSafeNormal() * (16.f * Arch), Arch, .85f);
    }
    for (const int32 Side : {-1, 1})
    {
        const FVector Out = Right * Side;
        for (int32 I = 0; I <= Steps; ++I)
        {
            const float U = float(I) / Steps;
            const float Arc = 4.f * U * (1.f - U);
            const FVector Center = Forward * (50.f - 46.f * U + 21.f * Arc)
                + Out * (Radius * (.60f + .37f * Arc)) + FVector::UpVector * (Floor + 130.f * U);
            Stroke(I, Center, (Out + .4 * Forward) * (Arc * 10.f), .86f * Arc, .4f);
        }

        // The shoulder and ankle streamers sample past positions instead of rotating as a rigid fan.
        for (int32 Line = 0; Line < 3; ++Line)
        {
            const float Height = Line == 0 ? 37.f : (Line == 1 ? -6.f : float(Floor + 10.));
            int32 Past = History.Num() - 1;
            for (int32 I = 0; I <= Steps; ++I)
            {
                const float U = float(I) / Steps;
                const double Time = Now - U * FMath::Min(Lifetime, Now - History[0].Time) * (1. - .14 * Line);
                while (Past > 0 && History[Past].Time > Time) { --Past; }
                const FSample& A = History[Past];
                const FSample& B = History[FMath::Min(Past + 1, History.Num() - 1)];
                const double T = B.Time > A.Time ? (Time - A.Time) / (B.Time - A.Time) : 0.;
                const FVector Lateral = FMath::Lerp(A.Right, B.Right, T) * Side;
                const float Ripple = FMath::Sin(Age * 19.f - U * 9.f + Line * 2.f + Side) * 5.f * U;
                const FVector Center = FMath::Lerp(A.Location, B.Location, T) - Origin
                    + Forward * (28.f * (1.f - U)) + Lateral * (Radius * (.69f + .10f * Line) + 15.f * U)
                    + FVector::UpVector * (Height + Ripple + 8.f * U);
                const float Taper = FMath::SmoothStep(0.f, .17f, U) * (1.f - U);
                const FVector Width = (FVector::UpVector + Lateral * .72) * (Taper * (14.f - 2.f * Line));
                Stroke(I, Center, Width, Taper, 1.f - U);
            }
        }

        // Short travelling sparks burst outward from the feet, staggered on the two sides.
        for (int32 Spark = 0; Spark < 2; ++Spark)
        {
            const float Phase = FMath::Frac(Age * (3.2f + .6f * Spark) + .5f * Spark + .17f * (Side + 1));
            for (int32 I = 0; I <= Steps; ++I)
            {
                const float U = float(I) / Steps;
                const float Taper = 4.f * U * (1.f - U);
                const FVector Center = Forward * (18.f - 170.f * Phase - 37.f * U)
                    + Out * (48.f + 46.f * Phase + 12.f * U)
                    + FVector::UpVector * (Floor + 46.f * Phase * (1.f - Phase) + 8.f * U);
                Stroke(I, Center, (FVector::UpVector + .4 * Out) * (Taper * 5.f),
                    Taper * 4.f * Phase * (1.f - Phase), 1.f);
            }
        }
    }
    check(Vertices.Num() == Count);
    if (bCreate)
    {
        Trail.CreateMeshSection_LinearColor(0, Vertices, Indices, {}, UV, Colors, {}, false, false);
    }
    else
    {
        Trail.UpdateMeshSection_LinearColor(0, Vertices, {}, {}, Colors, {}, false);
    }
    Trail.SetVisibility(true);
}
