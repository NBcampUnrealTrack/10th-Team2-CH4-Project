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
    Wins,
    MatchesPlayed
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
#if !UE_BUILD_SHIPPING
    static void SetDebugProgressFromConsole(const TArray<FString>& Args, UWorld* World);
#endif

    static int32 GetRequiredWeaponMatches(FName WeaponId);
    static bool CanSelectWeapon(const APlayerController* Player, FName WeaponId);
    static int32 GetRequiredFaceKills(int32 FaceIndex);
    static int32 GetRequiredHelmetWins(int32 HelmetIndex);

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

#if !UE_BUILD_SHIPPING
    struct FDebugProgress
    {
        int32 Kills = 0;
        int32 MatchesPlayed = 0;
        int32 Wins = 0;
    };

    TOptional<FDebugProgress> DebugProgress;
#endif
};
