#include "CombatComponent.h"
#include "WeaponHitDetectionComponent.h"
#include "Map/DDArenaZone.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Character/DontDropPlayerController.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "ArmorComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "GuardGeometry.h"
#include "KnockbackComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/PackageName.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/OverlapResult.h"
#include "SwingGeometry.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/CapsuleComponent.h"

namespace
{
    // Base horizontal knockback speed in cm/s per point of armor durability damage.
    // A 1000 cm/s light hit deals 100 damage: one medium armor part when unblocked.
    constexpr float KnockbackSpeedPerArmorDamage = 10.f;
    constexpr float KnockbackWeightReference = 100.f;
    constexpr float BlockDamageMultiplier = 0.5f;
    constexpr float BlockKnockbackMultiplier = 0.5f;

    // The authored overhead pose is halfway through the terrain hammer windup.
    float TerrainHoldTime(const FDDWeaponRow& Row) { return Row.Windup * .5f; }

    UStaticMeshComponent* MakeWeaponVisual(ACharacter& Owner, FName Name, FName Socket)
    {
        UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(&Owner, Name);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetupAttachment(Owner.GetMesh(), Socket);
        Mesh->RegisterComponent();
        return Mesh;
    }
}

UCombatComponent::UCombatComponent()
{
#if !UE_BUILD_SHIPPING
    static FAutoConsoleCommandWithWorldAndArgs CounterCommand(
        TEXT("Counter"), TEXT("Counter [1|0], Parry 1|2|0, Finish [1|0]. Local server pawn only."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        { ExecuteSpecialDebugCommand(TEXT("Counter"), Args, World); }));
    static FAutoConsoleCommandWithWorldAndArgs ParryCommand(
        TEXT("Parry"), TEXT("Counter [1|0], Parry 1|2|0, Finish [1|0]. Local server pawn only."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        { ExecuteSpecialDebugCommand(TEXT("Parry"), Args, World); }));
    static FAutoConsoleCommandWithWorldAndArgs FinishCommand(
        TEXT("Finish"), TEXT("Counter [1|0], Parry 1|2|0, Finish [1|0]. Local server pawn only."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        { ExecuteSpecialDebugCommand(TEXT("Finish"), Args, World); }));
    static FAutoConsoleCommandWithWorldAndArgs WeaponCommand(
        TEXT("Weapon"),
        TEXT("Equip a weapon: Weapon 1 (Light), 2 (Heavy), 3 (Spin), 4 (Unarmed), 5 (ChargeShield), 6 (TerrainHammer). Listen server or standalone only."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (Args.Num() != 1 || (Args[0] != TEXT("1") && Args[0] != TEXT("2") && Args[0] != TEXT("3") && Args[0] != TEXT("4") && Args[0] != TEXT("5") && Args[0] != TEXT("6")))
            {
                UE_LOG(LogTemp, Warning, TEXT("Usage: Weapon 1 (Bat) | Weapon 2 (WoodHammer) | Weapon 3 (ToyHammer) | Weapon 4 (Unarmed) | Weapon 5 (ChargeShield) | Weapon 6 (TerrainHammer)"));
                return;
            }
            APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
            APawn* Pawn = Controller && Controller->IsLocalController() ? Controller->GetPawn() : nullptr;
            UCombatComponent* Combat = Pawn && Pawn->HasAuthority() ? Pawn->FindComponentByClass<UCombatComponent>() : nullptr;
            if (!Combat)
            {
                UE_LOG(LogTemp, Warning, TEXT("Weapon requires a local pawn on the listen server or standalone."));
                return;
            }
            const FName IDs[] = { TEXT("Bat"), TEXT("WoodHammer"), TEXT("ToyHammer"), TEXT("Unarmed"), TEXT("ChargeShield"), TEXT("TerrainHammer") };
            const FName ID = IDs[FCString::Atoi(*Args[0]) - 1];
            if (!Combat->InitializeWeapon(ID))
            {
                UE_LOG(LogTemp, Warning, TEXT("Weapon: cannot equip %s. Finish the attack and check the weapon table."), *ID.ToString());
                return;
            }
            Controller->ClientMessage(FString::Printf(TEXT("Weapon %s: %s"), *Args[0], *ID.ToString()));
            UE_LOG(LogTemp, Display, TEXT("Weapon %s: %s"), *Args[0], *ID.ToString());
        }));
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
    if (FPackageName::DoesPackageExist(TEXT("/Game/CombatVFX/NS_Hit_Cartoon")))
    {
        ConstructorHelpers::FObjectFinder<UNiagaraSystem> Asset(TEXT("/Game/CombatVFX/NS_Hit_Cartoon.NS_Hit_Cartoon"));
        HitEffect = Asset.Object;
    }
    if (FPackageName::DoesPackageExist(TEXT("/Game/CombatVFX/NS_Guard_Cartoon")))
    {
        ConstructorHelpers::FObjectFinder<UNiagaraSystem> Asset(TEXT("/Game/CombatVFX/NS_Guard_Cartoon.NS_Guard_Cartoon"));
        GuardHitEffect = Asset.Object;
    }
    if (FPackageName::DoesPackageExist(TEXT("/Game/CombatVFX/NS_Parry_Cartoon")))
    {
        ConstructorHelpers::FObjectFinder<UNiagaraSystem> Asset(TEXT("/Game/CombatVFX/NS_Parry_Cartoon.NS_Parry_Cartoon"));
        ParryEffect = Asset.Object;
    }
    if (FPackageName::DoesPackageExist(TEXT("/Game/CombatVFX/NS_Attack_Cartoon")))
    {
        ConstructorHelpers::FObjectFinder<UNiagaraSystem> Asset(TEXT("/Game/CombatVFX/NS_Attack_Cartoon.NS_Attack_Cartoon"));
        AttackEffect = Asset.Object;
    }
    HitSoundAttenuation = CreateDefaultSubobject<USoundAttenuation>(TEXT("CombatHitAttenuation"));
    HitSoundAttenuation->Attenuation.bAttenuate = true;
    HitSoundAttenuation->Attenuation.bSpatialize = true;
    HitSoundAttenuation->Attenuation.AttenuationShapeExtents = FVector(300.f, 0.f, 0.f);
    HitSoundAttenuation->Attenuation.FalloffDistance = 2000.f;
    HitSoundConcurrency = CreateDefaultSubobject<USoundConcurrency>(TEXT("CombatHitConcurrency"));
    HitSoundConcurrency->Concurrency.MaxCount = 8;
    HitSoundConcurrency->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;
    if (FPackageName::DoesPackageExist(TEXT("/Game/CombatAudio/S_Guard_Block")))
    {
        ConstructorHelpers::FObjectFinder<USoundBase> Sound(TEXT("/Game/CombatAudio/S_Guard_Block.S_Guard_Block"));
        if (Sound.Succeeded()) { GuardSound = Sound.Object; }
    }
    SetIsReplicatedByDefault(true);
    if (FPackageName::DoesPackageExist(TEXT("/Game/CombatVFX/M_SwingTrail")))
    {
        ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/CombatVFX/M_SwingTrail.M_SwingTrail"));
        SwingTrailMaterial = Material.Object;
    }
    static ConstructorHelpers::FObjectFinder<UStaticMesh> LightMesh(TEXT("/Game/Funny_Weapons_Free/Static_Meshes/Funny_Melee/Toy_Hammer/SM_Toy_Hammer_Basic.SM_Toy_Hammer_Basic"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> HeavyMesh(TEXT("/Game/Funny_Weapons_Free/Static_Meshes/Funny_Melee/Toy_Hammer/SM_Toy_Hammer_Ultimate.SM_Toy_Hammer_Ultimate"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SpinMesh(TEXT("/Game/Funny_Weapons_Free/Static_Meshes/Funny_Melee/Toy_Hammer/SM_Toy_Hammer_Improved.SM_Toy_Hammer_Improved"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ChargeShieldMesh(TEXT("/Game/Funny_Weapons_Free/Static_Meshes/Funny_Shields/Toilet_Seat/SM_ToiletSeat_Normal.SM_ToiletSeat_Normal"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> TerrainSteel(TEXT("/Game/Characters/Materials/Equipment/M_DD_Equipment_Silver.M_DD_Equipment_Silver"));
    WeaponMeshes.Add(TEXT("Bat"), LightMesh.Object);
    WeaponMeshes.Add(TEXT("WoodHammer"), HeavyMesh.Object);
    WeaponMeshes.Add(TEXT("ToyHammer"), SpinMesh.Object);
    WeaponMeshes.Add(TEXT("ChargeShield"), ChargeShieldMesh.Object);
    WeaponMeshes.Add(TEXT("TerrainHammer"), HeavyMesh.Object);
    TerrainHammerMaterial = TerrainSteel.Object;
    WeaponGripOffsets.Add(TEXT("Bat"), FTransform::Identity);
    WeaponGripOffsets.Add(TEXT("WoodHammer"), FTransform::Identity);
    WeaponGripOffsets.Add(TEXT("ToyHammer"), FTransform::Identity);
    PrimaryComponentTick.bCanEverTick = true;
    if (FPackageName::DoesPackageExist(TEXT("/Game/CombatData/DT_Weaponss")))
    {
        ConstructorHelpers::FObjectFinder<UDataTable> Asset(TEXT("/Game/CombatData/DT_Weaponss.DT_Weaponss"));
        if (Asset.Succeeded()) { WeaponTable = Asset.Object; }
    }
    if (FPackageName::DoesPackageExist(TEXT("/Game/CombatData/DT_WeaponCooldowns")))
    {
        ConstructorHelpers::FObjectFinder<UDataTable> Cooldowns(TEXT("/Game/CombatData/DT_WeaponCooldowns.DT_WeaponCooldowns"));
        WeaponCooldownTable = Cooldowns.Object;
    }
}

void UCombatComponent::BeginPlay()
{
    Super::BeginPlay();
    ClearLastHitInfo();
    InitializeMeshHitDetection();
    CreateDefaultTablesIfMissing();
    if (GetOwner()->HasAuthority())
    {
        const APawn* Pawn = Cast<APawn>(GetOwner());
        const ADontDropPlayerController* PC = Pawn ? Cast<ADontDropPlayerController>(Pawn->GetController()) : nullptr;
        const FName Selected = PC ? PC->GetSelectedLobbyWeaponID() : NAME_None;
        if (Selected.IsNone() || !InitializeWeapon(Selected)) InitializeWeapon(DefaultWeaponID);
    }
    OnRep_WeaponID();
}

void UCombatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ClearTerrainPreview();
    ClearTerrainWarnings();
    if (WeaponHitDetection) { WeaponHitDetection->DestroyComponent(); WeaponHitDetection = nullptr; }
    if (SwingTrail) { SwingTrail->DestroyComponent(); SwingTrail = nullptr; }
    if (OffhandSwingTrail) { OffhandSwingTrail->DestroyComponent(); OffhandSwingTrail = nullptr; }
    if (OffhandWeaponMesh) { OffhandWeaponMesh->DestroyComponent(); OffhandWeaponMesh = nullptr; }
    ResetChargeTrail();
    if (ChargeTrailMesh) { ChargeTrailMesh->DestroyComponent(); ChargeTrailMesh = nullptr; }
    if (EquippedWeaponMesh) { EquippedWeaponMesh->DestroyComponent(); EquippedWeaponMesh = nullptr; }
    Super::EndPlay(EndPlayReason);
}

void UCombatComponent::OnRep_WeaponID()
{
    ResetChargeTrail();
    ResetSwingTrails();
    ClearTerrainPreview();
    TerrainCooldownMaterial = nullptr;
    LastCooldownAlpha = -1.f;
    if (OffhandWeaponMesh) { OffhandWeaponMesh->SetStaticMesh(nullptr); }
    // The server also needs the attached mesh for authoritative hit detection.
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!Character || !Character->GetMesh()) { return; }
    if (WeaponTable)
    {
        if (const FDDWeaponRow* Row = WeaponTable->FindRow<FDDWeaponRow>(WeaponID, TEXT("WeaponVisual"), false))
        {
            EquippedWeapon = *Row;
        }
    }
    if (EquippedWeapon.WeaponType == EDDWeaponType::Unarmed)
    {
        if (EquippedWeaponMesh) { EquippedWeaponMesh->SetStaticMesh(nullptr); }
        return;
    }
    const bool bChargeShield = EquippedWeapon.WeaponType == EDDWeaponType::ChargeShield;
    const bool bTerrainHammer = EquippedWeapon.WeaponType == EDDWeaponType::TerrainHammer;
    const TObjectPtr<UStaticMesh>* FoundMesh = WeaponMeshes.Find(WeaponID);
    if (!FoundMesh && bChargeShield)
    {
        FoundMesh = WeaponMeshes.Find(TEXT("ChargeShield"));
    }
    if (!FoundMesh && bTerrainHammer)
    {
        FoundMesh = WeaponMeshes.Find(TEXT("TerrainHammer"));
    }
    if (!FoundMesh || !FoundMesh->Get())
    {
        if (EquippedWeaponMesh) { EquippedWeaponMesh->SetStaticMesh(nullptr); }
        return;
    }
    USkeletalMeshComponent* Body = Character->GetMesh();
    const FName PreferredSocket = bChargeShield ? ChargeShieldSocket : bTerrainHammer ? TerrainHammerSocket : WeaponSocket;
    const FName HandBone = bChargeShield ? TEXT("hand_l") : TEXT("hand_r");
    const FName Socket = Body->DoesSocketExist(PreferredSocket) ? PreferredSocket : HandBone;
    if (!Body->DoesSocketExist(Socket))
    {
        if (EquippedWeaponMesh) { EquippedWeaponMesh->SetStaticMesh(nullptr); }
        UE_LOG(LogTemp, Warning, TEXT("Weapon visual: socket %s missing on %s"), *Socket.ToString(), *GetNameSafe(Character));
        return;
    }
    if (!EquippedWeaponMesh)
    {
        EquippedWeaponMesh = MakeWeaponVisual(*Character, TEXT("EquippedWeaponVisual"), Socket);
    }
    EquippedWeaponMesh->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
    EquippedWeaponMesh->SetStaticMesh(FoundMesh->Get());
    EquippedWeaponMesh->EmptyOverrideMaterials();
    if (bTerrainHammer && TerrainHammerMaterial && GetNetMode() != NM_DedicatedServer)
    {
        TerrainCooldownMaterial = EquippedWeaponMesh->CreateDynamicMaterialInstance(0, TerrainHammerMaterial);
    }

    const FTransform* Offset = WeaponGripOffsets.Find(WeaponID);
    FTransform Grip = FTransform::Identity;
    if (Offset)
    {
        Grip = *Offset;
    }
    else if (bChargeShield)
    {
        // Mount the shield on the outer forearm. Its local Y axis is the face normal.
        const FQuat Rotation = FRotationMatrix::MakeFromYZ(
            FVector(0.042f, 0.593f, 0.804f), FVector(-0.568f, 0.676f, -0.469f)).ToQuat();
        const FVector Scale(0.82f);
        const FVector LeftPalm(38.6f, -27.8f, 30.4f);
        const FVector Mount = LeftPalm * 0.45f + Rotation.GetAxisY() * 19.f;
        const FVector Center = FoundMesh->Get()->GetBoundingBox().GetCenter();
        Grip = FTransform(Rotation, Mount - Rotation.RotateVector(Center * Scale), Scale);
    }
    else if (bTerrainHammer)
    {
        const FVector Scale(1.22f, 1.22f, 0.70f);
        const FVector HandleGrip(0.f, 0.f, 7.f);
        const FVector RightPalm(-38.6f, 27.8f, -30.4f);
        const FQuat Rotation = FRotationMatrix::MakeFromZY(
            FVector(0.02f, 0.93f, -0.38f), FVector(-0.04f, -0.38f, -0.93f)).ToQuat();
        Grip = FTransform(Rotation, RightPalm - Rotation.RotateVector(HandleGrip * Scale), Scale);
    }
    const FVector TiltAxis = FVector::CrossProduct(Grip.GetUnitAxis(EAxis::Z), Grip.GetLocation()).GetSafeNormal();
    if (!TiltAxis.IsNearlyZero() && !FMath::IsNearlyZero(EquippedWeapon.GripTiltDegrees))
    {
        const FQuat Tilt(TiltAxis, FMath::DegreesToRadians(EquippedWeapon.GripTiltDegrees));
        Grip.SetRotation(Tilt * Grip.GetRotation());
    }
    if (!Grip.GetLocation().IsNearlyZero() && !FMath::IsNearlyZero(EquippedWeapon.GripRollDegrees))
    {
        const FQuat Roll(Grip.GetLocation().GetSafeNormal(), FMath::DegreesToRadians(EquippedWeapon.GripRollDegrees));
        Grip.SetRotation(Roll * Grip.GetRotation());
    }
    if (WeaponID == TEXT("Bat") || WeaponID == TEXT("WoodHammer"))
    {
        // Twist around the mesh-local handle, keeping the grip and reach fixed.
        const FQuat Twist(FVector::UpVector, FMath::DegreesToRadians(HammerGripTwistDegrees));
        Grip.SetRotation(Grip.GetRotation() * Twist);
    }
    else if (EquippedWeapon.WeaponType == EDDWeaponType::Spin)
    {
        // Keep the forearm, handle (local Z) and head (local X) in one plane.
        // The spin clip levels this plane on both arms without moving the grip.
        const FVector LocalPalm = Grip.GetRotation().UnrotateVector(Grip.GetLocation());
        if (LocalPalm.SizeSquared2D() > FMath::Square(KINDA_SMALL_NUMBER))
        {
            const FQuat Twist(FVector::UpVector, FMath::Atan2(-LocalPalm.Y, -LocalPalm.X));
            Grip.SetRotation(Grip.GetRotation() * Twist);
        }
    }
    Grip.SetScale3D(Grip.GetScale3D() * EquippedWeapon.WeaponMeshScale);
    EquippedWeaponMesh->SetRelativeTransform(Grip);
    if (EquippedWeapon.WeaponType == EDDWeaponType::Spin && Body->DoesSocketExist(TEXT("lowerarm_l")))
    {
        if (!OffhandWeaponMesh)
        {
            OffhandWeaponMesh = MakeWeaponVisual(*Character, TEXT("OffhandWeaponVisual"), TEXT("lowerarm_l"));
        }
        OffhandWeaponMesh->SetStaticMesh(FoundMesh->Get());
        // The two glove bones have opposite axes. Flip the shaft without mirroring mesh normals.
        OffhandWeaponMesh->SetRelativeTransform(FTransform(Grip.GetRotation() * FQuat(FVector::ForwardVector, PI),
            -Grip.GetLocation(), Grip.GetScale3D()));
    }
    if (bTerrainHammer) { UpdateTerrainFeedback(); }
}

void UCombatComponent::CreateDefaultTablesIfMissing()
{
    if (!WeaponTable)
    {
        WeaponTable = NewObject<UDataTable>(this);
        WeaponTable->RowStruct = FDDWeaponRow::StaticStruct();
        WeaponTable->AddRow(TEXT("Bat"), FDDWeaponRow());
        FDDWeaponRow Heavy;
        Heavy.WeaponType = EDDWeaponType::Heavy;
        Heavy.Windup = 0.4f; Heavy.ActiveTime = 0.18f; Heavy.Recovery = 0.65f;
        Heavy.AttackInterval = 1.3f; Heavy.Range = 200.f; Heavy.Radius = 55.f;
        Heavy.HorizontalKnockback = 2000.f; Heavy.VerticalKnockback = 400.f;
        Heavy.AttackArcDegrees = 120.f; Heavy.TrailWidth = 48.f;
        Heavy.TrailLineCount = 6; Heavy.TrailLineWidth = 4.f; Heavy.TrailLifetime = 0.24f;
        WeaponTable->AddRow(TEXT("WoodHammer"), Heavy);
        FDDWeaponRow Spin;
        Spin.WeaponType = EDDWeaponType::Spin;
        Spin.Windup = 0.03f; Spin.ActiveTime = 0.12f; Spin.Recovery = 0.05f;
        Spin.AttackInterval = 0.2f; Spin.Range = 75.f; Spin.Radius = 55.f;
        Spin.HorizontalKnockback = 400.f; Spin.VerticalKnockback = 50.f;
        Spin.TrailWidth = 36.f; Spin.TrailLineCount = 6; Spin.TrailLineWidth = 2.5f;
        WeaponTable->AddRow(TEXT("ToyHammer"), Spin);
        FDDWeaponRow Fist;
        Fist.WeaponType = EDDWeaponType::Unarmed; Fist.Range = 140.f;
        Fist.HorizontalKnockback = 600.f; Fist.VerticalKnockback = 100.f;
        WeaponTable->AddRow(TEXT("Unarmed"), Fist);
        FDDWeaponRow Shield;
        Shield.WeaponType = EDDWeaponType::ChargeShield; Shield.Range = 120.f;
        Shield.HorizontalKnockback = 600.f; Shield.VerticalKnockback = 120.f;
        Shield.ChargeSpeedMultiplier = 2.f; Shield.ChargeAccelerationMultiplier = 1.8f;
        WeaponTable->AddRow(TEXT("ChargeShield"), Shield);
        FDDWeaponRow Terrain = Heavy;
        Terrain.WeaponType = EDDWeaponType::TerrainHammer; Terrain.Range = 500.f;
        Terrain.HorizontalKnockback = 1000.f;
        WeaponTable->AddRow(TEXT("TerrainHammer"), Terrain);
    }
}

void UCombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UCombatComponent, WeaponID);
    DOREPLIFETIME(UCombatComponent, bHasStoredParryBuff);
    DOREPLIFETIME(UCombatComponent, ParryAttackLockedUntil);
    DOREPLIFETIME(UCombatComponent, NextTerrainAttackTime);
    DOREPLIFETIME(UCombatComponent, bEquipmentReady);
    DOREPLIFETIME(UCombatComponent, bCombatEnabled);
    DOREPLIFETIME(UCombatComponent, bEliminated);
    DOREPLIFETIME(UCombatComponent, AttackData);
    DOREPLIFETIME(UCombatComponent, bIsBlocking);
}

bool UCombatComponent::ValidateWeapon(const FDDWeaponRow& R)
{
    const float Values[] = { R.WeaponMeshScale, R.GripTiltDegrees, R.GripRollDegrees, R.HammerHeadFraction, R.Windup, R.ActiveTime, R.Recovery, R.AttackInterval, R.Range,
        R.Radius, R.TraceHeight, R.HorizontalKnockback, R.VerticalKnockback, R.AttackArcDegrees, R.TrailWidth, R.TrailLineWidth, R.TrailLifetime, R.ChargeSpeedMultiplier, R.ChargeAccelerationMultiplier, R.ChargeTurnRate, R.FullChargeTime, R.ChargeDamagePerSpeed,
        R.HoldMaxSpeedMultiplier, R.HoldAccelerationTime };
    for (float V : Values) { if (!FMath::IsFinite(V)) { return false; } }
    const bool bSupportedType = R.WeaponType == EDDWeaponType::Light
        || R.WeaponType == EDDWeaponType::Heavy || R.WeaponType == EDDWeaponType::Spin
        || R.WeaponType == EDDWeaponType::Unarmed || R.WeaponType == EDDWeaponType::ChargeShield || R.WeaponType == EDDWeaponType::TerrainHammer;
    return bSupportedType && R.WeaponMeshScale > 0.f && R.HammerHeadFraction >= 0.f && R.HammerHeadFraction <= 1.f && R.ChargeDamagePerSpeed >= 0.f && R.ChargeSpeedMultiplier >= 1.f && R.ChargeSpeedMultiplier <= 3.f
        && R.ChargeAccelerationMultiplier >= 1.f && R.ChargeAccelerationMultiplier <= 3.f
        && R.ChargeTurnRate >= 0.f && R.ChargeTurnRate <= 180.f && R.FullChargeTime >= 0.1f
        && R.HoldMaxSpeedMultiplier >= 1.f && R.HoldMaxSpeedMultiplier <= 4.f && R.HoldAccelerationTime >= 0.1f
        && R.Windup >= 0 && R.ActiveTime > 0
        && R.Recovery >= 0 && R.AttackInterval > 0 && R.Range > 0 && R.Radius > 0
        && R.HorizontalKnockback >= 0 && R.VerticalKnockback >= 0
        && R.AttackArcDegrees > 0 && R.AttackArcDegrees <= 180.f && R.TrailWidth > 0
        && R.TrailLineCount >= 2 && R.TrailLineCount <= 12 && R.TrailLineWidth > 0 && R.TrailLifetime > 0;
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
    OnRep_WeaponID();
    bEquipmentReady = true;
    GetOwner()->ForceNetUpdate();
    return true;
}

bool UCombatComponent::InitializeCombatEquipment(FName NewWeaponID, FName ArmorID)
{
    return InitializeEquipment(NewWeaponID, ArmorID);
}

bool UCombatComponent::InitializeEquipment(FName NewWeaponID, FName ArmorID)
{
    UArmorComponent* Armor = GetOwner() ? GetOwner()->FindComponentByClass<UArmorComponent>() : nullptr;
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
        || bIsBlocking || ServerTime() < ParryAttackLockedUntil || AttackData.Phase != EAttackState::Idle)
    {
        return false;
    }

    // Restrict only the slam. Switching equipment must neither bypass nor inherit its cooldown.
    if (EquippedWeapon.WeaponType == EDDWeaponType::TerrainHammer && ServerTime() < NextTerrainAttackTime)
    {
        return false;
    }

    // The owning client may request an attack using replicated state.
    if (!Character->HasAuthority())
    {
        return Character->IsLocallyControlled();
    }

    // The ordinary attack interval remains server-only.
    return ServerTime() >= NextAllowedAttackTime;
}

void UCombatComponent::RequestAttack()
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!Character || !Character->IsLocallyControlled()) { return; }
    const float ViewYaw = Character->GetViewRotation().Yaw;
    if (Character->HasAuthority()) { StartAttack(ViewYaw); }
    else { ServerRequestAttack(ViewYaw); }
}

