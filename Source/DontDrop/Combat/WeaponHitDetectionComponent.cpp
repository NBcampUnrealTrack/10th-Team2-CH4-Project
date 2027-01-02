#include "WeaponHitDetectionComponent.h"
#include "CombatComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Character.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"

UWeaponHitDetectionComponent::UWeaponHitDetectionComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UWeaponHitDetectionComponent::Initialize(UCombatComponent* InCombat)
{
    Combat = InCombat;
    AddTickPrerequisiteComponent(Combat);
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        if (USkeletalMeshComponent* Mesh = Character->GetMesh())
        {
            Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            Mesh->bEnableUpdateRateOptimizations = false;
            AddTickPrerequisiteComponent(Mesh);
        }
    }
    // Also sample the visible mesh on clients for the local trail.
}

void UWeaponHitDetectionComponent::ResetSamples()
{
    PreviousShapes.Reset();
    PreviousAttackID = INDEX_NONE;
    PreviousTime = 0.;
}

TMap<int32, UWeaponHitDetectionComponent::FShape> UWeaponHitDetectionComponent::GetShapes() const
{
    TMap<int32, FShape> Shapes;
    if (!Combat) { return Shapes; }
    if (Combat->ActiveWeapon.WeaponType == EDDWeaponType::Unarmed)
    {
        const ACharacter* Character = Cast<ACharacter>(GetOwner());
        const USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
        if (!Body || !Body->GetSkeletalMeshAsset()) { return Shapes; }
        if (Combat->ActiveWeapon.bAlternatingPunches)
        {
            for (int32 Index = 0; Index < 2; ++Index)
            {
                const FName Bone = Index == 0 ? TEXT("lowerarm_r") : TEXT("lowerarm_l");
                if (!Body->DoesSocketExist(Bone)) { continue; }
                const FTransform Forearm = Body->GetSocketTransform(Bone);
                const FVector Center = Forearm.TransformPosition(Index == 0 ? Combat->RightGloveCenter : -Combat->RightGloveCenter);
                const float Radius = FMath::Max(1.f, Combat->UnarmedHitRadius * Forearm.GetScale3D().GetAbsMax());
                Shapes.Add(Index, {FTransform(Center), FVector(Radius), true});
            }
            return Shapes;
        }
        for (int32 Index = 0; Index < Combat->UnarmedHitBones.Num(); ++Index)
        {
            const FName Bone = Combat->UnarmedHitBones[Index];
            if (!Body->DoesSocketExist(Bone)) { continue; }
            const float Radius = Combat->UnarmedHitRadius * Body->GetComponentScale().GetAbsMax();
            Shapes.Add(Index, {FTransform(Body->GetSocketLocation(Bone)), FVector(FMath::Max(1.f, Radius)), true});
        }
    }
    else if (Combat->ActiveWeapon.WeaponType == EDDWeaponType::ChargeShield)
    {
        // Sweep the entire front of the charging body, even if the animation
        // moves the forearm to one side. Leave the rear half of the capsule out.
        const ACharacter* Character = Cast<ACharacter>(GetOwner());
        if (!Character) { return Shapes; }
        const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
        const double Radius = Capsule->GetScaledCapsuleRadius();
        const double HalfWidth = FMath::Max(Radius, double(Combat->ActiveWeapon.Radius));
        const double Reach = FMath::Max(Radius, Combat->ActiveWeapon.Range - Radius);
        const FQuat Facing = FRotator(0., Character->GetActorRotation().Yaw, 0.).Quaternion();
        const FVector Center = Character->GetActorLocation() + Facing.GetAxisX() * (Reach * .5);
        Shapes.Add(0, {FTransform(Facing, Center), FVector(Reach * .5, HalfWidth, Capsule->GetScaledCapsuleHalfHeight()), false});
    }
    else
    {
        auto AddWeapon = [&](const UStaticMeshComponent* Mesh, int32 FirstKey)
        {
            if (!Mesh || !Mesh->GetStaticMesh()) { return; }
            const FBox Bounds = Mesh->GetStaticMesh()->GetBoundingBox();
            const FTransform Transform = Mesh->GetComponentTransform();
            auto AddBox = [&](int32 Key, const FVector& Center, const FVector& HalfSize)
            {
                const FVector Extent = HalfSize * Transform.GetScale3D().GetAbs()
                    + FVector(FMath::Max(0.f, Combat->MeshHitPadding));
                Shapes.Add(FirstKey + Key, {FTransform(Transform.GetRotation(), Transform.TransformPosition(Center)),
                    Extent.ComponentMax(FVector(1.f)), false});
            };
            const float Head = Combat->ActiveWeapon.HammerHeadFraction;
            if (Head > 0.f && Head < 1.f)
            {
                // The wide head cannot hit through the empty space beside the handle.
                const FVector Extent = Bounds.GetExtent();
                const double Split = Bounds.Max.Z - 2. * Extent.Z * Head;
                AddBox(0, FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, (Split + Bounds.Max.Z) * .5),
                    FVector(Extent.X, Extent.Y, Extent.Z * Head));
                const double Shaft = FMath::Min(Extent.X, Extent.Y) * .36;
                AddBox(1, FVector(0., 0., (Bounds.Min.Z + Split) * .5), FVector(Shaft, Shaft, Extent.Z * (1. - Head)));
            }
            else { AddBox(0, Bounds.GetCenter(), Bounds.GetExtent()); }
        };
        AddWeapon(Combat->EquippedWeaponMesh, 0);
        if (Combat->ActiveWeapon.WeaponType == EDDWeaponType::Spin)
        {
            // Distinct shape histories prevent a sweep between opposite hands.
            AddWeapon(Combat->OffhandWeaponMesh, 2);
        }
    }
    return Shapes;
}

