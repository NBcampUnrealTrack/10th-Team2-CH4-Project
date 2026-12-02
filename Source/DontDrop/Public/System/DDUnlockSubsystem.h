#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "DDUnlockSubsystem.generated.h"

class ADontDropPlayerController;
class APlayerController;
class UDDUnlockSaveGame;

UENUM(BlueprintType)
enum class EDDCosmeticSlot : uint8
{
    Cape,
    Hat
};

UENUM(BlueprintType)
enum class EDDUnlockStat : uint8
{
    Kills,
    Wins
};

USTRUCT(BlueprintType)
struct FDDCosmeticUnlockRule
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Unlocks")
    FName ItemId;

    UPROPERTY(BlueprintReadOnly, Category = "Unlocks")
    EDDCosmeticSlot Slot = EDDCosmeticSlot::Cape;

    UPROPERTY(BlueprintReadOnly, Category = "Unlocks")
    EDDUnlockStat Stat = EDDUnlockStat::Kills;

    UPROPERTY(BlueprintReadOnly, Category = "Unlocks")
    int32 RequiredCount = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDDUnlockProfileChanged);

UCLASS(BlueprintType)
class DONTDROP_API UDDUnlockSubsystem : public ULocalPlayerSubsystem
{
    GENERATED_BODY()

public:
    static int32 GetRequiredWeaponWins(FName WeaponId);
    static bool CanSelectWeapon(const APlayerController* Player, FName WeaponId);

    UFUNCTION(BlueprintPure, Category = "DD|Unlocks")
    TArray<FDDCosmeticUnlockRule> GetUnlockRules() const;

    UFUNCTION(BlueprintPure, Category = "DD|Unlocks")
    int32 GetProgress(EDDUnlockStat Stat);

    UFUNCTION(BlueprintPure, Category = "DD|Unlocks")
    bool IsCosmeticUnlocked(FName ItemId);

    UFUNCTION(BlueprintPure, Category = "DD|Unlocks")
    FName GetEquippedCosmetic(EDDCosmeticSlot Slot);

    // NAME_None removes the cosmetic in the given slot.
    UFUNCTION(BlueprintCallable, Category = "DD|Unlocks")
    bool SetEquippedCosmetic(EDDCosmeticSlot Slot, FName ItemId);

    UPROPERTY(BlueprintAssignable, Category = "DD|Unlocks")
    FDDUnlockProfileChanged OnUnlockProfileChanged;

private:
    friend class ADontDropPlayerController;

    void RecordMatchResult(const FGuid& MatchId, int32 Kills, bool bWon);
    UDDUnlockSaveGame* GetProfile();
    bool CommitProfile(UDDUnlockSaveGame* Updated);
    bool IsPIE() const;

    UPROPERTY(Transient)
    TObjectPtr<UDDUnlockSaveGame> Profile;

    bool bLoadAttempted = false;
};