void UCombatComponent::ServerRequestAttack_Implementation(float ViewYaw) { StartAttack(ViewYaw); }

void UCombatComponent::RequestStopAttack()
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!Character || !Character->IsLocallyControlled()) { return; }
    if (Character->HasAuthority()) { ServerStopAttack_Implementation(); }
    else { ServerStopAttack(); }
}

void UCombatComponent::ServerStopAttack_Implementation()
{
    if (bTerrainHeld && ActiveWeapon.WeaponType == EDDWeaponType::TerrainHammer && CanMaintainAttack())
    {
        // Use the last displayed warning set, even if the wielder turns between warning updates.
        PendingTerrainZones = WarnedTerrainZones;
        bTerrainHeld = false;
        AttackData.SwingYaw = GetOwner()->GetActorRotation().Yaw;
        const double Now = ServerTime();
        const float Lift = FMath::Clamp(float(Now - AttackData.ServerStartTime), 0.f, TerrainHoldTime(ActiveWeapon));
        AttackData.ServerStartTime = Now - Lift;
        AttackData.Duration = ActiveWeapon.Windup + ActiveWeapon.ActiveTime + ActiveWeapon.Recovery;
        NextAllowedAttackTime = Now + FMath::Max(ActiveWeapon.AttackInterval, AttackData.Duration - Lift);
        // Count from release, so holding the warning cannot consume the cooldown.
        NextTerrainAttackTime = Now + TerrainCooldownSeconds();
        NotifyAttackStateChanged();
        GetOwner()->ForceNetUpdate();
    }
    else if (bHeldAttack)
    {
        AttackData.bChargeReleased = ActiveWeapon.WeaponType == EDDWeaponType::ChargeShield
            && AttackData.Phase == EAttackState::Active;
        EndAttack();
    }
}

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
    if (bNewBlocking && (ServerTime() < ParryAttackLockedUntil || !CanMaintainAttack() || !CastChecked<ACharacter>(GetOwner())->GetController()
        || AttackData.Phase != EAttackState::Idle)) { return; }

    ParryWindowEnd = -1.0;
    if (bNewBlocking && ServerTime() >= NextParryTime)
    {
        ParryWindowEnd = ServerTime() + ParryWindow;
        NextParryTime = ServerTime() + FMath::Max(ParryCooldown, ParryWindow);
    }
    bIsBlocking = bNewBlocking;
    if (bNewBlocking) { MulticastGuardStartEffect(); }
    OnRep_BlockState();
    GetOwner()->ForceNetUpdate();
}

