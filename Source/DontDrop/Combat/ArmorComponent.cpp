#include "ArmorComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    bool DidArmorBreakChangeWeight(const FArmorSnapshot& Previous, const FArmorSnapshot& Current)
    {
        return !Previous.ArmorID.IsNone() && Previous.ArmorID == Current.ArmorID
            && Current.RemainingParts.Num() < Previous.RemainingParts.Num()
            && Current.CurrentWeight != Previous.CurrentWeight;
    }
}

UArmorComponent::UArmorComponent()
{
    SetIsReplicatedByDefault(true);
    if (FPackageName::DoesPackageExist(TEXT("/Game/CombatData/DT_Armor")))
    {
        ConstructorHelpers::FObjectFinder<UDataTable> Asset(TEXT("/Game/CombatData/DT_Armor.DT_Armor"));
        if (Asset.Succeeded()) { ArmorTable = Asset.Object; }
    }
}

void UArmorComponent::BeginPlay()
{
    Super::BeginPlay();
    if (!ArmorTable)
    {
        ArmorTable = NewObject<UDataTable>(this);
        ArmorTable->RowStruct = FDDArmorRow::StaticStruct();
        FDDArmorRow Light; Light.ArmorType = EDDArmorType::Light;
        Light.HelmetWeight = 5; Light.LegsWeight = 10; Light.ChestWeight = 15;
        ArmorTable->AddRow(TEXT("Light"), Light);
        ArmorTable->AddRow(TEXT("Medium"), FDDArmorRow());
        FDDArmorRow Heavy; Heavy.ArmorType = EDDArmorType::Heavy;
        Heavy.HelmetWeight = 15; Heavy.LegsWeight = 30; Heavy.ChestWeight = 45;
        ArmorTable->AddRow(TEXT("Heavy"), Heavy);
    }
    if (GetOwner()->HasAuthority()) { InitializeArmor(DefaultArmorID); }
}

void UArmorComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UArmorComponent, ReplicatedArmorState);
}

bool UArmorComponent::ValidateArmor(const FDDArmorRow& R)
{
    const float Values[] = { R.MaxDurability, R.HelmetBreakThreshold, R.LegsBreakThreshold,
        R.ChestBreakThreshold, R.HelmetWeight, R.LegsWeight, R.ChestWeight };
    for (float V : Values) { if (!FMath::IsFinite(V)) { return false; } }
    return R.MaxDurability > R.HelmetBreakThreshold && R.HelmetBreakThreshold > R.LegsBreakThreshold
        && R.LegsBreakThreshold > R.ChestBreakThreshold && R.ChestBreakThreshold == 0
        && R.HelmetWeight >= 0 && R.LegsWeight >= 0 && R.ChestWeight >= 0;
}

bool UArmorComponent::CanInitializeArmor(FName NewArmorID) const
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !ArmorTable
        || ArmorTable->GetRowStruct() != FDDArmorRow::StaticStruct()) { return false; }
    const FDDArmorRow* Row = ArmorTable->FindRow<FDDArmorRow>(NewArmorID, TEXT("Armor"), false);
    return Row && ValidateArmor(*Row);
}

bool UArmorComponent::InitializeArmor(FName NewArmorID)
{
    if (!CanInitializeArmor(NewArmorID)) { return false; }
    EquippedArmor = *ArmorTable->FindRow<FDDArmorRow>(NewArmorID, TEXT("Armor"));
    ArmorID = NewArmorID;
    MaxDurability = EquippedArmor.MaxDurability;
    HelmetBreakThreshold = EquippedArmor.HelmetBreakThreshold;
    LegArmorBreakThreshold = EquippedArmor.LegsBreakThreshold;
    ChestArmorBreakThreshold = EquippedArmor.ChestBreakThreshold;
    CurrentDurability = MaxDurability;
    RemainingParts = { EDDArmorPart::Helmet, EDDArmorPart::Legs, EDDArmorPart::Chest };
    BodyAccumulatedDamage = 0;
    RecalculateWeight();
    return true;
}

