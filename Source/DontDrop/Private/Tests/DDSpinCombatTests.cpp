#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/CombatComponent.h"
#include "Combat/WeaponHitDetectionComponent.h"
#include "Combat/ArmorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NiagaraComponent.h"

struct FDDMeshHitTestAccess
{
    static void Initialize(UCombatComponent* C)
    {
        C->InitializeMeshHitDetection();
        C->WeaponHitDetection->SetComponentTickEnabled(false);
    }
    static void Activate(UCombatComponent* C, EDDWeaponType Type = EDDWeaponType::Light)
    {
        C->ActiveWeapon = C->EquippedWeapon;
        C->ActiveWeapon.WeaponType = Type;
        C->AttackData.AttackID++;
        C->AttackData.Phase = EAttackState::Active;
        C->AttackData.Duration = 1.f;
        C->AttackData.ServerStartTime = C->ServerTime();
        C->HitActors.Reset();
        C->NextSpinHitTimes.Reset();
        C->WeaponHitDetection->ResetSamples();
    }
    static void LimitBounds(UCombatComponent* C, float Range, float Arc)
    {
        C->ActiveWeapon.bConstrainMeshHitsToAttackBounds = true;
        C->ActiveWeapon.Range = Range;
        C->ActiveWeapon.AttackArcDegrees = Arc;
    }
    static void Sample(UCombatComponent* C)
    {
        C->WeaponHitDetection->TickComponent(.016f, LEVELTICK_All, nullptr);
    }
    static void StartUnarmed(UCombatComponent* C)
    {
        C->EquippedWeapon.WeaponType = EDDWeaponType::Unarmed;
        C->NextAllowedAttackTime = 0.0;
        C->StartAttack(0.f);
        C->UpdateAttackPhase();
    }
    static void Phase(UCombatComponent* C) { C->UpdateAttackPhase(); }
    static void Stop(UCombatComponent* C) { C->ServerStopAttack_Implementation(); }
    static void Block(UCombatComponent* C, bool bValue) { C->SetBlocking(bValue); }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDMeshContactTest, "DontDrop.Combat.MeshContacts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDMeshContactTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto Spawn = [&](FVector Position)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ACharacter* C = World->SpawnActor<ACharacter>(Position, FRotator::ZeroRotator, Params);
        C->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        C->GetCharacterMovement()->SetComponentTickEnabled(false);
        C->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
        UCombatComponent* Combat = NewObject<UCombatComponent>(C);
        Combat->RegisterComponent();
        Combat->SetComponentTickEnabled(false);
        Combat->WeaponTable = NewObject<UDataTable>(Combat);
        Combat->WeaponTable->RowStruct = FDDWeaponRow::StaticStruct();
        FDDWeaponRow Row;
        Row.Range = 10000.f; // The old radius/sector must never expand the mesh contact volume.
        Row.Windup = 0.f;
        Row.ActiveTime = 1.f;
        Row.HorizontalKnockback = 1000.f;
        Combat->WeaponTable->AddRow(TEXT("Test"), Row);
        Combat->InitializeWeapon(TEXT("Test"));
        FDDMeshHitTestAccess::Initialize(Combat);
        UArmorComponent* Armor = NewObject<UArmorComponent>(C);
        Armor->RegisterComponent();
        Armor->ArmorTable = NewObject<UDataTable>(Armor);
        Armor->ArmorTable->RowStruct = FDDArmorRow::StaticStruct();
        Armor->ArmorTable->AddRow(TEXT("Medium"), FDDArmorRow());
        Armor->InitializeArmor(TEXT("Medium"));
        return C;
    };
    auto CombatOf = [](ACharacter* C) { return C->FindComponentByClass<UCombatComponent>(); };
    auto Durability = [](ACharacter* C) { return C->FindComponentByClass<UArmorComponent>()->CurrentDurability; };
    auto Weapon = [&](ACharacter* C, FVector Position, FVector Scale)
    {
        UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(C);
        Mesh->SetStaticMesh(Cube);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->RegisterComponent();
        Mesh->SetWorldLocation(Position);
        Mesh->SetWorldScale3D(Scale);
        CombatOf(C)->EquippedWeaponMesh = Mesh;
        return Mesh;
    };

    ACharacter* Attacker = Spawn(FVector::ZeroVector);
    UCombatComponent* Combat = CombatOf(Attacker);
    ACharacter* Contact = Spawn(FVector(100,0,0));
    ACharacter* Outside = Spawn(FVector(100,130,0));
    UStaticMeshComponent* Mesh = Weapon(Attacker, FVector(100,0,0), FVector(.1));
    FDDMeshHitTestAccess::Activate(Combat);
    FDDMeshHitTestAccess::Sample(Combat);
    TestEqual(TEXT("Actual weapon overlap damages once"), Durability(Contact), 200.f);
    TestEqual(TEXT("Old configured radius cannot damage a non-contact"), Durability(Outside), 300.f);
    TestEqual(TEXT("Owner is ignored"), Durability(Attacker), 300.f);
    FDDMeshHitTestAccess::Sample(Combat);
    TestEqual(TEXT("Multiple overlap/sweep results cannot duplicate damage"), Durability(Contact), 200.f);
    Combat->EndAttack();
    ACharacter* Close = Spawn(FVector(10,0,0));
    Mesh->SetWorldLocation(FVector(15,0,0));
    FDDMeshHitTestAccess::Activate(Combat);
    FDDMeshHitTestAccess::Sample(Combat);
    TestEqual(TEXT("Already touching enemy can be hit at point blank"), Durability(Close), 200.f);

    ACharacter* Sweeper = Spawn(FVector(1000,0,0));
    ACharacter* SweptTarget = Spawn(FVector(1100,0,0));
    UCombatComponent* SweptCombat = CombatOf(Sweeper);
    UStaticMeshComponent* SweptMesh = Weapon(Sweeper, FVector(1100,-120,0), FVector(.1));
    FDDMeshHitTestAccess::Activate(SweptCombat);
    FDDMeshHitTestAccess::Sample(SweptCombat);
    SweptMesh->SetWorldLocation(FVector(1100,120,0));
    FDDMeshHitTestAccess::Sample(SweptCombat);
    TestEqual(TEXT("Fast weapon crosses a target between frames"), Durability(SweptTarget), 200.f);
    SweptCombat->EndAttack();
    ACharacter* RotationTarget = Spawn(FVector(1050,50,0));
    SweptMesh->SetWorldLocation(FVector(1000,0,0));
    SweptMesh->SetWorldScale3D(FVector(1.6,.06,.06));
    SweptMesh->SetWorldRotation(FRotator::ZeroRotator);
    FDDMeshHitTestAccess::Activate(SweptCombat);
    FDDMeshHitTestAccess::Sample(SweptCombat);
    TestEqual(TEXT("Rotation target is outside initial pose"), Durability(RotationTarget), 300.f);
    SweptMesh->SetWorldRotation(FRotator(0,90,0));
    FDDMeshHitTestAccess::Sample(SweptCombat);
    TestEqual(TEXT("Rotation substeps hit between endpoint poses"), Durability(RotationTarget), 200.f);

    ACharacter* Spinner = Spawn(FVector(2000,0,0));
    ACharacter* SpinTarget = Spawn(FVector(2100,0,0));
    UCombatComponent* Spin = CombatOf(Spinner);
    Weapon(Spinner, FVector(2100,0,0), FVector(.1));
    FDDMeshHitTestAccess::Activate(Spin, EDDWeaponType::Spin);
    FDDMeshHitTestAccess::Sample(Spin);
    FDDMeshHitTestAccess::Sample(Spin);
    TestEqual(TEXT("Held spin respects per-target interval"), Durability(SpinTarget), 200.f);
    for (int32 Index=0; Index<3; ++Index) { World->Tick(LEVELTICK_All,.25f); }
    FDDMeshHitTestAccess::Sample(Spin);
    TestEqual(TEXT("Held spin can damage again after interval"), Durability(SpinTarget), 100.f);
    Spin->EndAttack();
    FDDMeshHitTestAccess::Sample(Spin);
    TestEqual(TEXT("Release disables mesh damage"), Durability(SpinTarget), 100.f);

    ACharacter* Bounded = Spawn(FVector(6000,0,0));
    UCombatComponent* BoundedCombat = CombatOf(Bounded);
    ACharacter* Within = Spawn(FVector(6070,0,0));
    ACharacter* TooFar = Spawn(FVector(6150,0,0));
    ACharacter* TooWide = Spawn(FVector(6035,65,0));
    Weapon(Bounded, FVector(6100,0,0), FVector(2.4,2.4,.1));
    FDDMeshHitTestAccess::Activate(BoundedCombat);
    FDDMeshHitTestAccess::LimitBounds(BoundedCombat, 100.f, 90.f);
    FDDMeshHitTestAccess::Sample(BoundedCombat);
    TestEqual(TEXT("Bounded mesh contact inside old sector still hits"), Durability(Within), 200.f);
    TestEqual(TEXT("Mesh overlap outside old reach is rejected"), Durability(TooFar), 300.f);
    TestEqual(TEXT("Mesh overlap outside old arc is rejected"), Durability(TooWide), 300.f);
    ACharacter* MissAttacker = Spawn(FVector(7000,0,0));
    ACharacter* MissVictim = Spawn(FVector(7080,0,0));
    UCombatComponent* MissCombat = CombatOf(MissAttacker);
    Weapon(MissAttacker, FVector(7010,0,0), FVector(.1));
    FDDMeshHitTestAccess::Activate(MissCombat);
    FDDMeshHitTestAccess::LimitBounds(MissCombat, 100.f, 90.f);
    FDDMeshHitTestAccess::Sample(MissCombat);
    TestEqual(TEXT("Being inside old sector never substitutes for real mesh contact"), Durability(MissVictim), 300.f);

    ACharacter* WallAttacker = Spawn(FVector(3000,0,0));
    ACharacter* WallTarget = Spawn(FVector(3100,0,0));
    UCombatComponent* WallCombat = CombatOf(WallAttacker);
    Weapon(WallAttacker, FVector(3100,0,0), FVector(.1));
    AActor* Wall = World->SpawnActor<AActor>();
    UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(4,60,100));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Ignore);
    Box->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Box->RegisterComponent();
    Wall->SetActorLocation(FVector(3050,0,0));
    FDDMeshHitTestAccess::Activate(WallCombat);
    FDDMeshHitTestAccess::Sample(WallCombat);
    TestEqual(TEXT("Mesh contact cannot damage through a wall"), Durability(WallTarget), 300.f);

    ACharacter* Boxer = Spawn(FVector(5000,0,0));
    UCombatComponent* FistCombat = CombatOf(Boxer);
    USkeletalMesh* Body = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Meshes/Body/SK_DD_Body.SK_DD_Body"));
    if (TestNotNull(TEXT("Unarmed test has a real skeletal mesh"), Body))
    {
        Boxer->GetMesh()->SetSkeletalMesh(Body);
        Boxer->GetMesh()->RefreshBoneTransforms();
        TestTrue(TEXT("Right hand bone exists"), Boxer->GetMesh()->DoesSocketExist(TEXT("hand_r")));
        ACharacter* FistTarget = Spawn(Boxer->GetMesh()->GetSocketLocation(TEXT("hand_r")));
        APlayerController* PC = World->SpawnActor<APlayerController>();
        PC->Possess(Boxer);
        Boxer->GetCharacterMovement()->bOrientRotationToMovement = true;
        const float WalkSpeed = Boxer->GetCharacterMovement()->MaxWalkSpeed;
        FDDMeshHitTestAccess::StartUnarmed(FistCombat);
        TestEqual(TEXT("Held punches publish an unbounded replicated duration"), FistCombat->GetAttackState().Duration, 0.f);
        FDDMeshHitTestAccess::Sample(FistCombat);
        TestEqual(TEXT("Unarmed damage comes from hand bone contact"), Durability(FistTarget), 200.f);
        FDDMeshHitTestAccess::Sample(FistCombat);
        TestEqual(TEXT("Held fists do not damage every frame"), Durability(FistTarget), 200.f);
        for (int32 Index=0; Index<3; ++Index) { World->Tick(LEVELTICK_All,.25f); }
        FDDMeshHitTestAccess::Phase(FistCombat);
        TestTrue(TEXT("Held fists stay active past a normal attack duration"), FistCombat->GetAttackState().Phase == EAttackState::Active);
        FDDMeshHitTestAccess::Sample(FistCombat);
        TestEqual(TEXT("Held fists repeat damage after the weapon interval"), Durability(FistTarget), 100.f);
        TestEqual(TEXT("Punching preserves walking speed"), Boxer->GetCharacterMovement()->MaxWalkSpeed, WalkSpeed);
        TestTrue(TEXT("Punching preserves free movement rotation"), Boxer->GetCharacterMovement()->bOrientRotationToMovement);
        Boxer->AddMovementInput(FVector::RightVector);
        TestFalse(TEXT("Movement input is accepted while punching"), Boxer->GetPendingMovementInputVector().IsNearlyZero());
        FDDMeshHitTestAccess::Stop(FistCombat);
        TestTrue(TEXT("Release ends held punches immediately"), FistCombat->GetAttackState().Phase == EAttackState::Idle);
        FDDMeshHitTestAccess::Sample(FistCombat);
        TestEqual(TEXT("No damage after punch release"), Durability(FistTarget), 100.f);
        FDDMeshHitTestAccess::StartUnarmed(FistCombat);
        FistCombat->SetCombatEnabled(false);
        TestTrue(TEXT("Combat disable cancels held punches"), FistCombat->GetAttackState().Phase == EAttackState::Idle);
    }
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return !HasAnyErrors();
}
#endif