void UCombatComponent::OnRep_BlockState()
{
    OnBlockStateChanged.Broadcast(bIsBlocking);
}

void UCombatComponent::StartAttack(float ViewYaw)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !CanAttack()) { return; }
    ActiveWeapon = EquippedWeapon;
    AttackData.bChargeReleased = false;
    bPlayedSwingSound = false;
    NextSwingSoundTime = 0.0;
    LastSwingBeat = INDEX_NONE;
    const bool bChargeShield = ActiveWeapon.WeaponType == EDDWeaponType::ChargeShield;
    AttackData.SwingYaw = bChargeShield && FMath::IsFinite(ViewYaw)
        ? FRotator::NormalizeAxis(ViewYaw) : GetOwner()->GetActorRotation().Yaw;
    bHeldAttack = ActiveWeapon.WeaponType == EDDWeaponType::Spin
        || ActiveWeapon.WeaponType == EDDWeaponType::Unarmed || bChargeShield;
    bTerrainHeld = ActiveWeapon.WeaponType == EDDWeaponType::TerrainHammer;
    bTerrainStruck = false;
    HitActors.Reset();
    if (WeaponHitDetection) { WeaponHitDetection->ResetSamples(); }
    AttackData.AttackID = AttackData.AttackID == MAX_int32 ? 1 : AttackData.AttackID + 1;
    AttackData.WeaponID = WeaponID;
    AttackData.ServerStartTime = ServerTime();
    AttackData.Duration = ActiveWeapon.Windup + ActiveWeapon.ActiveTime + ActiveWeapon.Recovery;
    // Zero duration denotes a held attack; release/cancellation ends it explicitly.
    if (bHeldAttack || bTerrainHeld) { AttackData.Duration = 0.f; }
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
    if (EquippedWeapon.SpeedsUpWhileHeld() && AttackData.Phase != EAttackState::Idle) { UpdateHeldMontage(DeltaTime); }
    if (EquippedWeapon.WeaponType == EDDWeaponType::TerrainHammer)
    {
        if (AttackData.Phase != EAttackState::Idle) { UpdateTerrainMontage(DeltaTime); }
        UpdateTerrainFeedback();
    }
    if (GetOwner()->HasAuthority() && ServerTime() >= NextTerrainWarningUpdate)
    {
        UpdateTerrainWarnings();
        NextTerrainWarningUpdate = ServerTime() + 0.1;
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

double UCombatComponent::GetNextRepeatHitTime() const
{
    const double Clip = ActiveWeapon.GetHeldClipTime(ServerTime() - AttackData.ServerStartTime);
    double NextClip = Clip + ActiveWeapon.AttackInterval;
    if (ActiveWeapon.WeaponType == EDDWeaponType::Unarmed && ActiveWeapon.bAlternatingPunches)
    {
        // One hit per punch. Waiting a full interval from a late frame would drift past the next short strike window.
        NextClip = ActiveWeapon.Windup + (FMath::FloorToDouble((Clip - ActiveWeapon.Windup) / ActiveWeapon.AttackInterval) + 1.)
            * ActiveWeapon.AttackInterval;
    }
    return AttackData.ServerStartTime + ActiveWeapon.GetHeldElapsed(NextClip);
}

float UCombatComponent::GetChargePower() const
{
    // 1 at a standstill, rising to the fist-to-heavy-hammer ratio at full rush speed.
    if (ActiveWeapon.WeaponType != EDDWeaponType::ChargeShield) { return 1.f; }
    const ACharacter* Character = CastChecked<ACharacter>(GetOwner());
    const float Speed = Character->GetVelocity().Size2D();
    const FDDWeaponRow* Fist = WeaponTable ? WeaponTable->FindRow<FDDWeaponRow>(TEXT("Unarmed"), TEXT("ChargePower"), false) : nullptr;
    const FDDWeaponRow* Heavy = WeaponTable ? WeaponTable->FindRow<FDDWeaponRow>(TEXT("WoodHammer"), TEXT("ChargePower"), false) : nullptr;
    if (!Fist || !Heavy || Fist->HorizontalKnockback <= 0.f)
    {
        return 1.f + Speed * ActiveWeapon.ChargeDamagePerSpeed * KnockbackSpeedPerArmorDamage
            / FMath::Max(1.f, ActiveWeapon.HorizontalKnockback);
    }
    const float MaxSpeed = FMath::Max(1.f, Character->GetCharacterMovement()->MaxWalkSpeed);
    return FMath::Lerp(1.f, Heavy->HorizontalKnockback / Fist->HorizontalKnockback, FMath::Clamp(Speed / MaxSpeed, 0.f, 1.f));
}

float UCombatComponent::GetBaseArmorDamage() const
{
    // Balance damage independently of launch velocity. Read the same reference
    // rows as the equipped weapons so future table edits stay in sync.
    const float Damage = ActiveWeapon.HorizontalKnockback / KnockbackSpeedPerArmorDamage;
    if (ActiveWeapon.WeaponType == EDDWeaponType::Spin)
    {
        const FDDWeaponRow* Light = WeaponTable ? WeaponTable->FindRow<FDDWeaponRow>(TEXT("Bat"), TEXT("SpinDamage"), false) : nullptr;
        return Light ? .75f * Light->HorizontalKnockback / KnockbackSpeedPerArmorDamage : Damage;
    }
    if (ActiveWeapon.WeaponType == EDDWeaponType::ChargeShield)
    {
        const FDDWeaponRow* Fist = WeaponTable ? WeaponTable->FindRow<FDDWeaponRow>(TEXT("Unarmed"), TEXT("ChargeDamage"), false) : nullptr;
        return (Fist && Fist->HorizontalKnockback > 0.f ? Fist->HorizontalKnockback / KnockbackSpeedPerArmorDamage : Damage) * GetChargePower();
    }
    return Damage;
}

void UCombatComponent::PerformHitCheck()
{
    AActor* Attacker = GetOwner();
    const int32 CheckedAttackID = AttackData.AttackID;
    const EAttackState CheckedPhase = AttackData.Phase;
    const FVector Start = Attacker->GetActorLocation() + FVector(0, 0, ActiveWeapon.TraceHeight);
    const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CombatHitCheck), false, Attacker);
    TArray<FHitResult> Hits;
    const bool bSpin = ActiveWeapon.WeaponType == EDDWeaponType::Spin
        || ActiveWeapon.WeaponType == EDDWeaponType::Unarmed;
    if (WeaponHitDetection) { WeaponHitDetection->CollectHits(Hits); }
    if (Hits.IsEmpty()) { return; }
    const float BaseArmorDamage = GetBaseArmorDamage();
    const float ChargePower = GetChargePower();
    for (auto It = NextSpinHitTimes.CreateIterator(); bSpin && It; ++It)
    {
        if (!It.Key().IsValid() || It.Value() <= ServerTime()) { It.RemoveCurrent(); }
    }

    for (const FHitResult& Hit : Hits)
    {
        // Listeners can cancel the attack while handling a confirmed hit.
        if (AttackData.AttackID != CheckedAttackID || AttackData.Phase != CheckedPhase
            || !CanMaintainAttack())
        {
            break;
        }

        ACharacter* Target = Cast<ACharacter>(Hit.GetActor());
        if (!IsValid(Target) || Target == Attacker) { continue; }
        if (ActiveWeapon.bConstrainMeshHitsToAttackBounds)
        {
            const FVector Delta = Target->GetActorLocation() - Start;
            if (Delta.SizeSquared2D() > FMath::Square(ActiveWeapon.Range)) { continue; }
            // The attack pose turns with the moving character; so does its front arc.
            const float Facing = Attacker->GetActorRotation().Yaw;
            if (ActiveWeapon.WeaponType != EDDWeaponType::Spin
                && !DDCombat::IsInSweptSector(Delta, Facing, ActiveWeapon.Range,
                    ActiveWeapon.AttackArcDegrees, 0.f, 1.f)) { continue; }
        }
        const TWeakObjectPtr<AActor> TargetKey(Target);
        if (bSpin)
        {
            const double* NextHit = NextSpinHitTimes.Find(TargetKey);
            if (NextHit && ServerTime() + KINDA_SMALL_NUMBER < *NextHit) { continue; }
        }
        else if (HitActors.Contains(TargetKey)) { continue; }

        UCombatComponent* TargetCombat = Target->FindComponentByClass<UCombatComponent>();
        if (!TargetCombat || !TargetCombat->CanMaintainAttack()) { continue; }

        // Visibility-blocking geometry between the attacker and target prevents the hit.
        FHitResult Obstruction;
        if (GetWorld()->LineTraceSingleByChannel(Obstruction, Start, Target->GetActorLocation(),
                ECC_Visibility, QueryParams) && Obstruction.GetActor() != Target)
        {
            continue;
        }

        if (bSpin) { NextSpinHitTimes.Add(TargetKey, GetNextRepeatHitTime()); }
        else { HitActors.Add(TargetKey); }
        UArmorComponent* TargetArmor = Target->FindComponentByClass<UArmorComponent>();
        const FArmorSnapshot PreHitArmor = TargetArmor ? TargetArmor->GetPreHitSnapshot() : FArmorSnapshot{};
        const bool bBlocked = TargetCombat->IsBlockingAttackFrom(Attacker);
        // Record before damage/knockback callbacks can trigger elimination. Guards count too.
        if (const APawn* AttackingPawn = Cast<APawn>(Attacker))
        {
            TargetCombat->RecordLastHit(AttackingPawn->GetPlayerState());
        }
        // Capture before knockback moves the target. Initial overlaps have no reliable contact point.
        const FVector ImpactLocation = Hit.bStartPenetrating || Hit.ImpactPoint.ContainsNaN()
            ? Target->GetActorLocation() + FVector(0, 0, ActiveWeapon.TraceHeight) : FVector(Hit.ImpactPoint);
        // The defender takes no damage or launch; shield parries reflect the incoming attack.
        bool bParried = bBlocked && TargetCombat->ParryWindowEnd >= ServerTime();
#if !UE_BUILD_SHIPPING
        bParried |= TargetCombat->bDebugForceParry;
#endif
        if (bParried)
        {
            TargetCombat->ParryWindowEnd = -1.0;
            const bool bReflect = TargetCombat->EquippedWeapon.WeaponType == EDDWeaponType::ChargeShield;
            TargetCombat->bHasStoredParryBuff = !bReflect;
            // Snapshot before cancellation/delegates can change attack or equipment state.
            const FDDWeaponRow IncomingWeapon = ActiveWeapon;
            bool bIncomingCounter = TargetCombat->IsInCounterWindow();
#if !UE_BUILD_SHIPPING
            bIncomingCounter |= bDebugForceCounter;
#endif
            const float IncomingDamageMultiplier = (bIncomingCounter ? CounterDamageMultiplier : 1.f)
                * (bHasStoredParryBuff ? ParryDamageMultiplier : 1.f);
            const float IncomingArmorDamage = BaseArmorDamage * IncomingDamageMultiplier;
            const float IncomingKnockbackMultiplier = (bIncomingCounter ? CounterKnockbackMultiplier : 1.f)
                * (bHasStoredParryBuff ? ParryKnockbackMultiplier : 1.f) * ChargePower;
            if (bReflect) { bHasStoredParryBuff = false; }
            Target->ForceNetUpdate();
            ParryAttackLockedUntil = ServerTime() + TargetCombat->ParryAttackLockDuration;
            CancelAttack();
            GetOwner()->ForceNetUpdate();
            MulticastHitEffect(ImpactLocation, true, 1.f, true);
            PlayConfirmedHitSound(ImpactLocation, 0.f, true);
            OnServerHitConfirmed.Broadcast(CheckedAttackID, Target, Hit);
            OnServerHitWithArmorSnapshot.Broadcast(CheckedAttackID, Target, Hit, PreHitArmor);
            if (bReflect && IsValid(TargetCombat) && IsValid(Attacker))
            {
                TargetCombat->ReflectParriedAttack(this, IncomingWeapon,
                    IncomingArmorDamage, IncomingKnockbackMultiplier);
            }
            break;
        }
        bool bCounter = TargetCombat->IsInCounterWindow();
#if !UE_BUILD_SHIPPING
        bCounter |= bDebugForceCounter;
#endif
        const bool bEnhanced = bHasStoredParryBuff;
        // Consume on the next actual target hit, not on a miss or a parried attack.
        // A held spin cannot retain this bonus indefinitely or apply it to several targets.
        if (bEnhanced)
        {
            bHasStoredParryBuff = false;
            GetOwner()->ForceNetUpdate();
        }
        const float DamageMultiplier = (bBlocked ? BlockDamageMultiplier : 1.f)
            * (bCounter ? CounterDamageMultiplier : 1.f)
            * (bEnhanced ? ParryDamageMultiplier : 1.f);
        const float ArmorDamage = BaseArmorDamage * DamageMultiplier;
        if (IsValid(TargetArmor)) { TargetArmor->ApplyDurabilityDamage(ArmorDamage); }
        if (!IsValid(Target) || !IsValid(TargetCombat)) { continue; }
        const FArmorSnapshot PostHitArmor = IsValid(TargetArmor) ? TargetArmor->GetPreHitSnapshot() : PreHitArmor;
        bool bFinisher = IsValid(TargetArmor)
            && PreHitArmor.BodyAccumulatedDamage >= TargetCombat->BodyDurabilityLimit;
#if !UE_BUILD_SHIPPING
        bFinisher |= bDebugForceFinish;
#endif
        // Guard state suppresses finishers, including rear hits and the debug override.
        bFinisher = bFinisher && !TargetCombat->IsBlocking();
        if (UKnockbackComponent* Knockback = Target->FindComponentByClass<UKnockbackComponent>())
        {
            const FVector Direction = Knockback->CalculateKnockbackDirection(Attacker->GetActorLocation());
            const float Weight = FMath::Max(0.f, PreHitArmor.CurrentWeight);
            const float WeightMultiplier = 1.f / (1.f + Weight / KnockbackWeightReference);
            const float KnockbackMultiplier = WeightMultiplier * ChargePower * (bBlocked ? BlockKnockbackMultiplier : 1.f)
                * (bCounter ? CounterKnockbackMultiplier : 1.f)
                * (bEnhanced ? ParryKnockbackMultiplier : 1.f)
                * (bFinisher ? TargetCombat->FinisherKnockbackMultiplier : 1.f);
            Knockback->ApplyKnockback(
                Direction, ActiveWeapon.HorizontalKnockback * KnockbackMultiplier,
                ActiveWeapon.VerticalKnockback * KnockbackMultiplier);
        }
        const float DurabilityLost = FMath::Max(0.f, PreHitArmor.CurrentDurability - PostHitArmor.CurrentDurability)
            + FMath::Max(0.f, PostHitArmor.BodyAccumulatedDamage - PreHitArmor.BodyAccumulatedDamage);
        const bool bArmorBroken = PostHitArmor.RemainingParts.Num() < PreHitArmor.RemainingParts.Num();
        MulticastHitEffect(ImpactLocation, bBlocked, HitEffectScaling.Evaluate(DurabilityLost, bArmorBroken), false);
        PlayConfirmedHitSound(ImpactLocation, DurabilityLost, bBlocked);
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
    if (bTerrainHeld) { return; }
    UpdateSwingSound(Elapsed);
    if (ActiveWeapon.WeaponType == EDDWeaponType::Spin || ActiveWeapon.WeaponType == EDDWeaponType::Unarmed
        || ActiveWeapon.WeaponType == EDDWeaponType::ChargeShield)
    {
        if (!bHeldAttack) { EndAttack(); return; }
        if (Elapsed >= ActiveWeapon.Windup && AttackData.Phase != EAttackState::Active)
        {
            AttackData.Phase = EAttackState::Active;
            NotifyAttackStateChanged();
            GetOwner()->ForceNetUpdate();
        }
        return;
    }
    const EAttackState PreviousPhase = AttackData.Phase;
    if (Elapsed >= ActiveWeapon.Windup && ActiveWeapon.WeaponType == EDDWeaponType::TerrainHammer && !bTerrainStruck)
    {
        bTerrainStruck = true;
        DestroyForwardTerrain();
    }
    if (Elapsed >= AttackData.Duration) { EndAttack(); return; }
    const EAttackState Phase = Elapsed < ActiveWeapon.Windup ? EAttackState::Windup
        : Elapsed < ActiveWeapon.Windup + ActiveWeapon.ActiveTime ? EAttackState::Active
        : EAttackState::Recovery;
    if (Phase != PreviousPhase)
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
    return AttackData.Phase != EAttackState::Idle
        && (AttackData.Duration == 0.f || ServerTime() < AttackData.ServerStartTime + AttackData.Duration);
}

