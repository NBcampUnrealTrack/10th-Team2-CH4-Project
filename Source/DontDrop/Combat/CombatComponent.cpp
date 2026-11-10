#include "CombatComponent.h"
#include "ArmorComponent.h"
#include "GuardGeometry.h"
#include "KnockbackComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/PackageName.h"

namespace
{
    // Horizontal knockback speed in cm/s per point of armor durability damage.
    constexpr float KnockbackSpeedPerArmorDamage = 20.f;
    constexpr float KnockbackWeightReference = 100.f;
    constexpr float BlockDamageMultiplier = 0.5f;
    constexpr float BlockKnockbackMultiplier = 0.5f;
}

UCombatComponent::UCombatComponent()
{
#if !UE_BUILD_SHIPPING
    static FAutoConsoleCommandWithWorldAndArgs GuardCommand(
        TEXT("Guard"),
        TEXT("Lock or release the local server player's guard. Usage: Guard On | Guard Off"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (Args.Num() != 1 || (!Args[0].Equals(TEXT("On"), ESearchCase::IgnoreCase)
                && !Args[0].Equals(TEXT("Off"), ESearchCase::IgnoreCase)))
            {
                UE_LOG(LogTemp, Warning, TEXT("Usage: Guard On | Guard Off"));
                return;
            }

            APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
            APawn* Pawn = Controller && Controller->IsLocalController() ? Controller->GetPawn() : nullptr;
            UCombatComponent* Combat = Pawn && Pawn->HasAuthority() ? Pawn->FindComponentByClass<UCombatComponent>() : nullptr;
            if (!Combat)
            {
                UE_LOG(LogTemp, Warning, TEXT("Guard requires a local pawn on the listen server or standalone."));
                return;
            }

            const bool bEnable = Args[0].Equals(TEXT("On"), ESearchCase::IgnoreCase);
            Combat->SetBlocking(bEnable);
            Combat->bDebugGuardLocked = bEnable && Combat->IsBlocking();
            UE_LOG(LogTemp, Display, TEXT("Guard: %s"), Combat->IsBlocking() ? TEXT("ON") : TEXT("OFF"));
        }));
#endif
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick = true;
    if (FPackageName::DoesPackageExist(TEXT("/Game/CombatData/DT_Weapons")))
    {
        ConstructorHelpers::FObjectFinder<UDataTable> Asset(TEXT("/Game/CombatData/DT_Weapons.DT_Weapons"));
        if (Asset.Succeeded()) { WeaponTable = Asset.Object; }
    }
}

void UCombatComponent::BeginPlay()
{
    Super::BeginPlay();
    CreateDefaultTablesIfMissing();
    if (GetOwner()->HasAuthority()) { InitializeWeapon(DefaultWeaponID); }
}

void UCombatComponent::CreateDefaultTablesIfMissing()
{
    if (!WeaponTable)
    {
        WeaponTable = NewObject<UDataTable>(this);
        WeaponTable->RowStruct = FDDWeaponRow::StaticStruct();
        WeaponTable->AddRow(TEXT("Bat"), FDDWeaponRow());
    }
}

void UCombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UCombatComponent, WeaponID);
    DOREPLIFETIME(UCombatComponent, bEquipmentReady);
    DOREPLIFETIME(UCombatComponent, bCombatEnabled);
    DOREPLIFETIME(UCombatComponent, bEliminated);
    DOREPLIFETIME(UCombatComponent, AttackData);
    DOREPLIFETIME(UCombatComponent, bIsBlocking);
}

bool UCombatComponent::ValidateWeapon(const FDDWeaponRow& R)
{
    const float Values[] = { R.Windup, R.ActiveTime, R.Recovery, R.AttackInterval, R.Range,
        R.Radius, R.TraceHeight, R.HorizontalKnockback, R.VerticalKnockback };
    for (float V : Values) { if (!FMath::IsFinite(V)) { return false; } }
    return R.WeaponType == EDDWeaponType::Light && R.Windup >= 0 && R.ActiveTime > 0
        && R.Recovery >= 0 && R.AttackInterval > 0 && R.Range > 0 && R.Radius > 0
        && R.HorizontalKnockback >= 0 && R.VerticalKnockback >= 0;
}

