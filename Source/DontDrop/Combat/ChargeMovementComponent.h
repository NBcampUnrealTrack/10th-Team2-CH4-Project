#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DDCombatTypes.h"
#include "ChargeMovementComponent.generated.h"

class ACharacter;
class UCombatComponent;

/** Shield rush movement, steering and camera control; combat owns replicated attack state. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class DONTDROP_API UChargeMovementComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UChargeMovementComponent();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    bool IsCharging() const;
    float GetViewYawOffset() const;
    bool HandleMovementInput(float Right);
    void StopSteering();
    // Apply after the character recomputes its weight/guard movement settings.
    void ApplyMovementModifiers() const;
    FSimpleMulticastDelegate OnMovementStateChanged;
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UFUNCTION() void HandleAttackStateChanged(const FDDAttackState& State);
    void UpdateChargeMovement(float DeltaTime);
    UPROPERTY(Transient) TObjectPtr<ACharacter> Character;
    UPROPERTY(Transient) TObjectPtr<UCombatComponent> Combat;
    float Steering = 0.f;
    float ChargeYaw = 0.f;
    float InitialDrive = 0.f;
    float DriveTime = 0.f;
    float CoastTimeRemaining = 0.f;
    float ViewYawStartOffset = 0.f;
    float ViewBlendTimeRemaining = 0.f;
    bool bMovementApplied = false;
    int32 MovementAttackID = INDEX_NONE;
};
