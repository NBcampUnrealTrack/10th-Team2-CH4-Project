#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "WeaponHitDetectionComponent.generated.h"

class UCombatComponent;

/** Samples after skeletal animation and movement, including on dedicated servers. */
UCLASS()
class DONTDROP_API UWeaponHitDetectionComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UWeaponHitDetectionComponent();
    void Initialize(UCombatComponent* InCombat);
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    void CollectHits(TArray<FHitResult>& OutHits) const;
    void ResetSamples();
private:
    struct FShape
    {
        FTransform Transform;
        FVector Extent;
        bool bSphere = false;
    };
    TMap<int32, FShape> GetShapes() const;
    TMap<int32, FShape> PreviousShapes;
    int32 PreviousAttackID = INDEX_NONE;
    bool bPreviousActive = false;
    UPROPERTY(Transient) TObjectPtr<UCombatComponent> Combat;
};
