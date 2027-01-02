#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Engine/Texture2D.h"
#include "Curves/CurveFloat.h"
#include "DDCombatTypes.generated.h"

class USoundBase;
class UMaterialInterface;

UENUM(BlueprintType)
enum class EDDWeaponType : uint8 { Light, Heavy, Spin, Unarmed, ChargeShield, TerrainHammer };

UENUM(BlueprintType)
enum class EDDArmorType : uint8 { Light, Medium, Heavy, Unarmored };

UENUM(BlueprintType)
enum class EDDArmorPart : uint8 { Helmet, Legs, Chest };

UENUM(BlueprintType)
enum class EAttackState : uint8 { Idle, Windup, Active, Recovery };

// Curve X = actual durability lost / ReferenceDamage; Y = hit VFX size multiplier.
USTRUCT(BlueprintType)
struct DONTDROP_API FDDHitEffectScaleSettings
{
    GENERATED_BODY()
    FDDHitEffectScaleSettings()
    {
        FRichCurve* Curve = DamageScaleCurve.GetRichCurve();
        Curve->AddKey(0.f, .6f);
        Curve->AddKey(.2f, .6f);
        Curve->AddKey(1.f, 1.f);
        Curve->AddKey(2.f, 1.4f);
        Curve->AddKey(3.f, 1.7f);
    }
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.01")) float ReferenceDamage = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.01")) float MinScale = .6f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.01")) float MaxScale = 1.7f;
    // 1 disables optional armor-break emphasis; final size remains clamped.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1.0")) float ArmorBreakMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FRuntimeFloatCurve DamageScaleCurve;
    float Evaluate(float DurabilityLost, bool bArmorPartBroken = false) const
    {
        const float Low = FMath::IsFinite(MinScale) ? FMath::Max(.01f, MinScale) : .6f;
        const float High = FMath::IsFinite(MaxScale) ? FMath::Max(Low, MaxScale) : FMath::Max(Low, 1.7f);
        const float Reference = FMath::IsFinite(ReferenceDamage) ? FMath::Max(.01f, ReferenceDamage) : 100.f;
        const float Damage = FMath::IsFinite(DurabilityLost) ? FMath::Max(0.f, DurabilityLost) : 0.f;
        float Scale = DamageScaleCurve.GetRichCurveConst()->Eval(Damage / Reference, 1.f);
        if (bArmorPartBroken && FMath::IsFinite(ArmorBreakMultiplier)) Scale *= FMath::Max(1.f, ArmorBreakMultiplier);
        return FMath::IsFinite(Scale) ? FMath::Clamp(Scale, Low, High) : Low;
    }
};

// Row name matches the weapon ID. Keep tuning rows out of the equipment cards.
USTRUCT(BlueprintType)
struct DONTDROP_API FDDWeaponCooldownRow : public FTableRowBase
{
    GENERATED_BODY()

