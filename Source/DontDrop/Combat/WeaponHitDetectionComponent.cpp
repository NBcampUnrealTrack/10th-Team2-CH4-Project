#include "WeaponHitDetectionComponent.h"
#include "CombatComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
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
    SetComponentTickEnabled(GetOwner()->HasAuthority());
}

void UWeaponHitDetectionComponent::ResetSamples()
{
    PreviousShapes.Reset();
    PreviousAttackID = INDEX_NONE;
    bPreviousActive = false;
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
        for (int32 Index = 0; Index < Combat->UnarmedHitBones.Num(); ++Index)
        {
            const FName Bone = Combat->UnarmedHitBones[Index];
            if (!Body->DoesSocketExist(Bone)) { continue; }
            const float Radius = Combat->UnarmedHitRadius * Body->GetComponentScale().GetAbsMax();
            Shapes.Add(Index, {FTransform(Body->GetSocketLocation(Bone)), FVector(FMath::Max(1.f, Radius)), true});
        }
    }
    else if (const UStaticMeshComponent* Mesh = Combat->EquippedWeaponMesh)
    {
        if (Mesh->GetStaticMesh())
        {
            const FBox Bounds = Mesh->GetStaticMesh()->GetBoundingBox();
            const FTransform Transform = Mesh->GetComponentTransform();
            const FVector Extent = Bounds.GetExtent() * Transform.GetScale3D().GetAbs()
                + FVector(FMath::Max(0.f, Combat->MeshHitPadding));
            Shapes.Add(0, {FTransform(Transform.GetRotation(), Transform.TransformPosition(Bounds.GetCenter())),
                Extent.ComponentMax(FVector(1.f)), false});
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
    for (const auto& Entry : GetShapes())
    {
        const FShape& Current = Entry.Value;
        const FShape* Previous = bPreviousActive && PreviousAttackID == Combat->AttackData.AttackID
            ? PreviousShapes.Find(Entry.Key) : nullptr;
        const FShape& From = Previous ? *Previous : Current;
        const float Angle = FMath::RadiansToDegrees(From.Transform.GetRotation().AngularDistance(Current.Transform.GetRotation()));
        const float Distance = FVector::Distance(From.Transform.GetLocation(), Current.Transform.GetLocation());
        const float Step = FMath::Max(2.f, Current.Extent.GetMin() * 0.5f);
        const int32 Steps = FMath::Clamp(FMath::CeilToInt(FMath::Max(Angle / 10.f, Distance / Step)), 1, 128);
        FVector Last = From.Transform.GetLocation();
        for (int32 Index = 0; Index <= Steps; ++Index)
        {
            const float Alpha = float(Index) / Steps;
            const FVector Point = FMath::Lerp(From.Transform.GetLocation(), Current.Transform.GetLocation(), Alpha);
            const FQuat Rotation = FQuat::Slerp(From.Transform.GetRotation(), Current.Transform.GetRotation(), Alpha);
            const FVector Extent = FMath::Lerp(From.Extent, Current.Extent, Alpha);
            const FCollisionShape Shape = Current.bSphere ? FCollisionShape::MakeSphere(Extent.X) : FCollisionShape::MakeBox(Extent);
            TArray<FHitResult> Swept;
            GetWorld()->SweepMultiByObjectType(Swept, Last, Point, Rotation, Objects, Shape, Params);
            OutHits.Append(Swept);
            // Explicit overlaps include enemies already touching the weapon/fist at attack activation.
            TArray<FOverlapResult> Overlaps;
            GetWorld()->OverlapMultiByObjectType(Overlaps, Point, Rotation, Objects, Shape, Params);
            for (const FOverlapResult& Overlap : Overlaps)
            {
                if (AActor* Actor = Overlap.GetActor())
                {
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
    if (!Combat || !GetOwner()->HasAuthority()) { return; }
    if (Combat->AttackData.Phase == EAttackState::Active && Combat->CanMaintainAttack()) { Combat->PerformHitCheck(); }
    PreviousShapes = GetShapes();
    PreviousAttackID = Combat->AttackData.AttackID;
    bPreviousActive = Combat->AttackData.Phase == EAttackState::Active;
}