void UArmorComponent::ApplyDurabilityDamage(float Damage)
{
    const AActor* Owner = GetOwner();
    if (!Owner || !Owner->HasAuthority() || ArmorID.IsNone() || !FMath::IsFinite(Damage) || Damage <= 0.f)
    {
        return;
    }

    const float NewDurability = FMath::Max(0.f, CurrentDurability - Damage);
    const float AbsorbedDamage = CurrentDurability - NewDurability;
    BodyAccumulatedDamage += FMath::Max(0.f, Damage - AbsorbedDamage);
    CurrentDurability = NewDurability;
    const int32 PreviousPartCount = RemainingParts.Num();
    if (CurrentDurability <= HelmetBreakThreshold)
    {
        RemainingParts.Remove(EDDArmorPart::Helmet);
    }
    if (CurrentDurability <= LegArmorBreakThreshold)
    {
        RemainingParts.Remove(EDDArmorPart::Legs);
    }
    if (CurrentDurability <= ChestArmorBreakThreshold)
    {
        RemainingParts.Remove(EDDArmorPart::Chest);
    }

    if (RemainingParts.Num() != PreviousPartCount)
    {
        RecalculateWeight(); // Publishes durability, remaining parts and weight together.
    }
    else
    {
        PublishArmorState();
    }
}

void UArmorComponent::RecalculateWeight()
{
    if (!GetOwner()->HasAuthority()) { return; }
    CurrentWeight = 0;
    if (RemainingParts.Contains(EDDArmorPart::Helmet)) { CurrentWeight += EquippedArmor.HelmetWeight; }
    if (RemainingParts.Contains(EDDArmorPart::Legs)) { CurrentWeight += EquippedArmor.LegsWeight; }
    if (RemainingParts.Contains(EDDArmorPart::Chest)) { CurrentWeight += EquippedArmor.ChestWeight; }
    PublishArmorState();
}

FArmorSnapshot UArmorComponent::GetPreHitSnapshot() const
{
    FArmorSnapshot State;
    State.ArmorID = ArmorID;
    State.CurrentDurability = CurrentDurability;
    State.CurrentWeight = CurrentWeight;
    State.RemainingParts = RemainingParts;
    State.BodyAccumulatedDamage = BodyAccumulatedDamage;
    return State;
}

void UArmorComponent::PublishArmorState()
{
    const FArmorSnapshot NewState = GetPreHitSnapshot();
    const bool bNotify = DidArmorBreakChangeWeight(ReplicatedArmorState.State, NewState);
    ReplicatedArmorState.State = NewState;
    ReplicatedArmorState.Data = EquippedArmor;
    GetOwner()->ForceNetUpdate();
    if (bNotify)
    {
        OnArmorStateChanged.Broadcast(NewState);
    }
}

void UArmorComponent::OnRep_ArmorState()
{
    const FArmorSnapshot& State = ReplicatedArmorState.State;
    const bool bNotify = DidArmorBreakChangeWeight(GetPreHitSnapshot(), State);
    EquippedArmor = ReplicatedArmorState.Data;
    ArmorID = State.ArmorID;
    MaxDurability = EquippedArmor.MaxDurability;
    CurrentDurability = State.CurrentDurability;
    HelmetBreakThreshold = EquippedArmor.HelmetBreakThreshold;
    LegArmorBreakThreshold = EquippedArmor.LegsBreakThreshold;
    ChestArmorBreakThreshold = EquippedArmor.ChestBreakThreshold;
    CurrentWeight = State.CurrentWeight;
    RemainingParts = State.RemainingParts;
    BodyAccumulatedDamage = State.BodyAccumulatedDamage;
    if (bNotify)
    {
        OnArmorStateChanged.Broadcast(State);
    }
}

void UArmorComponent::ResetForRound()
{
    if (GetOwner()->HasAuthority() && !ArmorID.IsNone()) { InitializeArmor(ArmorID); }
}
