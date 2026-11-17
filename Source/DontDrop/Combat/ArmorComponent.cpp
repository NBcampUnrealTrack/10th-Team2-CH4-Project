#include "ArmorComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FName UnarmoredID(TEXT("Unarmored"));

    FDDArmorRow MakeUnarmoredRow()
    {
        FDDArmorRow Row;
        Row.ArmorType = EDDArmorType::Unarmored;
        Row.MaxDurability = Row.HelmetBreakThreshold = Row.LegsBreakThreshold = Row.ChestBreakThreshold = 0.f;
        Row.HelmetWeight = Row.LegsWeight = Row.ChestWeight = 0.f;
        return Row;
    }

    bool DidArmorMovementWeightChange(const FArmorSnapshot& Previous, const FArmorSnapshot& Current)
    {
        return !Previous.ArmorID.IsNone() && Previous.ArmorID == Current.ArmorID
            && (Current.RemainingParts.Num() < Previous.RemainingParts.Num()
                || (Current.RemainingParts.IsEmpty() && Previous.RemainingParts.IsEmpty()))
            && Current.CurrentWeight != Previous.CurrentWeight;
    }
}

#if !UE_BUILD_SHIPPING
static UArmorComponent* FindLocalServerArmor(UWorld* World)
{
    APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
    APawn* Pawn = Controller && Controller->IsLocalController() ? Controller->GetPawn() : nullptr;
    return Pawn && Pawn->HasAuthority() ? Pawn->FindComponentByClass<UArmorComponent>() : nullptr;
}

static FAutoConsoleCommandWithWorldAndArgs GDDArmorCommand(
    TEXT("Armor"),
    TEXT("Equip full-durability armor: Armor 1 (Light), 2 (Medium), 3 (Heavy). Listen server or standalone only."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        if (Args.Num() != 1 || (Args[0] != TEXT("1") && Args[0] != TEXT("2") && Args[0] != TEXT("3")))
        {
            UE_LOG(LogTemp, Warning, TEXT("Usage: Armor 1 (Light) | Armor 2 (Medium) | Armor 3 (Heavy)"));
            return;
        }
        UArmorComponent* Armor = FindLocalServerArmor(World);
        if (!Armor)
        {
            UE_LOG(LogTemp, Warning, TEXT("Armor requires a local pawn on the listen server or standalone."));
            return;
        }
        const FName IDs[] = { TEXT("Light"), TEXT("Medium"), TEXT("Heavy") };
        const FName ID = IDs[FCString::Atoi(*Args[0]) - 1];
        if (!Armor->InitializeArmor(ID))
        {
            UE_LOG(LogTemp, Warning, TEXT("Armor: cannot equip %s. Check the armor table."), *ID.ToString());
            return;
        }
        World->GetFirstPlayerController()->ClientMessage(FString::Printf(TEXT("Armor %s: %s (full durability)"), *Args[0], *ID.ToString()));
        UE_LOG(LogTemp, Display, TEXT("Armor %s: %s (full durability)"), *Args[0], *ID.ToString());
    }));

static FAutoConsoleCommandWithWorldAndArgs GDDWeightCommand(
    TEXT("Weight"),
    TEXT("Set the local server player's unarmored weight. Example: Weight 30"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        float Weight = 0.f;
        if (Args.Num() != 1 || !LexTryParseString(Weight, *Args[0]) || !FMath::IsFinite(Weight) || Weight < 0.f)
        {
            UE_LOG(LogTemp, Warning, TEXT("Usage: Weight <non-negative number>"));
            return;
        }

        UArmorComponent* Armor = FindLocalServerArmor(World);
        if (!Armor || !Armor->SetDebugUnarmoredWeight(Weight))
        {
            UE_LOG(LogTemp, Warning, TEXT("Weight requires an unarmored pawn on the listen server or standalone. Run Unarmored first."));
            return;
        }

        UE_LOG(LogTemp, Display, TEXT("Unarmored weight: %g"), Weight);
    }));

