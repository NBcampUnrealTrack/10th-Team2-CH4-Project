#include "KnockbackComponent.h"
#include "CombatComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UKnockbackComponent::UKnockbackComponent() { SetIsReplicatedByDefault(true); }

FVector UKnockbackComponent::CalculateKnockbackDirection(FVector SourceLocation) const
{
    if (!GetOwner() || SourceLocation.ContainsNaN()) { return FVector::ZeroVector; }
    FVector Direction = (GetOwner()->GetActorLocation() - SourceLocation).GetSafeNormal2D();
    return Direction.IsNearlyZero() ? GetOwner()->GetActorForwardVector().GetSafeNormal2D() : Direction;
}

bool UKnockbackComponent::ApplyKnockback(FVector Direction, float HorizontalSpeed, float VerticalSpeed)
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    const UCombatComponent* Combat = Character ? Character->FindComponentByClass<UCombatComponent>() : nullptr;
    if (!Character || !Character->HasAuthority() || !Combat || !Combat->CanReceiveKnockback()
        || Direction.ContainsNaN() || !FMath::IsFinite(HorizontalSpeed) || !FMath::IsFinite(VerticalSpeed)
        || HorizontalSpeed < 0 || VerticalSpeed < 0) { return false; }
    FVector PlanarDirection = Direction.GetSafeNormal2D();
    if (PlanarDirection.IsNearlyZero()) { PlanarDirection = Character->GetActorForwardVector().GetSafeNormal2D(); }
    const FVector Velocity = PlanarDirection * HorizontalSpeed + FVector(0, 0, VerticalSpeed);
    Character->LaunchCharacter(Velocity, true, true);
    MulticastKnockbackFeedback(Velocity);
    return true;
}

void UKnockbackComponent::MulticastKnockbackFeedback_Implementation(FVector Velocity)
{
    OnKnockbackApplied.Broadcast(Velocity);
}
