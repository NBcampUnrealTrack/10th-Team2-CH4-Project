#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "KnockbackComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKnockbackApplied, FVector, Velocity);

/** D-03 basic fixed knockback only. Weight/body-damage scaling is deferred. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class DONTDROP_API UKnockbackComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UKnockbackComponent();
    UPROPERTY(BlueprintAssignable, Category="Combat") FKnockbackApplied OnKnockbackApplied;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") bool ApplyKnockback(FVector Direction, float HorizontalSpeed, float VerticalSpeed);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") FVector CalculateKnockbackDirection(FVector SourceLocation) const;
protected:
    UFUNCTION(NetMulticast, Unreliable) void MulticastKnockbackFeedback(FVector Velocity);
};
