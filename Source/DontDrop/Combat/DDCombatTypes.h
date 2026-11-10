#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Animation/AnimMontage.h"
#include "DDCombatTypes.generated.h"

UENUM(BlueprintType)
enum class EDDWeaponType : uint8 { Light, Heavy, Spin };

UENUM(BlueprintType)
enum class EDDArmorType : uint8 { Light, Medium, Heavy, Unarmored };

UENUM(BlueprintType)
enum class EDDArmorPart : uint8 { Helmet, Legs, Chest };

UENUM(BlueprintType)
enum class EAttackState : uint8 { Idle, Windup, Active, Recovery };

// All times are seconds, distances are cm, and knockback is velocity in cm/s.
USTRUCT(BlueprintType)
struct DONTDROP_API FDDWeaponRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") EDDWeaponType WeaponType = EDDWeaponType::Light;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Windup = 0.15f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float ActiveTime = 0.12f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Recovery = 0.35f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float AttackInterval = 0.65f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Range = 140.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float Radius = 45.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float TraceHeight = 35.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float HorizontalKnockback = 1000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float VerticalKnockback = 250.f;
    // Retained for existing weapon DataTable rows.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") float BaseKnockbackMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") TObjectPtr<UAnimMontage> AttackMontage = nullptr;
};

// Armor durability thresholds and weight contribution of each equipped part.
USTRUCT(BlueprintType)
struct DONTDROP_API FDDArmorRow : public FTableRowBase
{
    GENERATED_BODY()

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
};
