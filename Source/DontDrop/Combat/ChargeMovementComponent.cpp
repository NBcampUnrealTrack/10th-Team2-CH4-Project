#include "ChargeMovementComponent.h"
#include "CombatComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

namespace
{
    constexpr float ChargeViewBlendDuration = 0.25f;
}

UChargeMovementComponent::UChargeMovementComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UChargeMovementComponent::BeginPlay()
{
    Super::BeginPlay();
    Character = Cast<ACharacter>(GetOwner());
    Combat = GetOwner()->FindComponentByClass<UCombatComponent>();
    if (!Character || !Combat) { SetComponentTickEnabled(false); return; }
    AddTickPrerequisiteComponent(Combat);
    Character->GetCharacterMovement()->AddTickPrerequisiteComponent(this);
    Combat->OnAttackStateChanged.AddUniqueDynamic(this, &UChargeMovementComponent::HandleAttackStateChanged);
    UpdateChargeMovement(0.f);
}

void UChargeMovementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (Combat) { Combat->OnAttackStateChanged.RemoveDynamic(this, &UChargeMovementComponent::HandleAttackStateChanged); }
    if (Character) { Character->GetCharacterMovement()->RemoveTickPrerequisiteComponent(this); }
    OnMovementStateChanged.Clear();
    Super::EndPlay(EndPlayReason);
}

bool UChargeMovementComponent::IsCharging() const { return Combat && Combat->IsShieldCharging(); }

float UChargeMovementComponent::GetViewYawOffset() const
{
    const float Remaining = ViewBlendTimeRemaining / ChargeViewBlendDuration;
    return ViewYawStartOffset * FMath::SmoothStep(0.f, 1.f, Remaining);
}

bool UChargeMovementComponent::HandleMovementInput(float Right)
{
    if (!IsCharging()) { return false; }
    Steering = FMath::Clamp(Right, -1.f, 1.f);
    return true;
}

void UChargeMovementComponent::StopSteering() { Steering = 0.f; }

void UChargeMovementComponent::ApplyMovementModifiers() const
{
    if (!Character || !IsCharging()) { return; }
    UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
    const FDDWeaponRow Weapon = Combat->GetWeaponData();
    Movement->MaxWalkSpeed *= FMath::Clamp(Weapon.ChargeSpeedMultiplier, 1.f, 3.f);
    Movement->MaxAcceleration *= FMath::Clamp(Weapon.ChargeAccelerationMultiplier, 1.f, 3.f);
    Movement->bOrientRotationToMovement = false;
    Movement->bUseControllerDesiredRotation = true;
}

void UChargeMovementComponent::HandleAttackStateChanged(const FDDAttackState& State)
{
    UpdateChargeMovement(0.f);
}

void UChargeMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    ViewBlendTimeRemaining = FMath::Max(0.f, ViewBlendTimeRemaining - DeltaTime);
    UpdateChargeMovement(DeltaTime);
}

void UChargeMovementComponent::UpdateChargeMovement(float DeltaTime)
{
    if (!Character || !Combat) { return; }
    const bool bCharging = IsCharging();
    const int32 CurrentID = Combat->GetAttackState().AttackID;
    AController* Controller = Character->GetController();
    if (bCharging != bMovementApplied || (bCharging && CurrentID != MovementAttackID))
    {
        bMovementApplied = bCharging;
        MovementAttackID = CurrentID;
        Steering = 0.f;
        if (bCharging && Controller)
        {
            const double PreviousViewYaw = Character->GetViewRotation().Yaw;
            CameraRotation = Controller->GetControlRotation();
            CameraRotation.Yaw = Combat->GetAttackState().SwingYaw;
            CameraRotation.Roll = 0.f;
            if (Character->IsLocallyControlled())
            {
                // Apply control yaw immediately while blending the local view.
                ViewYawStartOffset = FMath::FindDeltaAngleDegrees(CameraRotation.Yaw, PreviousViewYaw);
                ViewBlendTimeRemaining = ChargeViewBlendDuration;
            }
        }
        OnMovementStateChanged.Broadcast();
    }
    if (!bCharging || !Controller || !Character->IsLocallyControlled()) { return; }
    CameraRotation.Yaw = FRotator::NormalizeAxis(CameraRotation.Yaw
        + Steering * FMath::Clamp(Combat->GetWeaponData().ChargeTurnRate, 0.f, 180.f) * DeltaTime);
    Controller->SetControlRotation(CameraRotation);
    // Preserve CharacterMovement collision handling and network movement prediction.
    if (!Character->IsMoveInputIgnored() && Combat->GetAttackState().Phase == EAttackState::Active)
    {
        Character->AddMovementInput(FRotator(0.f, CameraRotation.Yaw, 0.f).Vector(), 1.f);
    }
}