void UCombatComponent::SetCombatEnabled(bool bEnabled)
{
    if (!GetOwner()->HasAuthority()) { return; }
    bCombatEnabled = bEnabled;
    if (!bEnabled) { SetBlocking(false); CancelAttack(); ResetSpecialCombatState(); }
    GetOwner()->ForceNetUpdate();
}

void UCombatComponent::SetEliminated(bool bNewEliminated)
{
    if (!GetOwner()->HasAuthority()) { return; }
    if (!bNewEliminated) { ClearLastHitInfo(); } // New round / reused pawn. Preserve history on death.
    ResetSpecialCombatState();
    bEliminated = bNewEliminated;
    if (bEliminated) { SetBlocking(false); CancelAttack(); }
    GetOwner()->ForceNetUpdate();
}

void UCombatComponent::EndAttack()
{
    if (!GetOwner()->HasAuthority()) { return; }
    AttackData.Phase = EAttackState::Idle;
    bHeldAttack = false;
    bTerrainHeld = false;
    PendingTerrainZones.Reset();
    HitActors.Reset();
    NotifyAttackStateChanged();
    GetOwner()->ForceNetUpdate();
}

void UCombatComponent::CancelAttack()
{
    AttackData.bChargeReleased = false;
    EndAttack();
}

void UCombatComponent::OnRep_AttackState() { NotifyAttackStateChanged(); }

