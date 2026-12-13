#include "MeshSwingTrail.h"
#include "DDCombatTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"

void FDDMeshSwingTrail::Reset()
{
    SampleAttackID = INDEX_NONE;
    Samples.Reset();
}

void FDDMeshSwingTrail::Update(UProceduralMeshComponent& Trail, const UStaticMeshComponent& Weapon,
    const FDDWeaponRow& Row, int32 AttackID, double Now, bool bActive)
{
    const UStaticMesh* Mesh = Weapon.GetStaticMesh();
    if (!Mesh || (Row.WeaponType != EDDWeaponType::Light && Row.WeaponType != EDDWeaponType::Heavy
        && Row.WeaponType != EDDWeaponType::Spin))
    {
        Reset();
        Trail.SetVisibility(false);
        return;
    }

    const double Lifetime = FMath::Max(0.01, double(Row.TrailLifetime));
    const double Cutoff = Now - Lifetime;
    const FTransform& Current = Weapon.GetComponentTransform();
    // Never bridge separate attacks, teleport corrections or a gap in pose updates.
    if (SampleAttackID != AttackID || (!Samples.IsEmpty() && (Samples.Last().Time > Now
        || Samples.Last().Time <= Cutoff || (bActive && FVector::DistSquared(
            Samples.Last().Transform.GetLocation(), Current.GetLocation()) > FMath::Square(250.0)))))
    {
        Reset();
        SampleAttackID = AttackID;
    }
    if (bActive)
    {
        if (Samples.IsEmpty())
        {
            Trail.SetWorldLocationAndRotation(Current.GetLocation(), FQuat::Identity);
        }
        if (!Samples.IsEmpty() && Now == Samples.Last().Time)
        {
            Samples.Last().Transform = Current;
        }
        else
        {
            Samples.Add(FSample{Now, Current});
        }
    }
    // Keep one sample before the cutoff so the tail retreats continuously even at low FPS.
    int32 First = FMath::Max(0, Samples.Num() - 128);
    while (First + 1 < Samples.Num() && Samples[First + 1].Time <= Cutoff) { ++First; }
    if (First > 0) { Samples.RemoveAt(0, First, EAllowShrinking::No); }
    if (Samples.Num() < 2)
    {
        Trail.SetVisibility(false);
        return;
    }

    // All three heads are at the high end of mesh-local Z. Keep the strokes inside
    // the outer 40% of the mesh and respect the equipped component's visual scale.
    const FBox Bounds = Mesh->GetBoundingBox();
    const double Height = Bounds.GetSize().Z;
    FVector Head = Bounds.GetCenter();
    Head.Z = Bounds.Min.Z + 0.8 * Height;
    const double Scale = FMath::Max(0.001, FMath::Abs(Current.GetScale3D().Z));
    const int32 Lines = FMath::Clamp(Row.TrailLineCount, 2, 12);
    const double Width = FMath::Min(double(Row.TrailWidth) / Scale, Height * 0.4);
    const double Stroke = FMath::Min(double(Row.TrailLineWidth) / Scale, Width * 0.65 / Lines);

    // Keep a fixed topology during the swing. Only vertex positions and opacity change.
    constexpr int32 Segments = 24;
    constexpr int32 VerticesPerLine = (Segments + 1) * 3;
    const int32 Count = Lines * VerticesPerLine;
    const FProcMeshSection* Section = Trail.GetProcMeshSection(0);
    const bool bCreate = !Section || Section->ProcVertexBuffer.Num() != Count;
    Vertices.SetNumUninitialized(Count);
    Colors.SetNumUninitialized(Count);
    TArray<int32> Indices;
    TArray<FVector2D> UV;
    if (bCreate)
    {
        Indices.Reserve(Lines * Segments * 12);
        UV.SetNumUninitialized(Count);
    }

    const double Start = FMath::Max(Cutoff, Samples[0].Time);
    const double End = Samples.Last().Time;
    int32 Next = 1;
    for (int32 Step = 0; Step <= Segments; ++Step)
    {
        const float U = float(Step) / Segments;
        const double Time = FMath::Lerp(Start, End, double(U));
        while (Next + 1 < Samples.Num() && Samples[Next].Time < Time) { ++Next; }
        const FSample& A = Samples[Next - 1];
        const FSample& B = Samples[Next];
        FTransform Pose;
        Pose.Blend(A.Transform, B.Transform, float((Time - A.Time) / (B.Time - A.Time)));
        const FTransform Local = Pose.GetRelativeTransform(Trail.GetComponentTransform());
        const float Remaining = float((Time - Cutoff) / Lifetime);
        const float Fade = FMath::SmoothStep(0.f, 1.f, Remaining) * FMath::SmoothStep(0.f, 0.2f, U);
        for (int32 Line = 0; Line < Lines; ++Line)
        {
            const double Offset = (double(Line) / (Lines - 1) - 0.5) * (Width - Stroke);
            const int32 Base = Line * VerticesPerLine + Step * 3;
            for (int32 Edge = 0; Edge < 3; ++Edge)
            {
                const double Z = Offset + (Edge - 1) * Stroke * 0.5 * Fade;
                Vertices[Base + Edge] = Local.TransformPosition(Head + FVector(0, 0, Z));
                FLinearColor Color = Row.TrailColor;
                Color.A *= Edge == 1 ? Fade : 0.f;
                Colors[Base + Edge] = Color;
                if (bCreate) { UV[Base + Edge] = FVector2D(U, Edge * 0.5f); }
            }
            if (bCreate && Step < Segments)
            {
                for (int32 Edge = 0; Edge < 2; ++Edge)
                {
                    const int32 V = Base + Edge;
                    Indices.Append({V, V + 3, V + 1, V + 1, V + 3, V + 4});
                }
            }
        }
    }
    if (bCreate)
    {
        Trail.CreateMeshSection_LinearColor(0, Vertices, Indices, {}, UV, Colors, {}, false);
    }
    else
    {
        Trail.UpdateMeshSection_LinearColor(0, Vertices, {}, {}, Colors, {}, false);
    }
    Trail.SetVisibility(true);
}