void UWeaponHitDetectionComponent::CollectHits(TArray<FHitResult>& OutHits) const
{
    if (!Combat || !GetWorld() || !GetOwner()->HasAuthority()) { return; }
    FCollisionQueryParams Params(SCENE_QUERY_STAT(WeaponMeshHit), false, GetOwner());
    Params.bFindInitialOverlaps = true;
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_Pawn);
    const FDDWeaponRow& Row = Combat->ActiveWeapon;
    // Strike windows are authored in clip time, which runs faster as a held attack speeds up.
    const double Now = Row.GetHeldClipTime(Combat->ServerTime() - Combat->AttackData.ServerStartTime);
    const double PreviousClip = Row.GetHeldClipTime(PreviousTime);
    const bool bContinuous = PreviousAttackID == Combat->AttackData.AttackID && Now >= PreviousClip;
    const double LastTime = bContinuous ? PreviousClip : Now;
    const double Dt = Now - LastTime;
    double Begin = 0., End = Now;
    int32 StrikingHand = INDEX_NONE;
    if (Row.WeaponType == EDDWeaponType::Unarmed && Row.bAlternatingPunches)
    {
        if (Now < Row.Windup) { return; }
        const int32 Beat = FMath::FloorToInt((Now - Row.Windup) / Row.AttackInterval);
        StrikingHand = Beat % 2;
        Begin = Row.Windup + double(Beat) * Row.AttackInterval;
        End = Begin + Row.ActiveTime;
    }
    else if (Row.WeaponType == EDDWeaponType::Light || Row.WeaponType == EDDWeaponType::Heavy || Row.WeaponType == EDDWeaponType::Spin)
    {
        Begin = Row.Windup;
        if (Row.WeaponType != EDDWeaponType::Spin) { End = Begin + Row.ActiveTime; }
    }
    // Clip the swept segment to the actual strike, including the fraction of the
    // first/last frame inside the window. Never sweep the wind-up or pullback.
    if (Now < Begin || LastTime > End) { return; }
    // Two bone updates can share a server timestamp. If both poses are inside
    // the window, keep the full path between them even with a zero time delta.
    const float Lo = Dt > SMALL_NUMBER ? FMath::Clamp(float((Begin - LastTime) / Dt), 0.f, 1.f) : 0.f;
    const float Hi = Dt > SMALL_NUMBER ? FMath::Clamp(float((End - LastTime) / Dt), 0.f, 1.f) : 1.f;
    for (const auto& Entry : GetShapes())
    {
        const FShape& Current = Entry.Value;
        if (StrikingHand != INDEX_NONE && Entry.Key != StrikingHand) { continue; }
        const FShape* Previous = bContinuous
            ? PreviousShapes.Find(Entry.Key) : nullptr;
        const FShape& From = Previous ? *Previous : Current;
        const float Angle = FMath::RadiansToDegrees(From.Transform.GetRotation().AngularDistance(Current.Transform.GetRotation()));
        const float Distance = FVector::Distance(From.Transform.GetLocation(), Current.Transform.GetLocation());
        const float Step = FMath::Max(8.f, Current.Extent.GetMin());
        const int32 Steps = FMath::Clamp(FMath::CeilToInt((Hi - Lo) * FMath::Max(Angle / 8.f, Distance / Step)), 1, 128);
        FVector Last = FMath::Lerp(From.Transform.GetLocation(), Current.Transform.GetLocation(), Lo);
        for (int32 Index = 0; Index <= Steps; ++Index)
        {
            const float Alpha = FMath::Lerp(Lo, Hi, float(Index) / Steps);
            const FVector Point = FMath::Lerp(From.Transform.GetLocation(), Current.Transform.GetLocation(), Alpha);
            const FQuat Rotation = FQuat::Slerp(From.Transform.GetRotation(), Current.Transform.GetRotation(), Alpha);
            const FVector Extent = FMath::Lerp(From.Extent, Current.Extent, Alpha);
            const FCollisionShape Shape = Current.bSphere ? FCollisionShape::MakeSphere(Extent.X) : FCollisionShape::MakeBox(Extent);
            TArray<FHitResult> Swept;
            GetWorld()->SweepMultiByObjectType(Swept, Last, Point, Rotation, Objects, Shape, Params);
            // Filter against the sampled origin, not the end of a fast frame.
            const auto BehindRush = [&](const AActor* Target)
            {
                return Row.WeaponType == EDDWeaponType::ChargeShield && Target
                    && FVector::DotProduct(Target->GetActorLocation() - Last, Rotation.GetAxisX()) <= -Extent.X;
            };
            if (Row.WeaponType == EDDWeaponType::ChargeShield)
            {
                Swept.RemoveAll([&](const FHitResult& Hit) { return BehindRush(Hit.GetActor()); });
            }
            OutHits.Append(Swept);
            // Explicit overlaps include enemies already touching the weapon/fist at attack activation.
            TArray<FOverlapResult> Overlaps;
            GetWorld()->OverlapMultiByObjectType(Overlaps, Point, Rotation, Objects, Shape, Params);
            for (const FOverlapResult& Overlap : Overlaps)
            {
                if (AActor* Actor = Overlap.GetActor())
                {
                    if (BehindRush(Actor)) { continue; }
                    FHitResult Hit(Actor, Overlap.GetComponent(), Point, FVector::ZeroVector);
                    Hit.bStartPenetrating = true;
                    OutHits.Add(Hit);
                }
            }
            Last = Point;
        }
    }
}

void UWeaponHitDetectionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!Combat) { return; }
    Combat->UpdateSwingTrail();
    if (!GetOwner()->HasAuthority() || Combat->AttackData.Phase == EAttackState::Idle) { return; }
    const EAttackState Phase = Combat->AttackData.Phase;
    const FDDWeaponRow& Row = Combat->ActiveWeapon;
    const int32 ID = Combat->AttackData.AttackID;
    const bool bClosingFrame = Phase == EAttackState::Recovery
        && (Row.WeaponType == EDDWeaponType::Light || Row.WeaponType == EDDWeaponType::Heavy)
        && PreviousAttackID == ID && PreviousTime < Row.Windup + Row.ActiveTime;
    if ((Phase == EAttackState::Active || bClosingFrame) && Combat->CanMaintainAttack())
    {
        Combat->PerformHitCheck();
    }
    if (Phase == EAttackState::Recovery || Combat->AttackData.AttackID != ID) { ResetSamples(); return; }
    PreviousShapes = GetShapes();
    PreviousAttackID = ID;
    PreviousTime = Combat->ServerTime() - Combat->AttackData.ServerStartTime;
}
