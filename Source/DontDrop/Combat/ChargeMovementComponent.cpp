#include "ChargeMovementComponent.h"
#include "CombatComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

namespace
{
    constexpr float ChargeViewBlendDuration = 0.25f;
    // Input scales both the speed cap and acceleration, so the body continues
    // accelerating after the input reaches full strength.
    constexpr float ChargeRampDuration = .7f;
    constexpr float ReleaseCoastDuration = 0.4f;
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
    if (!Character) { return; }
    UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
    if (!IsCharging())
    {
        // Restore the normal speed cap immediately but let excess speed bleed
        // off through CharacterMovement braking, even with forward held.
        if (CoastTimeRemaining > 0.f && !Combat->IsBlocking())
        {
            Movement->GroundFriction *= .2f;
            Movement->BrakingDecelerationWalking *= .35f;
        }
        return;
    }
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
    const FDDAttackState State = Combat->GetAttackState();
    UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
    AController* Controller = Character->GetController();
    if (bCharging != bMovementApplied || (bCharging && State.AttackID != MovementAttackID))
    {
        bMovementApplied = bCharging;
        MovementAttackID = State.AttackID;
        Steering = 0.f;
        DriveTime = 0.f;
        CoastTimeRemaining = !bCharging && State.bChargeReleased && Movement->IsMovingOnGround()
            && Movement->Velocity.SizeSquared2D() > 1. ? ReleaseCoastDuration : 0.f;
        OnMovementStateChanged.Broadcast();
        // Do not mix a stale regular movement input with the rush, or vice versa.
        if (Character->IsLocallyControlled()) { Character->ConsumeMovementInputVector(); }
        if (bCharging)
        {
            ChargeYaw = State.SwingYaw;
            // Apply the entry slowdown only once, even when phase or armor changes.
            if (Character->HasAuthority() || Character->IsLocallyControlled())
            {
                Movement->Velocity.X *= .5;
                Movement->Velocity.Y *= .5;
                InitialDrive = FMath::Clamp(float(Movement->Velocity.Size2D()) / FMath::Max(1.f, Movement->MaxWalkSpeed), 0.f, 1.f);
            }
            if (Controller && Character->IsLocallyControlled())
            {
                ViewYawStartOffset = FMath::FindDeltaAngleDegrees(double(ChargeYaw), Character->GetViewRotation().Yaw);
                ViewBlendTimeRemaining = ChargeViewBlendDuration;
            }
        }
    }
    if (CoastTimeRemaining > 0.f)
    {
        CoastTimeRemaining -= DeltaTime;
        if (CoastTimeRemaining <= 0.f || !State.bChargeReleased || Combat->IsBlocking()
            || Combat->GetWeaponData().WeaponType != EDDWeaponType::ChargeShield
            || !Movement->IsMovingOnGround() || Movement->Velocity.SizeSquared2D() <= 1.)
        {
            CoastTimeRemaining = 0.f;
            OnMovementStateChanged.Broadcast();
        }
    }
    if (!bCharging || !Controller || !Character->IsLocallyControlled()) { return; }
    ChargeYaw = FRotator::NormalizeAxis(ChargeYaw
        + Steering * FMath::Clamp(Combat->GetWeaponData().ChargeTurnRate, 0.f, 180.f) * DeltaTime);
    Controller->SetControlRotation(FRotator(Controller->GetControlRotation().Pitch, ChargeYaw, 0.));
    // Analog input carries the ramp through CharacterMovement's saved moves.
    // State notifications (zero delta) must not inject a second input.
    if (DeltaTime > 0.f && !Character->IsMoveInputIgnored())
    {
        if (State.Phase == EAttackState::Active)
        {
            DriveTime = FMath::Min(DriveTime + DeltaTime, ChargeRampDuration);
        }
        const float Drive = FMath::Lerp(InitialDrive, 1.f, FMath::SmoothStep(0.f, ChargeRampDuration, DriveTime));
        Character->AddMovementInput(FRotator(0.f, ChargeYaw, 0.f).Vector(), Drive);
    }
}