bool UArmorComponent::SetDebugUnarmoredWeight(float Weight)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || ArmorID.IsNone() || !RemainingParts.IsEmpty()
        || !FMath::IsFinite(Weight) || Weight < 0.f)
    {
        return false;
    }

    CurrentWeight = Weight;
    PublishArmorState();
    return true;
}

static FAutoConsoleCommandWithWorld GDDUnarmoredCommand(
    TEXT("Unarmored"),
    TEXT("Remove armor from the local server player's pawn until the round resets."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        UArmorComponent* Armor = FindLocalServerArmor(World);
        if (!Armor || Armor->ArmorID.IsNone())
        {
            UE_LOG(LogTemp, Warning, TEXT("Unarmored requires an initialized pawn on the listen server or standalone."));
            return;
        }

        Armor->ApplyDurabilityDamage(Armor->CurrentDurability);
        UE_LOG(LogTemp, Display, TEXT("Unarmored: %s is unarmored."), *GetNameSafe(Armor->GetOwner()));
    }));
#endif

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
        ArmorTable->AddRow(UnarmoredID, MakeUnarmoredRow());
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
    if (!FMath::IsFinite(R.GuardAngleDegrees) || R.GuardAngleDegrees < 0.f || R.GuardAngleDegrees > 360.f)
    {
        return false;
    }
    const float Values[] = { R.MaxDurability, R.HelmetBreakThreshold, R.LegsBreakThreshold,
        R.ChestBreakThreshold, R.HelmetWeight, R.LegsWeight, R.ChestWeight };
    for (float V : Values) { if (!FMath::IsFinite(V)) { return false; } }
    if (R.ArmorType == EDDArmorType::Unarmored)
    {
        for (float V : Values) { if (V != 0.f) { return false; } }
        return true;
    }
    return R.MaxDurability > R.HelmetBreakThreshold && R.HelmetBreakThreshold > R.LegsBreakThreshold
        && R.LegsBreakThreshold > R.ChestBreakThreshold && R.ChestBreakThreshold == 0
        && R.HelmetWeight >= 0 && R.LegsWeight >= 0 && R.ChestWeight >= 0;
}

const FDDArmorRow* UArmorComponent::FindArmorRow(FName RowID) const
{
    const FDDArmorRow* Row = ArmorTable->FindRow<FDDArmorRow>(RowID, TEXT("Armor"), false);
    if (Row || RowID != UnarmoredID) { return Row; }

    // Existing imported tables may predate the Unarmored row.
    static const FDDArmorRow Unarmored = MakeUnarmoredRow();
    return &Unarmored;
}

bool UArmorComponent::CanInitializeArmor(FName NewArmorID) const
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !ArmorTable
        || ArmorTable->GetRowStruct() != FDDArmorRow::StaticStruct()) { return false; }
    const FDDArmorRow* Row = FindArmorRow(NewArmorID);
    return Row && ValidateArmor(*Row);
}

bool UArmorComponent::InitializeArmor(FName NewArmorID)
{
    if (!CanInitializeArmor(NewArmorID)) { return false; }
    EquippedArmor = *FindArmorRow(NewArmorID);
    ArmorID = NewArmorID;
    MaxDurability = EquippedArmor.MaxDurability;
    HelmetBreakThreshold = EquippedArmor.HelmetBreakThreshold;
    LegArmorBreakThreshold = EquippedArmor.LegsBreakThreshold;
    ChestArmorBreakThreshold = EquippedArmor.ChestBreakThreshold;
    CurrentDurability = MaxDurability;
    RemainingParts.Reset();
    if (EquippedArmor.ArmorType != EDDArmorType::Unarmored)
    {
        RemainingParts = { EDDArmorPart::Helmet, EDDArmorPart::Legs, EDDArmorPart::Chest };
    }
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
    const bool bNotify = DidArmorMovementWeightChange(ReplicatedArmorState.State, NewState);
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
    const bool bNotify = DidArmorMovementWeightChange(GetPreHitSnapshot(), State);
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
