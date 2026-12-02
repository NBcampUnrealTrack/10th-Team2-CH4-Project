#include "System/DDUnlockSubsystem.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "System/DDUnlockSaveGame.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDUnlocks, Log, All);

namespace
{
    const FString SaveSlot = TEXT("DDUnlockProfile");
    constexpr int32 SaveUserIndex = 0;

    const TArray<FDDCosmeticUnlockRule>& GetRules()
    {
        static const TArray<FDDCosmeticUnlockRule> Rules = {
            { TEXT("Cape_Bronze"), EDDCosmeticSlot::Cape, EDDUnlockStat::Kills, 10 },
            { TEXT("Cape_Silver"), EDDCosmeticSlot::Cape, EDDUnlockStat::Kills, 20 },
            { TEXT("Cape_Gold"), EDDCosmeticSlot::Cape, EDDUnlockStat::Kills, 30 },
            { TEXT("Hat_TopHat"), EDDCosmeticSlot::Hat, EDDUnlockStat::Wins, 3 },
            { TEXT("Hat_Santa"), EDDCosmeticSlot::Hat, EDDUnlockStat::Wins, 5 },
            { TEXT("Hat_Crown"), EDDCosmeticSlot::Hat, EDDUnlockStat::Wins, 10 },
        };
        return Rules;
    }

    const FDDCosmeticUnlockRule* FindRule(FName ItemId)
    {
        return GetRules().FindByPredicate([ItemId](const FDDCosmeticUnlockRule& Rule)
        {
            return Rule.ItemId == ItemId;
        });
    }
}

int32 UDDUnlockSubsystem::GetRequiredWeaponWins(FName WeaponId)
{
    static const TMap<FName, int32> RequiredWins = {
        { TEXT("Bat"), 0 },
        { TEXT("WoodHammer"), 1 },
        { TEXT("ToyHammer"), 3 },
        { TEXT("Unarmed"), 5 },
        { TEXT("ChargeShield"), 10 },
        { TEXT("TerrainHammer"), 15 },
        { TEXT("Glove"), 20 },
    };

    const int32* Wins = RequiredWins.Find(WeaponId);
    return Wins ? *Wins : INDEX_NONE;
}

bool UDDUnlockSubsystem::CanSelectWeapon(const APlayerController* Player, FName WeaponId)
{
    const int32 RequiredWins = GetRequiredWeaponWins(WeaponId);
    if (RequiredWins == INDEX_NONE) return false;
    if (RequiredWins == 0) return true;

    UDDUnlockSubsystem* Unlocks = ULocalPlayer::GetSubsystem<UDDUnlockSubsystem>(
        Player ? Player->GetLocalPlayer() : nullptr);
    return Unlocks && Unlocks->GetProgress(EDDUnlockStat::Wins) >= RequiredWins;
}

TArray<FDDCosmeticUnlockRule> UDDUnlockSubsystem::GetUnlockRules() const
{
    return GetRules();
}

int32 UDDUnlockSubsystem::GetProgress(EDDUnlockStat Stat)
{
    const UDDUnlockSaveGame* Save = GetProfile();
    if (!Save) return 0;

    switch (Stat)
    {
    case EDDUnlockStat::Kills: return Save->LifetimeKills;
    case EDDUnlockStat::Wins: return Save->LifetimeWins;
    default: return 0;
    }
}

bool UDDUnlockSubsystem::IsCosmeticUnlocked(FName ItemId)
{
    const FDDCosmeticUnlockRule* Rule = FindRule(ItemId);
    return Rule && GetProgress(Rule->Stat) >= Rule->RequiredCount;
}

FName UDDUnlockSubsystem::GetEquippedCosmetic(EDDCosmeticSlot Slot)
{
    const UDDUnlockSaveGame* Save = GetProfile();
    if (!Save) return NAME_None;

    switch (Slot)
    {
    case EDDCosmeticSlot::Cape: return Save->EquippedCapeId;
    case EDDCosmeticSlot::Hat: return Save->EquippedHatId;
    default: return NAME_None;
    }
}

bool UDDUnlockSubsystem::SetEquippedCosmetic(EDDCosmeticSlot Slot, FName ItemId)
{
    if (Slot != EDDCosmeticSlot::Cape && Slot != EDDCosmeticSlot::Hat) return false;
    if (!ItemId.IsNone())
    {
        const FDDCosmeticUnlockRule* Rule = FindRule(ItemId);
        if (!Rule || Rule->Slot != Slot || GetProgress(Rule->Stat) < Rule->RequiredCount) return false;
    }

    UDDUnlockSaveGame* Save = GetProfile();
    if (!Save) return false;
    if (GetEquippedCosmetic(Slot) == ItemId) return true;

    UDDUnlockSaveGame* Updated = DuplicateObject(Save, this, MakeUniqueObjectName(this, UDDUnlockSaveGame::StaticClass()));
    FName& EquippedId = Slot == EDDCosmeticSlot::Cape ? Updated->EquippedCapeId : Updated->EquippedHatId;
    EquippedId = ItemId;
    return CommitProfile(Updated);
}

void UDDUnlockSubsystem::RecordMatchResult(const FGuid& MatchId, int32 Kills, bool bWon)
{
    if (!MatchId.IsValid() || Kills < 0 || (Kills == 0 && !bWon)) return;

    UDDUnlockSaveGame* Save = GetProfile();
    if (!Save || Save->RecordedMatchIds.Contains(MatchId)) return;

    UDDUnlockSaveGame* Updated = DuplicateObject(Save, this, MakeUniqueObjectName(this, UDDUnlockSaveGame::StaticClass()));
    Updated->LifetimeKills = static_cast<int32>(FMath::Min<int64>(static_cast<int64>(Save->LifetimeKills) + Kills, MAX_int32));
    if (bWon && Updated->LifetimeWins < MAX_int32) ++Updated->LifetimeWins;
    Updated->RecordedMatchIds.Add(MatchId);
    CommitProfile(Updated);
}

UDDUnlockSaveGame* UDDUnlockSubsystem::GetProfile()
{
    if (!bLoadAttempted)
    {
        bLoadAttempted = true;
        if (!IsPIE() && UGameplayStatics::DoesSaveGameExist(SaveSlot, SaveUserIndex))
        {
            Profile = Cast<UDDUnlockSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, SaveUserIndex));
            if (!Profile) UE_LOG(LogDDUnlocks, Error, TEXT("Could not load the unlock profile."));
        }
        else
        {
            Profile = NewObject<UDDUnlockSaveGame>(this);
        }
    }
    return Profile;
}

bool UDDUnlockSubsystem::CommitProfile(UDDUnlockSaveGame* Updated)
{
    if (!IsPIE() && !UGameplayStatics::SaveGameToSlot(Updated, SaveSlot, SaveUserIndex))
    {
        UE_LOG(LogDDUnlocks, Error, TEXT("Could not save the unlock profile."));
        return false;
    }

    Profile = Updated;
    OnUnlockProfileChanged.Broadcast();
    return true;
}

bool UDDUnlockSubsystem::IsPIE() const
{
    const ULocalPlayer* LocalPlayer = GetLocalPlayer();
    const UWorld* World = LocalPlayer ? LocalPlayer->GetWorld() : nullptr;
    return World && World->WorldType == EWorldType::PIE;
}