void UCombatComponent::GetAttackPlayback(FName& Slot, float& BlendIn, float& BlendOut, float& StartPosition, bool& bLoop) const
{
    Slot = TEXT("DefaultSlot");
    BlendIn = BlendOut = .25f;
    StartPosition = 0.f;
    bLoop = false;
    const FDDWeaponRow* Row = WeaponTable ? WeaponTable->FindRow<FDDWeaponRow>(AttackData.WeaponID, TEXT("Playback"), false) : nullptr;
    if (!Row || !Row->AttackAnimation) { return; }
    const bool bSpin = Row->WeaponType == EDDWeaponType::Spin;
    bLoop = bSpin || Row->WeaponType == EDDWeaponType::Unarmed || Row->WeaponType == EDDWeaponType::ChargeShield;
    if (bSpin) { Slot = TEXT("FullBody"); }
    const float Length = Row->AttackAnimation->GetPlayLength();
    const float Elapsed = FMath::Max(0.f, float(ServerTime() - AttackData.ServerStartTime));
    // The first animation update starts after the server clock has already advanced.
    if (Length > KINDA_SMALL_NUMBER)
    {
        StartPosition = bLoop ? FMath::Fmod(float(Row->GetHeldClipTime(Elapsed)), Length) : FMath::Min(Elapsed, Length - KINDA_SMALL_NUMBER);
    }
    if (Row->WeaponType == EDDWeaponType::TerrainHammer && AttackData.Duration == 0.f)
    {
        StartPosition = FMath::Min(StartPosition, TerrainHoldTime(*Row));
    }
    BlendIn = FMath::Clamp(Row->Windup - Elapsed, .035f, bSpin ? .06f : .09f);
    BlendOut = bLoop ? .12f : FMath::Min(.16f, Row->Recovery * .6f);
}