    /** Seconds from releasing the terrain hammer until it can be charged again. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat", meta=(ClampMin="0", Units="s"))
    float CooldownSeconds = 3.f;
};

// All times are seconds, distances are cm, and knockback is velocity in cm/s.
USTRUCT(BlueprintType)
struct DONTDROP_API FDDWeaponRow : public FTableRowBase
{
    GENERATED_BODY()

    // UI button label and image; gameplay identifiers remain the DataTable row names.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI") TObjectPtr<UTexture2D> Icon = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") EDDWeaponType WeaponType = EDDWeaponType::Light;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Windup = 0.15f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float ActiveTime = 0.12f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Recovery = 0.35f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float AttackInterval = 0.65f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Range = 150.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Radius = 45.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float TraceHeight = 35.f;
    // Optional target-center limits for clips authored to the legacy reach/arc.
    // Contact with the actual weapon/fist is still mandatory.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Swing") bool bConstrainMeshHitsToAttackBounds = false;
    // Scale around the existing grip and tip the shaft toward the extended glove.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation", meta=(ClampMin="0.1")) float WeaponMeshScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation", meta=(Units="deg")) float GripTiltDegrees = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation", meta=(Units="deg")) float GripRollDegrees = 0.f;
    // Portion of the mesh height occupied by the hammer head. Zero uses one box.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Swing", meta=(ClampMin="0", ClampMax="1")) float HammerHeadFraction = 0.f;
    // A complete loop contains one right and one left strike, separated by AttackInterval.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation") bool bAlternatingPunches = false;
    // Total horizontal sector centered on the character facing.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Swing", meta=(ClampMin="1", ClampMax="180", Units="deg")) float AttackArcDegrees = 90.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Swing", meta=(ClampMin="1", Units="cm")) float TrailWidth = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Swing") FLinearColor TrailColor = FLinearColor::White;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Swing", meta=(ClampMin="2", ClampMax="12")) int32 TrailLineCount = 4;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Swing", meta=(ClampMin="0.1", Units="cm")) float TrailLineWidth = 2.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Swing", meta=(ClampMin="0.01", Units="s")) float TrailLifetime = 0.18f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float HorizontalKnockback = 1000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float VerticalKnockback = 250.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Audio") TObjectPtr<USoundBase> HitSound = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Audio", meta=(ClampMin="0", ClampMax="2")) float HitSoundVolume = 0.8f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Audio", meta=(ClampMin="0.25", ClampMax="4")) float HitSoundPitch = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Audio") TObjectPtr<USoundBase> SwingSound = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Audio", meta=(ClampMin="0", ClampMax="2")) float SwingSoundVolume = 0.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Audio", meta=(ClampMin="0.25", ClampMax="4")) float SwingSoundPitch = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Audio", meta=(ClampMin="0.1", Units="s")) float SpinSwingSoundInterval = 0.35f;
    // Held spins and punches speed up from 1x to this multiple. Hits and swing sounds follow the animation.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Hold", meta=(ClampMin="1", ClampMax="4")) float HoldMaxSpeedMultiplier = 2.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Hold", meta=(ClampMin="0.1", Units="s")) float HoldAccelerationTime = 2.f;
    // Legacy fallback for custom tables missing the Unarmed or WoodHammer reference row.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Charge", meta=(ClampMin="0")) float ChargeDamagePerSpeed = 0.05f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Charge", meta=(ClampMin="1", ClampMax="3")) float ChargeSpeedMultiplier = 2.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Charge", meta=(ClampMin="1", ClampMax="3")) float ChargeAccelerationMultiplier = 1.25f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Charge", meta=(ClampMin="0", ClampMax="180", Units="deg/s")) float ChargeTurnRate = 55.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Charge", meta=(ClampMin="0.1", Units="s")) float FullChargeTime = 2.f;
    // Retained for existing weapon DataTable rows.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float BaseKnockbackMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") TObjectPtr<UAnimMontage> AttackMontage = nullptr;
    // ABP에서 사용할 공격 시퀀스
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation") TObjectPtr<UAnimSequence> AttackAnimation = nullptr;

    // These depend only on time since the replicated attack start, so server hits
    // and the animation on every machine follow the same curve.
    bool SpeedsUpWhileHeld() const { return WeaponType == EDDWeaponType::Spin || WeaponType == EDDWeaponType::Unarmed; }
    double GetHeldSpeed(double Elapsed) const
    {
        return SpeedsUpWhileHeld() ? 1. + (HoldMaxSpeedMultiplier - 1.) * FMath::Clamp(Elapsed / HoldAccelerationTime, 0., 1.) : 1.;
    }
    // Clip seconds played after holding for Elapsed: the integral of GetHeldSpeed.
    double GetHeldClipTime(double Elapsed) const
    {
        const double Ramp = FMath::Min(Elapsed, double(HoldAccelerationTime));
        return Ramp * (1. + GetHeldSpeed(Ramp)) * .5 + (Elapsed - Ramp) * GetHeldSpeed(Elapsed);
    }
    // Inverse of GetHeldClipTime.
    double GetHeldElapsed(double ClipTime) const
    {
        const double Gain = SpeedsUpWhileHeld() ? HoldMaxSpeedMultiplier - 1. : 0.;
        if (Gain <= KINDA_SMALL_NUMBER) { return ClipTime; }
        const double RampClip = GetHeldClipTime(HoldAccelerationTime);
        return ClipTime >= RampClip ? HoldAccelerationTime + (ClipTime - RampClip) / HoldMaxSpeedMultiplier
            : (FMath::Sqrt(1. + 2. * Gain * ClipTime / HoldAccelerationTime) - 1.) * HoldAccelerationTime / Gain;
    }
};

// Armor durability thresholds and weight contribution of each equipped part.
USTRUCT(BlueprintType)
struct DONTDROP_API FDDArmorRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI") TObjectPtr<UTexture2D> Icon = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") EDDArmorType ArmorType = EDDArmorType::Medium;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float MaxDurability = 300.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float HelmetBreakThreshold = 200.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float LegsBreakThreshold = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float ChestBreakThreshold = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float HelmetWeight = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float LegsWeight = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float ChestWeight = 30.f;
    // Full horizontal guard arc centered on actor forward: 120 means +/-60 degrees.
    // 0 disables blocking hits; 360 blocks from every direction.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Defense", meta=(ClampMin="0.0", ClampMax="360.0", Units="deg"))
    float GuardAngleDegrees = 120.f;

    // 방어구 외형의 M_DD_Shell 슬롯을 교체할 머티리얼입니다. 비우면 메시의 원래 머티리얼을 사용합니다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance")
    TObjectPtr<UMaterialInterface> ShellMaterial = nullptr;

    // ArmorTint 벡터 파라미터가 있는 방어구 머티리얼에 ShellTint 색을 적용합니다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance")
    bool bApplyShellTint = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(EditCondition="bApplyShellTint"))
    FLinearColor ShellTint = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct DONTDROP_API FDDAttackState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Combat") int32 AttackID = 0;
    UPROPERTY(BlueprintReadOnly, Category="Combat") FName WeaponID = NAME_None;
    UPROPERTY(BlueprintReadOnly, Category="Combat") EAttackState Phase = EAttackState::Idle;
    UPROPERTY(BlueprintReadOnly, Category="Combat") double ServerStartTime = 0.0;
    UPROPERTY(BlueprintReadOnly, Category="Combat") float Duration = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Combat") float HorizontalKnockback = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Combat") float VerticalKnockback = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Combat") float SwingYaw = 0.f;
    // Only voluntary release carries momentum. Parry and elimination interrupt the rush.
    UPROPERTY() bool bChargeReleased = false;
};