bool UCombatComponent::CanInitializeWeapon(FName NewWeaponID) const
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || AttackData.Phase != EAttackState::Idle
        || !WeaponTable || WeaponTable->GetRowStruct() != FDDWeaponRow::StaticStruct()) { return false; }
    const FDDWeaponRow* Row = WeaponTable->FindRow<FDDWeaponRow>(NewWeaponID, TEXT("Combat"), false);
    return Row && ValidateWeapon(*Row);
}

bool UCombatComponent::InitializeWeapon(FName NewWeaponID)
{
    if (!CanInitializeWeapon(NewWeaponID)) { return false; }
    EquippedWeapon = *WeaponTable->FindRow<FDDWeaponRow>(NewWeaponID, TEXT("Combat"));
    WeaponID = NewWeaponID;
    bEquipmentReady = true;
    GetOwner()->ForceNetUpdate();
    return true;
}

bool UCombatComponent::InitializeCombatEquipment(FName NewWeaponID, FName ArmorID)
{
    UArmorComponent* Armor = GetOwner()->FindComponentByClass<UArmorComponent>();
    if (!CanInitializeWeapon(NewWeaponID) || !Armor || !Armor->CanInitializeArmor(ArmorID)) { return false; }
    return InitializeWeapon(NewWeaponID) && Armor->InitializeArmor(ArmorID);
}

FDDArmorRow UCombatComponent::GetEquippedArmor() const
{
    const UArmorComponent* Armor = GetOwner()->FindComponentByClass<UArmorComponent>();
    return Armor ? Armor->GetArmorData() : FDDArmorRow();
}

float UCombatComponent::GetInitialArmorWeight() const
{
    const FDDArmorRow Row = GetEquippedArmor();
    return Row.HelmetWeight + Row.LegsWeight + Row.ChestWeight;
}

double UCombatComponent::ServerTime() const
{
    const AGameStateBase* GS = GetWorld()->GetGameState();
    return GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

bool UCombatComponent::CanAttack() const
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!Character || !Character->GetController()
        || Character->GetCharacterMovement()->MovementMode == MOVE_None
        || !bEquipmentReady || !bCombatEnabled || bEliminated
        || bIsBlocking || AttackData.Phase != EAttackState::Idle)
    {
        return false;
    }

    // The owning client may request an attack using replicated state.
    if (!Character->HasAuthority())
    {
        return Character->IsLocallyControlled();
    }

    // The exact cooldown is authoritative and is not replicated.
    return ServerTime() >= NextAllowedAttackTime;
}

void UCombatComponent::RequestAttack()
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!Character || !Character->IsLocallyControlled()) { return; }
    if (Character->HasAuthority()) { StartAttack(); }
    else { ServerRequestAttack(); }
}

void UCombatComponent::ServerRequestAttack_Implementation() { StartAttack(); }

void UCombatComponent::RequestCombatBlock(bool bPressed)
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!Character || !Character->IsLocallyControlled()) { return; }
    if (Character->HasAuthority()) { ServerRequestBlock_Implementation(bPressed); }
    else { ServerRequestBlock(bPressed); }
    if (bPressed)
    {
        UE_LOG(LogTemp, Warning,TEXT("가드 시작"));
    }
    else
    {
        UE_LOG(LogTemp, Warning,TEXT("가드 끝"));
    }
}

void UCombatComponent::ServerRequestBlock_Implementation(bool bPressed)
{
#if !UE_BUILD_SHIPPING
    if (bDebugGuardLocked) { return; }
#endif
    SetBlocking(bPressed);
}

void UCombatComponent::SetBlocking(bool bNewBlocking)
{
#if !UE_BUILD_SHIPPING
    if (!bNewBlocking) { bDebugGuardLocked = false; }
#endif
    if (bIsBlocking == bNewBlocking) { return; }
    if (bNewBlocking && (!CanMaintainAttack() || !CastChecked<ACharacter>(GetOwner())->GetController()
        || AttackData.Phase != EAttackState::Idle)) { return; }

    bIsBlocking = bNewBlocking;
    OnRep_BlockState();
    GetOwner()->ForceNetUpdate();
}