void UCombatComponent::NotifyAttackStateChanged()
{
    AttackID = AttackData.AttackID;
    AttackState = AttackData.Phase;
    AttackStartTime = AttackData.ServerStartTime;
    // Gameplay publishes state; animation/UI systems subscribe and choose presentation.
    if (EquippedWeapon.WeaponType == EDDWeaponType::TerrainHammer)
    {
        if (AttackState == EAttackState::Idle) { UpdateTerrainMontage(0.f); }
        UpdateTerrainFeedback();
    }
    UpdateAttackEffect();
    OnAttackStateChanged.Broadcast(AttackData);
    if (GetOwner()->HasAuthority()) { UpdateTerrainWarnings(); }
}

void UCombatComponent::MulticastHitEffect_Implementation(FVector_NetQuantize Location, bool bGuarded, float DamageScale, bool bParried)
{
    if (!GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) { return; }
    UNiagaraSystem* Effect = bParried && ParryEffect ? ParryEffect : (bGuarded ? GuardHitEffect : HitEffect);
    FVector EffectLocation = Location;
    const bool bUseParryOffset = bParried && ParryEffect;
    const bool bUseHitOffset = !bParried && !bGuarded;
    if (bUseParryOffset || bUseHitOffset)
    {
        // Cosmetic offset is evaluated per client; authoritative contact position is unchanged.
        const float CameraOffset = bUseParryOffset ? ParryEffectCameraOffset : HitEffectCameraOffset;
        EffectLocation.Z += bUseParryOffset ? ParryEffectHeightOffset : HitEffectHeightOffset;
        if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
        {
            if (PC->IsLocalController())
            {
                FVector CameraLocation;
                FRotator CameraRotation;
                PC->GetPlayerViewPoint(CameraLocation, CameraRotation);
                const FVector ToCamera = CameraLocation - EffectLocation;
                const float Offset = FMath::Min(FMath::Max(0.f, CameraOffset), ToCamera.Size() * 0.25f);
                EffectLocation += ToCamera.GetSafeNormal() * Offset;
            }
        }
    }
    if (Effect)
    {
        // Set before activation, including pooled components. World-space sprites
        // need an explicit size parameter instead of component scale.
        if (UNiagaraComponent* FX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Effect, EffectLocation,
            FRotator::ZeroRotator, FVector::OneVector, true, false, ENCPoolMethod::AutoRelease))
        {
            FX->SetVariableFloat(TEXT("User.HitEffectScale"), FMath::Max(.01f, CombatEffectScale * DamageScale));
            FX->Activate(true);
        }
    }
}

void UCombatComponent::UpdateAttackEffect()
{
    if (!GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) { return; }
    GetWorld()->GetTimerManager().ClearTimer(AttackEffectTimer);
    // Phase changes and newly replicated attacks must never inherit the previous rush.
    ResetChargeTrail();
    if (AttackData.Phase == EAttackState::Idle)
    {
        ResetSwingTrails();
    }
}

void UCombatComponent::PlayAttackEffect(int32 ExpectedAttackID)
{
    if (!IsValid(GetOwner()) || !AttackEffect || AttackData.AttackID != ExpectedAttackID
        || AttackData.Phase == EAttackState::Idle || AttackData.Phase == EAttackState::Recovery) { return; }
    const FDDWeaponRow* Row = WeaponTable ? WeaponTable->FindRow<FDDWeaponRow>(AttackData.WeaponID, TEXT("AttackVFX")) : nullptr;
    const FDDWeaponRow Data = Row ? *Row : FDDWeaponRow();
    const FVector Location = GetOwner()->GetActorLocation()
        + GetOwner()->GetActorForwardVector() * Data.Range * 0.5f + FVector(0, 0, Data.TraceHeight);
    UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), AttackEffect, Location,
        GetOwner()->GetActorRotation(), FVector(CombatEffectScale), true, true, ENCPoolMethod::AutoRelease);
}

UProceduralMeshComponent* UCombatComponent::CreateTrailMesh(FName Name)
{
    if (!SwingTrailMaterial)
    {
        SwingTrailMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CombatVFX/M_SwingTrail.M_SwingTrail"));
        if (!SwingTrailMaterial) { return nullptr; }
    }
    UProceduralMeshComponent* Trail = NewObject<UProceduralMeshComponent>(GetOwner(), Name);
    Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Trail->SetGenerateOverlapEvents(false);
    Trail->SetCanEverAffectNavigation(false);
    Trail->SetCastShadow(false);
    Trail->RegisterComponent();
    Trail->SetMaterial(0, SwingTrailMaterial);
    return Trail;
}

void UCombatComponent::ResetChargeTrail()
{
    ChargeTrail.Reset();
    if (ChargeTrailMesh) { ChargeTrailMesh->SetVisibility(false); }
}

void UCombatComponent::ResetSwingTrails()
{
    MeshTrail.Reset();
    OffhandTrail.Reset();
    if (SwingTrail) { SwingTrail->SetVisibility(false); }
    if (OffhandSwingTrail) { OffhandSwingTrail->SetVisibility(false); }
}

void UCombatComponent::UpdateSwingTrail()
{
    if (!GetWorld() || GetNetMode() == NM_DedicatedServer) { return; }
    if (AttackData.Phase == EAttackState::Idle) { return; }
    const FDDWeaponRow& Row = EquippedWeapon;
    if (!EquippedWeaponMesh || WeaponID != AttackData.WeaponID || !EquippedWeaponMesh->GetStaticMesh()
        || (Row.WeaponType != EDDWeaponType::Light && Row.WeaponType != EDDWeaponType::Heavy
            && Row.WeaponType != EDDWeaponType::Spin))
    {
        ResetSwingTrails();

        // Simulated proxies have no local input. Drive their wake from replicated movement.
        ACharacter* Character = Cast<ACharacter>(GetOwner());
        if (Row.WeaponType == EDDWeaponType::ChargeShield && WeaponID == AttackData.WeaponID
            && AttackData.Phase == EAttackState::Active && Character && Character->GetCharacterMovement())
        {
            if (!ChargeTrailMesh) { ChargeTrailMesh = CreateTrailMesh(TEXT("ShieldChargeTrail")); }
            if (ChargeTrailMesh)
            {
                const float MaxSpeed = FMath::Max(1.f, Character->GetCharacterMovement()->MaxWalkSpeed);
                const float Intensity = float(Character->GetVelocity().Size2D()) / MaxSpeed;
                ChargeTrail.Update(*Character, *ChargeTrailMesh, ServerTime(), Intensity);
            }
        }
        else if (ChargeTrailMesh && ChargeTrailMesh->IsVisible()) { ResetChargeTrail(); }
        return;
    }
    if (!SwingTrail) { SwingTrail = CreateTrailMesh(TEXT("WeaponSwingTrail")); }
    if (!SwingTrail) { return; }
    MeshTrail.Update(*SwingTrail, *EquippedWeaponMesh, Row, AttackData.AttackID,
        ServerTime(), AttackData.Phase == EAttackState::Active);
    if (Row.WeaponType == EDDWeaponType::Spin && OffhandWeaponMesh && OffhandWeaponMesh->GetStaticMesh())
    {
        if (!OffhandSwingTrail) { OffhandSwingTrail = CreateTrailMesh(TEXT("OffhandSwingTrail")); }
        if (OffhandSwingTrail)
        {
            OffhandTrail.Update(*OffhandSwingTrail, *OffhandWeaponMesh, Row, AttackData.AttackID,
                ServerTime(), AttackData.Phase == EAttackState::Active);
        }
    }
}

void UCombatComponent::RecordLastHit(APlayerState* Attacker)
{
    const APawn* Victim = Cast<APawn>(GetOwner());
    if (!Victim || !Victim->HasAuthority() || !GetWorld() || !IsValid(Attacker)
        || Attacker->GetWorld() != GetWorld() || Attacker == Victim->GetPlayerState()) return;
    LastHitAttacker = Attacker;
    LastHitServerTime = ServerTime();
    bHasLastHitInfo = true;
}

bool UCombatComponent::GetLastHitInfo(APlayerState*& OutAttacker, double& OutServerHitTime) const
{
    OutAttacker = nullptr;
    OutServerHitTime = 0.0;
    if (!GetOwner() || !GetOwner()->HasAuthority() || !bHasLastHitInfo || !LastHitAttacker.IsValid()) return false;
    OutAttacker = LastHitAttacker.Get();
    OutServerHitTime = LastHitServerTime;
    return true;
}

void UCombatComponent::ClearLastHitInfo()
{
    if (!GetOwner() || !GetOwner()->HasAuthority()) return;
    LastHitAttacker.Reset();
    LastHitServerTime = 0.0;
    bHasLastHitInfo = false;
}

void UCombatComponent::ResetSpecialCombatState()
{
#if !UE_BUILD_SHIPPING
    bDebugForceCounter = false;
    bDebugForceParry = false;
    bDebugForceFinish = false;
#endif
    bHasStoredParryBuff = false;
    ParryWindowEnd = -1.0;
    NextParryTime = 0.0;
    ParryAttackLockedUntil = 0.0;
    NextTerrainAttackTime = 0.0;
}

