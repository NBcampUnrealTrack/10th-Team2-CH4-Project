#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/CombatComponent.h"
#include "Combat/ArmorComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

struct FDDSpinTestAccess
{
    static void Block(UCombatComponent* C) { C->SetBlocking(true); }
    static void Start(UCombatComponent* C) { C->StartAttack(90.f); }
    static void Stop(UCombatComponent* C) { C->ServerStopAttack_Implementation(); }
    static void Check(UCombatComponent* C) { C->UpdateAttackPhase(); if (C->AttackData.Phase == EAttackState::Active) C->PerformHitCheck(); }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDSpinCombatTest, "DontDrop.Combat.SpinHeld360",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDSpinCombatTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    auto Spawn = [&](FVector Location)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ACharacter* C = World->SpawnActor<ACharacter>(Location, FRotator::ZeroRotator, Params);
        C->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        C->GetCharacterMovement()->SetComponentTickEnabled(false);
        C->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
        UCombatComponent* Combat = NewObject<UCombatComponent>(C);
        Combat->RegisterComponent();
        Combat->SetComponentTickEnabled(false);
        Combat->InitializeWeapon(TEXT("ToyHammer"));
        UArmorComponent* Armor = NewObject<UArmorComponent>(C);
        Armor->RegisterComponent();
        Armor->ArmorTable = NewObject<UDataTable>(Armor);
        Armor->ArmorTable->RowStruct = FDDArmorRow::StaticStruct();
        Armor->ArmorTable->AddRow(TEXT("Medium"), FDDArmorRow());
        Armor->InitializeArmor(TEXT("Medium"));
        return C;
    };
    ACharacter* Attacker = Spawn(FVector::ZeroVector);
    APlayerController* PC = World->SpawnActor<APlayerController>();
    PC->Possess(Attacker);
    APlayerState* HitAuthor = World->SpawnActor<APlayerState>();
    Attacker->SetPlayerState(HitAuthor);
    UCombatComponent* Combat = Attacker->FindComponentByClass<UCombatComponent>();
    // Derive expectations from the equipped spin row so weapon balance changes do not break the test.
    // Damage mirrors CombatComponent: HorizontalKnockback / KnockbackSpeedPerArmorDamage (10).
    const FDDWeaponRow Spin = Combat->GetWeaponData();
    TestTrue(TEXT("Spin weapon equipped"), Spin.WeaponType == EDDWeaponType::Spin);
    const float SpinDamage = Spin.HorizontalKnockback / 10.f;
    const float Dist = Spin.Range; // Target capsule surface sits inside the overlap sphere.
    const float Full = 300.f;
    TArray<ACharacter*> Targets;
    for (FVector P : { FVector(Dist,0,0), FVector(-Dist,0,0), FVector(0,Dist,0), FVector(0,-Dist,0) })
        Targets.Add(Spawn(P));
    ACharacter* Outside = Spawn(FVector(Dist + 400.f,0,0));
    auto Durability = [](ACharacter* C) { return C->FindComponentByClass<UArmorComponent>()->CurrentDurability; };
    FDDSpinTestAccess::Start(Combat);
    TestEqual(TEXT("Spin keeps the actor's facing direction"), Combat->GetAttackState().SwingYaw, 0.f);
    World->Tick(LEVELTICK_All, 0.04f);
    FDDSpinTestAccess::Check(Combat);
    for (ACharacter* Target : Targets) TestEqual(TEXT("Every direction takes spin damage"), Durability(Target), Full - SpinDamage);
    APlayerState* Recorded = nullptr; double HitTime = -1;
    TestTrue(TEXT("Confirmed hit records attacker on victim"), Targets[0]->FindComponentByClass<UCombatComponent>()->GetLastHitInfo(Recorded, HitTime));
    TestTrue(TEXT("Correct attacker PlayerState recorded"), Recorded == HitAuthor);
    TestTrue(TEXT("Recorded time uses server world clock"), FMath::IsNearlyEqual(HitTime, double(World->GetTimeSeconds()), .001));
    TestFalse(TEXT("Missed target has no hit history"), Outside->FindComponentByClass<UCombatComponent>()->GetLastHitInfo(Recorded, HitTime));
    TestTrue(TEXT("Empty getter clears output values"), Recorded == nullptr && HitTime == 0.0);
    TestEqual(TEXT("Outside range untouched"), Durability(Outside), Full);
    TestEqual(TEXT("No self damage"), Durability(Attacker), Full);
    FDDSpinTestAccess::Check(Combat);
    for (ACharacter* Target : Targets) TestEqual(TEXT("No duplicate damage in same interval"), Durability(Target), Full - SpinDamage);
    World->Tick(LEVELTICK_All, 0.21f);
    FDDSpinTestAccess::Check(Combat);
    for (ACharacter* Target : Targets) TestEqual(TEXT("Held attack hits again after interval"), Durability(Target), Full - 2.f * SpinDamage);

    AActor* Wall = World->SpawnActor<AActor>();
    UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(8,35,100));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionObjectType(ECC_WorldStatic);
    Box->SetCollisionResponseToAllChannels(ECR_Ignore);
    Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Box->RegisterComponent();
    Wall->SetActorLocation(FVector(Dist * 0.5f,0,0));
    World->Tick(LEVELTICK_All, 0.21f);
    FDDSpinTestAccess::Check(Combat);
    TestEqual(TEXT("Wall blocks front target"), Durability(Targets[0]), Full - 2.f * SpinDamage);
    TestEqual(TEXT("Back target still hit"), Durability(Targets[1]), Full - 3.f * SpinDamage);
    FDDSpinTestAccess::Stop(Combat);
    TestTrue(TEXT("Release ends attack immediately"), Combat->GetAttackState().Phase == EAttackState::Idle);
    World->Tick(LEVELTICK_All, 0.3f);
    FDDSpinTestAccess::Check(Combat);
    TestEqual(TEXT("No hits after release"), Durability(Targets[1]), Full - 3.f * SpinDamage);
    FDDSpinTestAccess::Start(Combat);
    Combat->SetCombatEnabled(false);
    TestTrue(TEXT("Combat disabled cancels held attack"), Combat->GetAttackState().Phase == EAttackState::Idle);
    // Exercise the real normal-attack path, including a frame that skips all of ActiveTime.
    Wall->SetActorLocation(FVector(1000,0,0));
    Targets[2]->SetActorLocation(FRotator(0,50,0).RotateVector(FVector(120,0,0)));
    Combat->SetCombatEnabled(true);
    TestTrue(TEXT("Equip light for swing regression"), Combat->InitializeWeapon(TEXT("Bat")));
    World->Tick(LEVELTICK_All, 0.7f);
    const float FrontBefore = Durability(Targets[0]);
    const float SideBefore = Durability(Targets[2]);
    FDDSpinTestAccess::Start(Combat);
    World->Tick(LEVELTICK_All, 0.4f);
    FDDSpinTestAccess::Check(Combat);
    TestEqual(TEXT("Light sweep hits front despite skipped active frame"), Durability(Targets[0]), FrontBefore - 100.f);
    TestEqual(TEXT("Light 90-degree sweep excludes 50 degrees"), Durability(Targets[2]), SideBefore);
    Combat->EndAttack();
    TestTrue(TEXT("Equip heavy"), Combat->InitializeWeapon(TEXT("WoodHammer")));
    World->Tick(LEVELTICK_All, 0.7f);
    FDDSpinTestAccess::Start(Combat);
    TestTrue(TEXT("Heavy started"), Combat->GetAttackState().Phase == EAttackState::Windup);
    // UWorld clamps oversized frame deltas; advance several real frames past the heavy windup.
    for (int32 Frame = 0; Frame < 3; ++Frame) { World->Tick(LEVELTICK_All, 0.25f); }
    FDDSpinTestAccess::Check(Combat);
    TestEqual(TEXT("Heavy 120-degree sweep includes 50 degrees"), Durability(Targets[2]), FMath::Max(0.f, SideBefore - 200.f));
    Combat->EndAttack();
    UCombatComponent* VictimCombat = Targets[0]->FindComponentByClass<UCombatComponent>();
    VictimCombat->ClearLastHitInfo();
    APlayerController* GuardPC = World->SpawnActor<APlayerController>();
    GuardPC->Possess(Targets[0]);
    Targets[0]->SetActorRotation(FRotator(0,180,0));
    FDDSpinTestAccess::Block(VictimCombat);
    TestTrue(TEXT("Guard is active"), VictimCombat->IsBlocking());
    Combat->InitializeWeapon(TEXT("ToyHammer"));
    World->Tick(LEVELTICK_All, .25f);
    World->Tick(LEVELTICK_All, .25f);
    World->Tick(LEVELTICK_All, .25f);
    FDDSpinTestAccess::Start(Combat);
    World->Tick(LEVELTICK_All, .04f);
    FDDSpinTestAccess::Check(Combat);
    TestTrue(TEXT("Guarded hit also records attacker"), VictimCombat->GetLastHitInfo(Recorded, HitTime) && Recorded == HitAuthor);
    VictimCombat->SetEliminated(true);
    TestTrue(TEXT("Elimination preserves history for GameMode"), VictimCombat->GetLastHitInfo(Recorded, HitTime));
    VictimCombat->SetEliminated(false);
    TestFalse(TEXT("New round clears history"), VictimCombat->GetLastHitInfo(Recorded, HitTime));
    VictimCombat->RecordLastHit(HitAuthor);
    APlayerState* NewAuthor = World->SpawnActor<APlayerState>();
    VictimCombat->RecordLastHit(NewAuthor);
    TestTrue(TEXT("Latest attacker replaces previous attacker"), VictimCombat->GetLastHitInfo(Recorded, HitTime) && Recorded == NewAuthor);
    NewAuthor->Destroy();
    TestFalse(TEXT("Destroyed attacker is not dereferenced"), VictimCombat->GetLastHitInfo(Recorded, HitTime));

    Combat->EndAttack();
    TestTrue(TEXT("Equip charge shield"), Combat->InitializeWeapon(TEXT("ChargeShield")));
    for (int32 Frame = 0; Frame < 3; ++Frame) { World->Tick(LEVELTICK_All, 0.25f); }
    PC->SetControlRotation(FRotator(-25.f, 90.f, 0.f));
    Attacker->SetActorRotation(FRotator::ZeroRotator);
    Combat->RequestAttack();
    TestTrue(TEXT("Charge shield started"), Combat->GetAttackState().Phase == EAttackState::Windup);
    TestEqual(TEXT("Charge shield starts toward the local view yaw"), Combat->GetAttackState().SwingYaw, 90.f);
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}
#endif