void UCombatComponent::OnRep_BlockState()
{
    OnBlockStateChanged.Broadcast(bIsBlocking);
}

void UCombatComponent::StartAttack()
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !CanAttack()) { return; }
    ActiveWeapon = EquippedWeapon;
    HitActors.Reset();
    AttackData.AttackID = AttackData.AttackID == MAX_int32 ? 1 : AttackData.AttackID + 1;
    AttackData.WeaponID = WeaponID;
    AttackData.ServerStartTime = ServerTime();
    AttackData.Duration = ActiveWeapon.Windup + ActiveWeapon.ActiveTime + ActiveWeapon.Recovery;
    AttackData.HorizontalKnockback = ActiveWeapon.HorizontalKnockback;
    AttackData.VerticalKnockback = ActiveWeapon.VerticalKnockback;
    AttackData.Phase = EAttackState::Windup;
    NextAllowedAttackTime = ServerTime() + FMath::Max(ActiveWeapon.AttackInterval, AttackData.Duration);
    NotifyAttackStateChanged(); // Explicit local path for listen-server host.
    GetOwner()->ForceNetUpdate();
}

void UCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (GetOwner()->HasAuthority() && bIsBlocking
        && (!CanMaintainAttack() || !CastChecked<ACharacter>(GetOwner())->GetController()))
    {
        SetBlocking(false);
    }
    UpdateAttackPhase();
    if (AttackData.Phase == EAttackState::Active && CanMaintainAttack())
    {
        PerformHitCheck();
    }
}

bool UCombatComponent::IsBlockingAttackFrom(const AActor* Attacker) const
{
    const AActor* Defender = GetOwner();
    if (!bIsBlocking || !IsValid(Defender) || !IsValid(Attacker)) { return false; }

    const UArmorComponent* Armor = Defender->FindComponentByClass<UArmorComponent>();
    if (!Armor || Armor->ArmorID.IsNone()) { return false; }

    // Keep the data source here so guard tuning can later move out of armor data.
    return DDCombat::IsWithinGuardArc(Defender->GetActorForwardVector(),
        Attacker->GetActorLocation() - Defender->GetActorLocation(), Armor->GetArmorData().GuardAngleDegrees);
}

void UCombatComponent::PerformHitCheck()
{
    AActor* Attacker = GetOwner();
    const int32 CheckedAttackID = AttackData.AttackID;
    const FVector Start = Attacker->GetActorLocation() + FVector(0, 0, ActiveWeapon.TraceHeight);
    const FVector End = Start + Attacker->GetActorForwardVector() * ActiveWeapon.Range;
    const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CombatHitCheck), false, Attacker);
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_Pawn);

    TArray<FHitResult> Hits;
    GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Objects,
        FCollisionShape::MakeSphere(ActiveWeapon.Radius), QueryParams);

    for (const FHitResult& Hit : Hits)
    {
        // Listeners can cancel the attack while handling a confirmed hit.
        if (AttackData.AttackID != CheckedAttackID || AttackData.Phase != EAttackState::Active
            || !CanMaintainAttack())
        {
            break;
        }

        ACharacter* Target = Cast<ACharacter>(Hit.GetActor());
        if (!IsValid(Target) || Target == Attacker) { continue; }

        const TWeakObjectPtr<AActor> TargetKey(Target);
        if (HitActors.Contains(TargetKey)) { continue; }

        const UCombatComponent* TargetCombat = Target->FindComponentByClass<UCombatComponent>();
        if (!TargetCombat || !TargetCombat->CanMaintainAttack()) { continue; }

        // Visibility-blocking geometry between the attacker and target prevents the hit.
        FHitResult Obstruction;
        if (GetWorld()->LineTraceSingleByChannel(Obstruction, Start, Target->GetActorLocation(),
                ECC_Visibility, QueryParams) && Obstruction.GetActor() != Target)
        {
            continue;
        }

        HitActors.Add(TargetKey);
        UArmorComponent* TargetArmor = Target->FindComponentByClass<UArmorComponent>();
        const FArmorSnapshot PreHitArmor = TargetArmor ? TargetArmor->GetPreHitSnapshot() : FArmorSnapshot{};
        const bool bBlocked = TargetCombat->IsBlockingAttackFrom(Attacker);
        const float DamageMultiplier = bBlocked ? BlockDamageMultiplier : 1.f;
        const float ArmorDamage = ActiveWeapon.HorizontalKnockback / KnockbackSpeedPerArmorDamage * DamageMultiplier;
        if (UKnockbackComponent* Knockback = Target->FindComponentByClass<UKnockbackComponent>())
        {
            const FVector Direction = Knockback->CalculateKnockbackDirection(Attacker->GetActorLocation());
            const float Weight = FMath::Max(0.f, PreHitArmor.CurrentWeight);
            const float WeightMultiplier = 1.f / (1.f + Weight / KnockbackWeightReference);
            const float KnockbackMultiplier = WeightMultiplier * (bBlocked ? BlockKnockbackMultiplier : 1.f);
            Knockback->ApplyKnockback(
                Direction, ActiveWeapon.HorizontalKnockback * KnockbackMultiplier,
                ActiveWeapon.VerticalKnockback * KnockbackMultiplier);
        }
        if (!IsValid(Target)) { continue; }
        if (IsValid(TargetArmor))
        {
            TargetArmor->ApplyDurabilityDamage(ArmorDamage);
        }
        OnServerHitConfirmed.Broadcast(CheckedAttackID, Target, Hit);
        OnServerHitWithArmorSnapshot.Broadcast(CheckedAttackID, Target, Hit, PreHitArmor);
    }
}