#if !UE_BUILD_SHIPPING
void UCombatComponent::ExecuteSpecialDebugCommand(const FString& Command, const TArray<FString>& Args, UWorld* World)
{
    const bool bParry = Command == TEXT("Parry");
    if (Args.Num() > 1 || (bParry && Args.Num() != 1)
        || (Args.Num() == 1 && Args[0] != TEXT("0") && Args[0] != TEXT("1")
            && !(bParry && Args[0] == TEXT("2"))))
    {
        UE_LOG(LogTemp, Warning, TEXT("Usage: Counter [1|0], Parry 1|2|0, Finish [1|0]"));
        return;
    }
    APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
    APawn* Pawn = Controller && Controller->IsLocalController() ? Controller->GetPawn() : nullptr;
    UCombatComponent* Combat = Pawn && Pawn->HasAuthority() ? Pawn->FindComponentByClass<UCombatComponent>() : nullptr;
    if (!Combat)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s requires a local pawn on the listen server or standalone."), *Command);
        return;
    }
    const int32 Mode = Args.Num() == 0 ? 1 : FCString::Atoi(*Args[0]);
    if (Mode != 0 && !Combat->CanMaintainAttack())
    {
        Controller->ClientMessage(TEXT("Combat must be enabled on a living, equipped pawn."));
        return;
    }
    if (Command == TEXT("Counter")) { Combat->bDebugForceCounter = Mode != 0; }
    else if (Command == TEXT("Finish")) { Combat->bDebugForceFinish = Mode != 0; }
    else
    {
        Combat->bDebugForceParry = Mode == 1;
        Combat->bHasStoredParryBuff = Mode == 2;
        Combat->ParryWindowEnd = -1.0;
        Combat->NextParryTime = 0.0;
        Combat->ParryAttackLockedUntil = 0.0;
        Combat->CancelAttack();
        Combat->SetBlocking(false);
        if (Mode == 1)
        {
            Combat->SetBlocking(true);
            Combat->bDebugGuardLocked = Combat->IsBlocking();
        }
    }
    Pawn->ForceNetUpdate();
    const FString Message = FString::Printf(TEXT("%s %d applied to %s"), *Command, Mode, *Pawn->GetName());
    Controller->ClientMessage(Message);
    UE_LOG(LogTemp, Display, TEXT("%s"), *Message);
}
#endif

void UCombatComponent::PlayConfirmedHitSound(const FVector& Location, float AppliedDamage, bool bGuarded)
{
    if (!GetOwner() || !GetOwner()->HasAuthority()) { return; }
    // Snapshot from the equipped row: selection remains correct even if the weapon changes after this hit.
    USoundBase* Sound = bGuarded ? GuardSound.Get() : ActiveWeapon.HitSound.Get();
    if (!Sound) { return; }
    const float DamageRatio = FMath::Max(0.f, AppliedDamage) / FMath::Max(1.f, HitSoundReferenceDamage);
    const float Volume = bGuarded ? GuardSoundVolume
        : ActiveWeapon.HitSoundVolume * FMath::Clamp(FMath::Sqrt(DamageRatio), 0.45f, 1.4f);
    const float Pitch = bGuarded ? 1.f : ActiveWeapon.HitSoundPitch;
    if (!FMath::IsFinite(Volume) || !FMath::IsFinite(Pitch) || Volume <= 0.f) { return; }
    MulticastHitSound(Sound, Location, FMath::Clamp(Volume, 0.f, 2.f), FMath::Clamp(Pitch, 0.25f, 4.f));
}

void UCombatComponent::MulticastHitSound_Implementation(USoundBase* Sound, FVector_NetQuantize Location, float Volume, float Pitch)
{
    if (!Sound || !GetWorld() || GetNetMode() == NM_DedicatedServer) { return; }
    UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, FRotator::ZeroRotator,
        Volume, Pitch, 0.f, HitSoundAttenuation, HitSoundConcurrency, GetOwner());
}

void UCombatComponent::UpdateSwingSound(double Elapsed)
{
    if (Elapsed < ActiveWeapon.Windup || !ActiveWeapon.SwingSound) { return; }
    const bool bSpin = ActiveWeapon.WeaponType == EDDWeaponType::Spin
        || ActiveWeapon.WeaponType == EDDWeaponType::Unarmed;
    if (bSpin ? (!bHeldAttack || ServerTime() < NextSwingSoundTime) : bPlayedSwingSound) { return; }
    // Neither path catches up missed repeats with a burst of sounds after a slow server frame.
    if (bSpin && ActiveWeapon.AttackAnimation)
    {
        // Sound each punch or half turn of the animation, including while it speeds up.
        const int32 Beat = FMath::FloorToInt32((ActiveWeapon.GetHeldClipTime(Elapsed) - ActiveWeapon.Windup) / ActiveWeapon.AttackInterval);
        if (Beat <= LastSwingBeat) { return; }
        LastSwingBeat = Beat;
    }
    else
    {
        NextSwingSoundTime = ServerTime() + (FMath::IsFinite(ActiveWeapon.SpinSwingSoundInterval)
            ? FMath::Max(0.1f, ActiveWeapon.SpinSwingSoundInterval) : 0.35f);
    }
    bPlayedSwingSound = true;
    if (!FMath::IsFinite(ActiveWeapon.SwingSoundVolume) || !FMath::IsFinite(ActiveWeapon.SwingSoundPitch)
        || ActiveWeapon.SwingSoundVolume <= 0.f) { return; }
    const FVector Location = GetOwner()->GetActorLocation() + FVector(0.f, 0.f, ActiveWeapon.TraceHeight);
    // This runs in the authoritative phase update, independently of hit detection.
    MulticastHitSound(ActiveWeapon.SwingSound, Location,
        FMath::Clamp(ActiveWeapon.SwingSoundVolume, 0.f, 2.f),
        FMath::Clamp(ActiveWeapon.SwingSoundPitch, 0.25f, 4.f));
}

bool UCombatComponent::IsShieldCharging() const
{
    return EquippedWeapon.WeaponType == EDDWeaponType::ChargeShield && AttackData.Phase != EAttackState::Idle;
}

UAnimMontage* UCombatComponent::FindAttackMontage(UAnimInstance*& OutAnim) const
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    OutAnim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
    UAnimMontage* Montage = OutAnim ? OutAnim->GetCurrentActiveMontage() : nullptr;
    return Montage && EquippedWeapon.AttackAnimation
        && Montage->GetFirstAnimReference() == EquippedWeapon.AttackAnimation.Get() ? Montage : nullptr;
}

void UCombatComponent::UpdateHeldMontage(float DeltaTime)
{
    UAnimInstance* Anim = nullptr;
    UAnimMontage* Montage = FindAttackMontage(Anim);
    const double Now = ServerTime() - AttackData.ServerStartTime;
    const double Last = FMath::Max(0., Now - DeltaTime);
    if (!Montage || Now <= Last) { return; }
    // The average speed over this frame keeps the clip on the curve at any frame rate.
    Anim->Montage_SetPlayRate(Montage, float((EquippedWeapon.GetHeldClipTime(Now) - EquippedWeapon.GetHeldClipTime(Last)) / (Now - Last)));
}

void UCombatComponent::UpdateTerrainMontage(float DeltaTime)
{
    UAnimInstance* Anim = nullptr;
    UAnimMontage* Montage = FindAttackMontage(Anim);
    if (!Montage) { return; }

    // Pause only this attack, leaving locomotion and the rest of the AnimBP live.
    if (AttackData.Phase == EAttackState::Idle)
    {
        Anim->Montage_Stop(.10f, Montage);
        return;
    }
    const float Time = FMath::Max(0.f, float(ServerTime() - AttackData.ServerStartTime));
    const float Hold = TerrainHoldTime(EquippedWeapon);
    if (IsTerrainCharging())
    {
        if (Time >= Hold && Anim->Montage_IsPlaying(Montage))
        {
            Anim->Montage_SetPosition(Montage, Hold);
            Anim->Montage_Pause(Montage);
        }
    }
    else if (!Anim->Montage_IsPlaying(Montage))
    {
        // Mesh evaluation advances one more frame after the combat tick.
        Anim->Montage_SetPosition(Montage, FMath::Max(0.f, Time - DeltaTime));
        Anim->Montage_Resume(Montage);
    }
}

bool UCombatComponent::IsTerrainCharging() const
{
    return EquippedWeapon.WeaponType == EDDWeaponType::TerrainHammer
        && AttackData.Phase == EAttackState::Windup && AttackData.Duration == 0.f;
}

float UCombatComponent::GetTerrainChargeProgress() const
{
    return IsTerrainCharging() ? FMath::Clamp(float(ServerTime() - AttackData.ServerStartTime)
        / FMath::Max(0.1f, EquippedWeapon.FullChargeTime), 0.f, 1.f) : 0.f;
}

float UCombatComponent::TerrainCooldownSeconds() const
{
    const FDDWeaponCooldownRow* Tuning = WeaponCooldownTable
        ? WeaponCooldownTable->FindRow<FDDWeaponCooldownRow>(WeaponID, TEXT("TerrainCooldown"), false) : nullptr;
    return Tuning && FMath::IsFinite(Tuning->CooldownSeconds)
        ? FMath::Max(0.f, Tuning->CooldownSeconds) : FDDWeaponCooldownRow().CooldownSeconds;
}

void UCombatComponent::ClearTerrainPreview()
{
    for (const TWeakObjectPtr<ADDArenaZone>& Zone : PreviewTerrainZones)
    {
        if (Zone.IsValid()) { Zone->SetHammerPreview(nullptr); }
    }
    PreviewTerrainZones.Reset();
    NextTerrainPreviewUpdate = 0.;
}

void UCombatComponent::UpdateTerrainFeedback()
{
    if (GetNetMode() == NM_DedicatedServer) { return; }
    const double Now = ServerTime();
    const double Remaining = NextTerrainAttackTime - Now;
    if (TerrainCooldownMaterial)
    {
        const float Alpha = Remaining <= 0. ? 1.f
            : 1.f - FMath::Clamp(float(Remaining) / FMath::Max(KINDA_SMALL_NUMBER, TerrainCooldownSeconds()), 0.f, 1.f);
        if (LastCooldownAlpha != Alpha)
        {
            // Keep the equipped hammer's metallic highlights. HSV avoids a brown midpoint.
            const FLinearColor Tint = FLinearColor::LerpUsingHSV(
                FLinearColor(1.f, .012f, .005f), FLinearColor(.025f, .95f, .09f), Alpha);
            TerrainCooldownMaterial->SetVectorParameterValue(TEXT("DiffuseColor"), Tint);
            LastCooldownAlpha = Alpha;
        }
    }

    const APawn* Pawn = Cast<APawn>(GetOwner());
    if (!Pawn || !Pawn->IsLocallyControlled() || !CanAttack() || !TerrainHammerMaterial)
    {
        ClearTerrainPreview();
        return;
    }
    if (Now < NextTerrainPreviewUpdate) { return; }
    NextTerrainPreviewUpdate = Now + .05;
    if (!TerrainPreviewMaterial)
    {
        TerrainPreviewMaterial = UMaterialInstanceDynamic::Create(TerrainHammerMaterial, this);
        TerrainPreviewMaterial->SetVectorParameterValue(TEXT("DiffuseColor"), FLinearColor(1.5f, .24f, .008f));
    }
    const TSet<ADDArenaZone*> Zones = FindForwardTerrainZones();
    for (const TWeakObjectPtr<ADDArenaZone>& Zone : PreviewTerrainZones)
    {
        if (Zone.IsValid() && !Zones.Contains(Zone.Get())) { Zone->SetHammerPreview(nullptr); }
    }
    PreviewTerrainZones.Reset();
    for (ADDArenaZone* Zone : Zones)
    {
        Zone->SetHammerPreview(TerrainPreviewMaterial);
        PreviewTerrainZones.Add(Zone);
    }
}

