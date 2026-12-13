#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Character/DontDropCharacter.h"
#include "Combat/ArmorComponent.h"
#include "Combat/CombatComponent.h"
#include "Combat/WeaponHitDetectionComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "NiagaraSystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

struct FDDSpinTestAccess
{
    static UWeaponHitDetectionComponent* InitializeDetector(UCombatComponent* Combat)
    {
        Combat->InitializeMeshHitDetection();
        return Combat->WeaponHitDetection;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDMeleePlaybackTest, "DontDrop.Combat.MeleePlayback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDMeleePlaybackTest::RunTest(const FString& Parameters)
{
    UClass* CharacterClass = LoadClass<ADontDropCharacter>(nullptr,
        TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter.BP_DontDropCharacter_C"));
    if (!TestNotNull(TEXT("Playable character Blueprint"), CharacterClass)) { return false; }

    for (const int32 Fps : {30, 60})
    {
        const float Dt = 1.f / Fps;
        UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        ON_SCOPE_EXIT
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        };
        World->InitializeActorsForPlay(FURL());
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ADontDropCharacter* Attacker = World->SpawnActor<ADontDropCharacter>(
            CharacterClass, FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
        APlayerController* Controller = World->SpawnActor<APlayerController>();
        if (!TestNotNull(TEXT("Attacker"), Attacker) || !TestNotNull(TEXT("Controller"), Controller)) { return false; }
        Controller->Possess(Attacker);
        Attacker->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        USkeletalMeshComponent* Mesh = Attacker->GetMesh();
        UAnimInstance* Anim = Mesh->GetAnimInstance();
        UCombatComponent* Combat = Attacker->FindComponentByClass<UCombatComponent>();
        if (!TestNotNull(TEXT("Actual animation blueprint"), Anim) || !TestNotNull(TEXT("Combat"), Combat)) { return false; }
        UWeaponHitDetectionComponent* Detector = FDDSpinTestAccess::InitializeDetector(Combat);
        Combat->HitEffect = nullptr;

        // Use the player capsule dimensions, but no knockback, so repeats sample the same position.
        auto SpawnDummy = [&](float X) -> UArmorComponent*
        {
            ACharacter* Dummy = World->SpawnActor<ACharacter>(FVector(X, 0, 0), FRotator::ZeroRotator, Spawn);
            const UCapsuleComponent* Size = Attacker->GetCapsuleComponent();
            Dummy->GetCapsuleComponent()->SetCapsuleSize(Size->GetScaledCapsuleRadius(), Size->GetScaledCapsuleHalfHeight());
            Dummy->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
            Dummy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            UCombatComponent* Victim = NewObject<UCombatComponent>(Dummy);
            Victim->RegisterComponent();
            UArmorComponent* Armor = NewObject<UArmorComponent>(Dummy);
            Armor->RegisterComponent();
            Armor->ArmorTable = NewObject<UDataTable>(Armor);
            Armor->ArmorTable->RowStruct = FDDArmorRow::StaticStruct();
            Armor->ArmorTable->AddRow(TEXT("Medium"), FDDArmorRow());
            Victim->WeaponTable = Combat->WeaponTable;
            if (!Victim->InitializeWeapon(TEXT("Unarmed")) || !Armor->InitializeArmor(TEXT("Medium"))) { return nullptr; }
            return Armor;
        };
        UArmorComponent* Front = SpawnDummy(100.f);
        UArmorComponent* Rear = SpawnDummy(-100.f);
        if (!TestNotNull(TEXT("Front dummy"), Front) || !TestNotNull(TEXT("Rear dummy"), Rear)) { return false; }

        UArmorComponent* Near = SpawnDummy(70.f);
        UArmorComponent* Left = SpawnDummy(100.f);
        UArmorComponent* Right = SpawnDummy(100.f);
        UArmorComponent* Beyond = SpawnDummy(250.f);
        if (!Near || !Left || !Right || !Beyond) { AddError(TEXT("Missing probe")); return false; }

        // A synchronous test executes many steps inside one engine frame. TickAnimation avoids
        // ShouldTickPose's once-per-frame guard while still evaluating the full ABP and slots.
        auto Step = [&]()
        {
            World->Tick(LEVELTICK_TimeOnly, Dt);
            Combat->TickComponent(Dt, LEVELTICK_All, nullptr);
            Mesh->TickAnimation(Dt, false);
            Mesh->RefreshBoneTransforms();
            Detector->TickComponent(Dt, LEVELTICK_All, nullptr);
        };
        for (int32 I = 0; I < Fps / 4; ++I) { Step(); }

        for (const FName Weapon : {FName(TEXT("Bat")), FName(TEXT("WoodHammer")), FName(TEXT("ToyHammer")), FName(TEXT("Unarmed"))})
        {
            const FString Label = FString::Printf(TEXT("%s @ %d fps"), *Weapon.ToString(), Fps);
            if (!TestTrue(Label + TEXT(" equips"), Combat->InitializeWeapon(Weapon))) { return false; }
            const FDDWeaponRow Row = Combat->GetWeaponData();
            if (!TestNotNull(Label + TEXT(" attack clip"), Row.AttackAnimation.Get())) { return false; }
            const bool bSpin = Row.WeaponType == EDDWeaponType::Spin;
            const bool bHeld = bSpin || Row.WeaponType == EDDWeaponType::Unarmed;
            const float Distance = FMath::Max(72.f, Row.Range * .75f);
            Front->GetOwner()->SetActorLocation(FVector(Distance, 0, 0));
            Rear->GetOwner()->SetActorLocation(FVector(-Distance, 0, 0));
            Front->InitializeArmor(TEXT("Medium"));
            Rear->InitializeArmor(TEXT("Medium"));
            const double Edge = bSpin ? 90. : Row.AttackArcDegrees * .5 - 1.;
            const FVector Tip(Row.Range - 1.f, 0., 0.);
            Left->GetOwner()->SetActorLocation(Tip.RotateAngleAxis(-Edge, FVector::UpVector));
            Right->GetOwner()->SetActorLocation(Tip.RotateAngleAxis(Edge, FVector::UpVector));
            Beyond->GetOwner()->SetActorLocation(FVector(Row.Range + 2.f, 0., 0.));
            for (auto* Probe : {Near, Left, Right, Beyond}) { Probe->InitializeArmor(TEXT("Medium")); }
            Combat->RequestAttack();
            const FDDAttackState Start = Combat->GetAttackState();
            if (!TestTrue(Label + TEXT(" starts"), Start.Phase != EAttackState::Idle)) { return false; }
            const float Duration = bHeld ? 2.5f * FMath::Max(Row.AttackAnimation->GetPlayLength(), Row.AttackInterval)
                : FMath::Max(Start.Duration, Row.AttackInterval) + Dt;
            float FirstHit = -1.f, LastHit = -1.f, FirstPoseTime = -1.f, Rate = 0.f;
            int32 FrontHits = 0;
            bool bMatchedMontage = false;
            for (int32 Frame = 0; Frame < FMath::CeilToInt(Duration * Fps); ++Frame)
            {
                const float Before = Front->CurrentDurability;
                Step();
                UAnimMontage* Montage = Anim->GetCurrentActiveMontage();
                if (Montage && Montage->GetFirstAnimReference() == Row.AttackAnimation.Get())
                {
                    bMatchedMontage = true;
                    Rate = Anim->Montage_GetEffectivePlayRate(Montage);
                }
                if (Front->CurrentDurability >= Before) { continue; }
                const float Time = float(World->GetTimeSeconds() - Start.ServerStartTime);
                if (FrontHits++ == 0)
                {
                    FirstHit = Time;
                    FirstPoseTime = Montage ? Anim->Montage_GetPosition(Montage) : -1.f;
                }
                else
                {
                    TestTrue(Label + TEXT(" respects repeat interval"), Time - LastHit + KINDA_SMALL_NUMBER >= Row.AttackInterval);
                }
                LastHit = Time;
            }
            AddInfo(FString::Printf(TEXT("%s: rate %.2f, first impact %.3fs (montage %.3fs), %d front hit(s), rear loss %.1f"),
                *Label, Rate, FirstHit, FirstPoseTime, FrontHits, Rear->MaxDurability - Rear->CurrentDurability));
            TestTrue(Label + TEXT(" plays the equipped attack"), bMatchedMontage && Rate > 0.f);
            TestTrue(Label + TEXT(" hits during playback"), FirstPoseTime >= 0.f && FirstHit + KINDA_SMALL_NUMBER >= Row.Windup);
            TestTrue(Label + TEXT(" forward impact count"), bHeld ? FrontHits >= 2 : FrontHits == 1);
            TestTrue(Label + TEXT(" only spin reaches behind"), (Rear->CurrentDurability < Rear->MaxDurability) == bSpin);
            TestTrue(Label + TEXT(" hits close opponent"), Near->CurrentDurability < Near->MaxDurability);
            TestTrue(Label + TEXT(" covers left edge"), Left->CurrentDurability < Left->MaxDurability);
            TestTrue(Label + TEXT(" covers right edge"), Right->CurrentDurability < Right->MaxDurability);
            TestEqual(Label + TEXT(" stops at maximum reach"), Beyond->CurrentDurability, Beyond->MaxDurability);
            TestTrue(Label + TEXT(" montage stays on the server clock"), FMath::Abs(FirstPoseTime - FirstHit) <= Dt + KINDA_SMALL_NUMBER);
            if (!bHeld)
            {
                TestTrue(Label + TEXT(" hits before recovery"), FirstHit <= Row.Windup + Row.ActiveTime + Dt);
            }
            else
            {
                Combat->RequestStopAttack();
                const float BeforeRelease = Front->CurrentDurability + Rear->CurrentDurability;
                for (int32 I = 0; I < FMath::CeilToInt((Row.AttackInterval + .1f) * Fps); ++I) { Step(); }
                TestEqual(Label + TEXT(" no damage after release"), Front->CurrentDurability + Rear->CurrentDurability, BeforeRelease);
            }
            TestTrue(Label + TEXT(" returns to idle"), Combat->GetAttackState().Phase == EAttackState::Idle);
        }
    }
    return !HasAnyErrors();
}
#endif