void UCombatComponent::UpdateAttackPhase()
{
    if (!GetOwner()->HasAuthority() || AttackData.Phase == EAttackState::Idle) { return; }
    if (!CanMaintainAttack()) { CancelAttack(); return; }
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!Character->GetController()) { CancelAttack(); return; }
    const double Elapsed = ServerTime() - AttackData.ServerStartTime;
    if (Elapsed >= AttackData.Duration) { EndAttack(); return; }
    const EAttackState Phase = Elapsed < ActiveWeapon.Windup ? EAttackState::Windup
        : Elapsed < ActiveWeapon.Windup + ActiveWeapon.ActiveTime ? EAttackState::Active
        : EAttackState::Recovery;
    if (Phase != AttackData.Phase)
    {
        AttackData.Phase = Phase;
        NotifyAttackStateChanged();
        GetOwner()->ForceNetUpdate();
    }
}

bool UCombatComponent::CanMaintainAttack() const
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    return Character && Character->HasAuthority() && bEquipmentReady && bCombatEnabled && !bEliminated
        && Character->GetCharacterMovement()->MovementMode != MOVE_None;
}

bool UCombatComponent::IsInCounterWindow() const
{
    return AttackData.Phase != EAttackState::Idle && ServerTime() < AttackData.ServerStartTime + AttackData.Duration;
}

void UCombatComponent::SetCombatEnabled(bool bEnabled)
{
    if (!GetOwner()->HasAuthority()) { return; }
    bCombatEnabled = bEnabled;
    if (!bEnabled) { SetBlocking(false); CancelAttack(); }
    GetOwner()->ForceNetUpdate();
}

void UCombatComponent::SetEliminated(bool bNewEliminated)
{
    if (!GetOwner()->HasAuthority()) { return; }
    bEliminated = bNewEliminated;
    if (bEliminated) { SetBlocking(false); CancelAttack(); }
    GetOwner()->ForceNetUpdate();
}

void UCombatComponent::EndAttack()
{
    if (!GetOwner()->HasAuthority()) { return; }
    AttackData.Phase = EAttackState::Idle;
    HitActors.Reset();
    NotifyAttackStateChanged();
    GetOwner()->ForceNetUpdate();
}

void UCombatComponent::CancelAttack() { EndAttack(); }

void UCombatComponent::OnRep_AttackState() { NotifyAttackStateChanged(); }

void UCombatComponent::NotifyAttackStateChanged()
{
    AttackID = AttackData.AttackID;
    AttackState = AttackData.Phase;
    AttackStartTime = AttackData.ServerStartTime;
    // Gameplay publishes state; animation/UI systems subscribe and choose presentation.
    OnAttackStateChanged.Broadcast(AttackData);
}