TSet<ADDArenaZone*> UCombatComponent::FindForwardTerrainZones() const
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!Character || !GetWorld()) { return {}; }
    const FVector Foot = Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const FVector Forward = FRotator(0.f, Character->GetActorRotation().Yaw, 0.f).Vector();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TerrainHammer), false, Character);
    FHitResult Underfoot;
    GetWorld()->LineTraceSingleByChannel(Underfoot, Foot + FVector(0,0,30), Foot - FVector(0,0,120), ECC_Visibility, Params);
    ADDArenaZone* StandingZone = Cast<ADDArenaZone>(Underfoot.GetActor());
    float Range = bTerrainHeld ? ActiveWeapon.Range : EquippedWeapon.Range;
    FHitResult Wall;
    if (GetWorld()->LineTraceSingleByChannel(Wall, Foot + FVector(0,0,65), Foot + Forward * Range + FVector(0,0,65), ECC_Visibility, Params)
        && FMath::Abs(Wall.ImpactNormal.Z) < 0.5f)
    {
        Range = FMath::Min(Range, Wall.Distance);
    }
    TSet<ADDArenaZone*> Zones;
    const int32 Samples = FMath::Clamp(FMath::CeilToInt(Range / 25.f), 1, 128);
    for (int32 I = 1; I <= Samples; ++I)
    {
        const FVector Point = Foot + Forward * (Range * float(I) / Samples);
        FHitResult Ground;
        if (!GetWorld()->LineTraceSingleByChannel(Ground, Point + FVector(0,0,60), Point - FVector(0,0,150), ECC_Visibility, Params)) { continue; }
        ADDArenaZone* Zone = Cast<ADDArenaZone>(Ground.GetActor());
        if (IsValid(Zone) && Zone != StandingZone && Zone->GetZoneData().State != EZoneState::Collapsed) { Zones.Add(Zone); }
    }
    return Zones;
}

void UCombatComponent::ClearTerrainWarnings()
{
    for (const TWeakObjectPtr<ADDArenaZone>& Zone : WarnedTerrainZones)
    {
        if (Zone.IsValid()) { Zone->SetHammerWarning(GetOwner(), false); }
    }
    WarnedTerrainZones.Reset();
}

void UCombatComponent::UpdateTerrainWarnings()
{
    if (!GetOwner()->HasAuthority()) { return; }
    if (!bTerrainHeld || !IsTerrainCharging() || !CanMaintainAttack())
    {
        ClearTerrainWarnings();
        return;
    }
    const TSet<ADDArenaZone*> CurrentZones = FindForwardTerrainZones();
    for (const TWeakObjectPtr<ADDArenaZone>& Zone : WarnedTerrainZones)
    {
        if (Zone.IsValid() && !CurrentZones.Contains(Zone.Get())) { Zone->SetHammerWarning(GetOwner(), false); }
    }
    WarnedTerrainZones.Reset();
    for (ADDArenaZone* Zone : CurrentZones)
    {
        Zone->SetHammerWarning(GetOwner(), true);
        WarnedTerrainZones.Add(Zone);
    }
}

// Uses the same last-hit record as melee hits, so KillCreditWindowSeconds covers both.
static void CreditPlayersOnZone(const ACharacter& Attacker, const ADDArenaZone& Zone)
{
    constexpr float HalfHeight = 150.f; // Also reaches players jumping above the tile.
    const FBox Tile = Zone.GetRootComponent()->Bounds.GetBox();
    const FVector Center(Tile.GetCenter().X, Tile.GetCenter().Y, Tile.Max.Z + HalfHeight);
    const FVector Extent(Tile.GetExtent().X, Tile.GetExtent().Y, HalfHeight);
    TArray<FOverlapResult> Overlaps;
    Attacker.GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(Extent));
    for (const FOverlapResult& Overlap : Overlaps)
    {
        const AActor* Victim = Overlap.GetActor();
        // Players only leaning over from an intact neighboring tile keep their footing.
        if (!Victim || !Tile.IsInsideXY(Victim->GetActorLocation())) { continue; }
        if (UCombatComponent* Combat = Victim->FindComponentByClass<UCombatComponent>())
        {
            Combat->RecordLastHit(Attacker.GetPlayerState());
        }
    }
}

void UCombatComponent::DestroyForwardTerrain()
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!Character || !Character->HasAuthority()) { return; }
    bool bCollapsed = false;
    for (const TWeakObjectPtr<ADDArenaZone>& Target : PendingTerrainZones)
    {
        ADDArenaZone* Zone = Target.Get();
        if (!Zone || Zone->GetZoneData().State == EZoneState::Collapsed) { continue; }
        CreditPlayersOnZone(*Character, *Zone);
        Zone->CollapseZone();
        bCollapsed = true;
    }
    PendingTerrainZones.Reset();
    if (bCollapsed)
    {
        PlayConfirmedHitSound(Character->GetActorLocation(), ActiveWeapon.HorizontalKnockback / KnockbackSpeedPerArmorDamage, false);
    }
}

void UCombatComponent::ReflectParriedAttack(UCombatComponent* IncomingCombat, const FDDWeaponRow& IncomingWeapon,
    float ArmorDamage, float KnockbackMultiplier)
{
    ACharacter* Reflector = Cast<ACharacter>(GetOwner());
    ACharacter* Attacker = IncomingCombat ? Cast<ACharacter>(IncomingCombat->GetOwner()) : nullptr;
    if (!Reflector || !Reflector->HasAuthority() || !Attacker || !IncomingCombat->CanMaintainAttack()) { return; }
    UArmorComponent* Armor = Attacker->FindComponentByClass<UArmorComponent>();
    const FArmorSnapshot Before = Armor ? Armor->GetPreHitSnapshot() : FArmorSnapshot{};
    IncomingCombat->RecordLastHit(Reflector->GetPlayerState());
    const FVector Impact = Attacker->GetActorLocation() + FVector(0, 0, IncomingWeapon.TraceHeight);
    if (Armor)
    {
        Armor->ApplyDurabilityDamage(ArmorDamage);
    }
    if (!IsValid(Attacker) || !IsValid(IncomingCombat)) { return; }
    const FArmorSnapshot After = IsValid(Armor) ? Armor->GetPreHitSnapshot() : Before;
    if (UKnockbackComponent* Knockback = Attacker->FindComponentByClass<UKnockbackComponent>())
    {
        const float WeightMultiplier = 1.f / (1.f + FMath::Max(0.f, Before.CurrentWeight) / KnockbackWeightReference);
        Knockback->ApplyKnockback(Knockback->CalculateKnockbackDirection(Reflector->GetActorLocation()),
            IncomingWeapon.HorizontalKnockback * KnockbackMultiplier * WeightMultiplier,
            IncomingWeapon.VerticalKnockback * KnockbackMultiplier * WeightMultiplier);
    }
    const float Lost = FMath::Max(0.f, Before.CurrentDurability - After.CurrentDurability)
        + FMath::Max(0.f, After.BodyAccumulatedDamage - Before.BodyAccumulatedDamage);
    MulticastHitEffect(Impact, false, HitEffectScaling.Evaluate(Lost, After.RemainingParts.Num() < Before.RemainingParts.Num()), false);
    PlayConfirmedHitSound(Impact, Lost, false);
}

void UCombatComponent::InitializeMeshHitDetection()
{
    if (WeaponHitDetection) { return; }
    WeaponHitDetection = NewObject<UWeaponHitDetectionComponent>(GetOwner(), TEXT("WeaponHitDetection"));
    WeaponHitDetection->RegisterComponent();
    WeaponHitDetection->Initialize(this);
}

void UCombatComponent::MulticastGuardStartEffect_Implementation()
{
    if (!GetWorld() || GetNetMode() == NM_DedicatedServer || !GuardHitEffect) { return; }
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!Character) { return; }
    const FVector Position = Character->GetActorLocation() + Character->GetActorForwardVector() * GuardStartEffectForwardOffset;
    UNiagaraComponent* FX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), GuardHitEffect,
        Position, Character->GetActorRotation(), FVector::OneVector, false, false, ENCPoolMethod::None);
    if (!FX) { return; }
    FX->SetVariableFloat(TEXT("User.HitEffectScale"), FMath::Max(.01f, CombatEffectScale * GuardStartEffectScale));
    FX->AttachToComponent(Character->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
    FX->Activate(true);
    const TWeakObjectPtr<UNiagaraComponent> WeakFX(FX);
    FTimerHandle Cleanup;
    GetWorld()->GetTimerManager().SetTimer(Cleanup, FTimerDelegate::CreateLambda([WeakFX]()
    {
        if (WeakFX.IsValid()) { WeakFX->DestroyComponent(); }
    }), FMath::Max(.01f, GuardStartEffectDuration), false);
}
