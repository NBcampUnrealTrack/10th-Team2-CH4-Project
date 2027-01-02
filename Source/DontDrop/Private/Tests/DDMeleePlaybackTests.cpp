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
#include "Components/StaticMeshComponent.h"
#include "Map/DDArenaZone.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "NiagaraSystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

struct FDDSpinTestAccess
{
    static int32 SwingBeat(const UCombatComponent* Combat) { return Combat->LastSwingBeat; }
    static UProceduralMeshComponent* ChargeTrail(UCombatComponent* Combat) { return Combat->ChargeTrailMesh; }
    static bool BothTrailsVisible(UCombatComponent* Combat)
    {
        return Combat->SwingTrail && Combat->SwingTrail->IsVisible()
            && Combat->OffhandSwingTrail && Combat->OffhandSwingTrail->IsVisible();
    }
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
        if (!Attacker->HasActorBegunPlay()) { Attacker->DispatchBeginPlay(); }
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
        auto StepBy = [&](float Delta)
        {
            World->Tick(LEVELTICK_TimeOnly, Delta);
            Combat->TickComponent(Delta, LEVELTICK_All, nullptr);
            Mesh->TickAnimation(Delta, false);
            Mesh->RefreshBoneTransforms();
            Detector->TickComponent(Delta, LEVELTICK_All, nullptr);
        };
        auto Step = [&]() { StepBy(Dt); };
        for (int32 I = 0; I < Fps / 4; ++I) { Step(); }

        // The Guardian gloves follow the forearm bones, not the mannequin's hands.
        // Measure in world space so the terrain hammer's shorter shaft is accounted for.
        constexpr double WoodGripZ = 20., SlamGripZ = 31., GripToleranceCm = 2.;
        auto SupportHandGap = [&](double LocalGripZ)
        {
            const FVector Palm = Mesh->GetSocketTransform(TEXT("lowerarm_l")).TransformPosition(-Combat->RightGloveCenter);
            const FVector Grip = Combat->EquippedWeaponMesh->GetComponentTransform().TransformPosition(FVector(0, 0, LocalGripZ));
            return FVector::Dist(Palm, Grip);
        };

        for (const FName Weapon : {FName(TEXT("Bat")), FName(TEXT("WoodHammer")), FName(TEXT("ToyHammer")), FName(TEXT("Unarmed"))})
        {
            const FString Label = FString::Printf(TEXT("%s @ %d fps"), *Weapon.ToString(), Fps);
            if (!TestTrue(Label + TEXT(" equips"), Combat->InitializeWeapon(Weapon))) { return false; }
            const FDDWeaponRow Row = Combat->GetWeaponData();
            if (!TestNotNull(Label + TEXT(" attack clip"), Row.AttackAnimation.Get())) { return false; }
            const bool bSpin = Row.WeaponType == EDDWeaponType::Spin;
            if (Row.WeaponType == EDDWeaponType::Unarmed) { TestEqual(TEXT("Fist reach"), Row.Range, 140.f); }
            const bool bHeld = bSpin || Row.WeaponType == EDDWeaponType::Unarmed;
            // Independent copy of the curve: linear from 1x to 2x over two seconds while held.
            auto HeldClip = [&](double T) { return bHeld ? (T < 2. ? T + T * T / 4. : 3. + (T - 2.) * 2.) : T; };
            UStaticMeshComponent* OtherHand = Combat->OffhandWeaponMesh;
            if (bSpin)
            {
                if (!TestTrue(TEXT("Matching spin hammer on left forearm"), OtherHand && OtherHand->GetStaticMesh()
                    && OtherHand->GetStaticMesh() == Combat->EquippedWeaponMesh->GetStaticMesh()
                    && OtherHand->GetAttachSocketName() == TEXT("lowerarm_l"))) { return false; }
            }
            else { TestFalse(TEXT("Switching weapons removes the second hammer"), OtherHand && OtherHand->GetStaticMesh()); }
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
            const float WalkSpeed = Attacker->GetCharacterMovement()->MaxWalkSpeed;
            bool bFreeMovement = true;
            Combat->RequestAttack();
            const FDDAttackState Start = Combat->GetAttackState();
            if (!TestTrue(Label + TEXT(" starts"), Start.Phase != EAttackState::Idle)) { return false; }
            const float Duration = bHeld ? 2.5f * FMath::Max(Row.AttackAnimation->GetPlayLength(), Row.AttackInterval)
                : FMath::Max(Start.Duration, Row.AttackInterval) + Dt;
            float FirstHit = -1.f, LastHit = -1.f, FirstPoseTime = -1.f, Rate = 0.f;
            double MaxSupportGap = 0.;
            double MaxHeadTilt = 0., MaxHandleTilt = 0.;
            int32 FrontHits = 0;
            bool bMatchedMontage = false;
            const int32 SpinBlendFrames = FMath::RoundToInt(.1f * Fps);
            const int32 SpinCycleFrames = FMath::RoundToInt(.4f * Fps);
            double PreviousFootYaw = 0., SpinDegrees = 0., MinFootAlignment = 1.;
            double MaxHammerDot = -1.;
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
                if (!bHeld && Combat->GetAttackState().Phase == EAttackState::Active && Combat->EquippedWeaponMesh)
                {
                    if (Weapon == TEXT("WoodHammer"))
                    {
                        MaxSupportGap = FMath::Max(MaxSupportGap, SupportHandGap(WoodGripZ));
                    }
                    const FQuat Rotation = Combat->EquippedWeaponMesh->GetComponentQuat();
                    MaxHeadTilt = FMath::Max(MaxHeadTilt, FMath::Abs(Rotation.GetAxisX().Z));
                    MaxHandleTilt = FMath::Max(MaxHandleTilt, FMath::Abs(Rotation.GetAxisZ().Z));
                }
                if (Row.WeaponType == EDDWeaponType::Unarmed)
                {
                    // Change strafe direction during a single press. The upper-body slot must
                    // not take locomotion away at the beginning of each punch or loop.
                    Attacker->DoMove(Frame < Fps ? 1.f : -1.f, 0.f);
                    const FVector Input = Attacker->ConsumeMovementInputVector();
                    bFreeMovement &= Input.SizeSquared2D() > .99 && !Attacker->IsPlayingRootMotion()
                        && FMath::IsNearlyEqual(Attacker->GetCharacterMovement()->MaxWalkSpeed, WalkSpeed);
                }
                if (bSpin && Frame + 1 >= SpinBlendFrames)
                {
                    for (UStaticMeshComponent* Hammer : {Combat->EquippedWeaponMesh.Get(), OtherHand})
                    {
                        const FQuat Rotation = Hammer->GetComponentQuat();
                        MaxHeadTilt = FMath::Max(MaxHeadTilt, FMath::Abs(Rotation.GetAxisX().Z));
                        MaxHandleTilt = FMath::Max(MaxHandleTilt, FMath::Abs(Rotation.GetAxisZ().Z));
                    }
                    const auto HammerDirection = [&](UStaticMeshComponent* Hammer)
                    {
                        const FVector Head = Hammer->GetComponentTransform().TransformPosition(FVector(0, 0, 57));
                        return (Head - Attacker->GetActorLocation()).GetSafeNormal2D();
                    };
                    MaxHammerDot = FMath::Max(MaxHammerDot, FVector::DotProduct(
                        HammerDirection(Combat->EquippedWeaponMesh), HammerDirection(OtherHand)));
                    // Sample the final ABP pose, including foot IK. The thigh origins follow the pelvis.
                    const FVector Hips = (Mesh->GetSocketLocation(TEXT("thigh_r")) - Mesh->GetSocketLocation(TEXT("thigh_l"))).GetSafeNormal2D();
                    const FVector Feet = (Mesh->GetSocketLocation(TEXT("foot_r")) - Mesh->GetSocketLocation(TEXT("foot_l"))).GetSafeNormal2D();
                    MinFootAlignment = FMath::Min(MinFootAlignment, FVector::DotProduct(Hips, Feet));
                    const double FootYaw = Feet.Rotation().Yaw;
                    if (Frame + 1 > SpinBlendFrames && Frame + 1 <= SpinBlendFrames + SpinCycleFrames)
                    {
                        SpinDegrees += FMath::FindDeltaAngleDegrees(PreviousFootYaw, FootYaw);
                    }
                    PreviousFootYaw = FootYaw;
                }
                if (Front->CurrentDurability >= Before) { continue; }
                if (bSpin) { TestEqual(TEXT("Spin damage per contact"), Before - Front->CurrentDurability, 75.f); }
                const float Time = float(World->GetTimeSeconds() - Start.ServerStartTime);
                if (FrontHits++ == 0)
                {
                    FirstHit = Time;
                    FirstPoseTime = Montage ? Anim->Montage_GetPosition(Montage) : -1.f;
                }
                else
                {
                    // Punches land once per strike window, so consecutive hits may be up to a frame closer together.
                    TestTrue(Label + TEXT(" respects repeat interval"), HeldClip(Time) - HeldClip(LastHit) + .001
                        + (bSpin ? 0. : 2. * Dt) >= Row.AttackInterval);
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
            TestTrue(Label + TEXT(" montage stays on the server clock"), FMath::Abs(FirstPoseTime - HeldClip(FirstHit)) <= Dt + KINDA_SMALL_NUMBER);
            if (bSpin)
            {
                AddInfo(FString::Printf(TEXT("%s: both hands peak head and handle tilt %.2f / %.2f deg"), *Label,
                    FMath::RadiansToDegrees(FMath::Asin(MaxHeadTilt)), FMath::RadiansToDegrees(FMath::Asin(MaxHandleTilt))));
                TestTrue(TEXT("Both spinning hammers stay level after blending"), MaxHeadTilt < .08 && MaxHandleTilt < .08);
                TestTrue(TEXT("Two hammers reach opposite sides during the spin"), MaxHammerDot < -.95);
                TestTrue(TEXT("Spin reaches the same target about twice per revolution"), FrontHits >= 4 && LastHit - FirstHit <= .7f);
                TestTrue(TEXT("Both hammer trails visible during the spin"), FDDSpinTestAccess::BothTrailsVisible(Combat));
                AddInfo(FString::Printf(TEXT("%s: feet turned %.1f degrees in 0.4s, minimum hip alignment %.2f"),
                    *Label, SpinDegrees, MinFootAlignment));
                const double SpinFrom = double(SpinBlendFrames) / Fps, SpinTo = SpinFrom + double(SpinCycleFrames) / Fps;
                TestTrue(Label + TEXT(" feet turn once per clip length"), FMath::IsNearlyEqual(FMath::Abs(SpinDegrees),
                    360. * (HeldClip(SpinTo) - HeldClip(SpinFrom)) / Row.AttackAnimation->GetPlayLength(), 25.));
                TestTrue(Label + TEXT(" feet stay aligned with the pelvis throughout the spin"), MinFootAlignment > .5);
            }
            if (!bHeld)
            {
                AddInfo(FString::Printf(TEXT("%s: peak head and handle tilt %.1f / %.1f deg"), *Label,
                    FMath::RadiansToDegrees(FMath::Asin(MaxHeadTilt)), FMath::RadiansToDegrees(FMath::Asin(MaxHandleTilt))));
                TestTrue(Label + TEXT(" swings with level striking faces"), MaxHeadTilt < .15 && MaxHandleTilt < .35);
                if (Weapon == TEXT("WoodHammer"))
                {
                    AddInfo(FString::Printf(TEXT("WoodHammer support grip gap %.2f cm"), MaxSupportGap));
                    TestTrue(Label + TEXT(" keeps the supporting glove on the handle"), MaxSupportGap < GripToleranceCm);
                }
                TestTrue(Label + TEXT(" hits before recovery"), FirstHit <= Row.Windup + Row.ActiveTime + Dt);
            }
            else
            {
                UAnimMontage* Held = Anim->GetCurrentActiveMontage();
                auto HeldTime = [&]() { return World->GetTimeSeconds() - Start.ServerStartTime; };
                while (HeldTime() < 2.) { Step(); }
                if (!bSpin)
                {
                    // 47 fps never lines up with the punches, so a drifting hit timer would skip some of them.
                    const int32 FirstBeat = FDDSpinTestAccess::SwingBeat(Combat);
                    int32 Punches = 0;
                    for (int32 I = 0; I < 4 * 47; ++I)
                    {
                        Front->InitializeArmor(TEXT("Medium"));
                        StepBy(1.f / 47.f);
                        if (Front->CurrentDurability < Front->MaxDurability) { ++Punches; }
                    }
                    const int32 Sounds = FDDSpinTestAccess::SwingBeat(Combat) - FirstBeat;
                    const float FullRate = Held ? Anim->Montage_GetEffectivePlayRate(Held) : 0.f;
                    AddInfo(FString::Printf(TEXT("%s: full speed rate %.2f, %d front hits and %d swing sounds in four seconds"),
                        *Label, FullRate, Punches, Sounds));
                    TestTrue(TEXT("Held punches top out at twice the speed"), FMath::IsNearlyEqual(FullRate, 2.f, .01f));
                    TestTrue(TEXT("Every fast punch lands once"), Punches >= 19 && Punches <= 21 && Sounds >= 19 && Sounds <= 21);
                }
                if (bSpin)
                {
                    // Keep holding: one second at full speed.
                    double LastYaw = (Mesh->GetSocketLocation(TEXT("foot_r")) - Mesh->GetSocketLocation(TEXT("foot_l"))).Rotation().Yaw;
                    double Turned = 0.;
                    int32 FullSpeedHits = 0;
                    for (int32 I = 0; I < Fps; ++I)
                    {
                        Front->InitializeArmor(TEXT("Medium"));
                        Step();
                        if (Front->CurrentDurability < Front->MaxDurability) { ++FullSpeedHits; }
                        const double Yaw = (Mesh->GetSocketLocation(TEXT("foot_r")) - Mesh->GetSocketLocation(TEXT("foot_l"))).Rotation().Yaw;
                        Turned += FMath::FindDeltaAngleDegrees(LastYaw, Yaw);
                        LastYaw = Yaw;
                    }
                    const float FullRate = Held ? Anim->Montage_GetEffectivePlayRate(Held) : 0.f;
                    AddInfo(FString::Printf(TEXT("%s: full speed rate %.2f, %.0f degrees and %d front hits in one second"),
                        *Label, FullRate, FMath::Abs(Turned), FullSpeedHits));
                    TestTrue(TEXT("Held spin tops out at twice the speed"), FMath::IsNearlyEqual(FullRate, 2.f, .01f)
                        && FMath::IsNearlyEqual(FMath::Abs(Turned), 1800., 40.));
                    TestTrue(TEXT("Faster rotation hits more often, at most twice as often"), FullSpeedHits >= 8 && FullSpeedHits <= 10);
                    const double Drift = FMath::Abs(Anim->Montage_GetPosition(Held) - FMath::Fmod(HeldClip(HeldTime()), double(Row.AttackAnimation->GetPlayLength())));
                    TestTrue(TEXT("Accelerated clip stays on the server clock"), FMath::Min(Drift, Row.AttackAnimation->GetPlayLength() - Drift) <= 2. * Dt + KINDA_SMALL_NUMBER);
                }
                if (Row.WeaponType == EDDWeaponType::Unarmed)
                {
                    // A single unarmed clip already includes two hits. Check the third loop.
                    TestTrue(Label + TEXT(" continues punching beyond two loops"),
                        Held && Held->GetFirstAnimReference() == Row.AttackAnimation.Get()
                        && Anim->Montage_IsPlaying(Held) && HeldClip(LastHit) > 2. * Row.AttackAnimation->GetPlayLength());
                    TestTrue(Label + TEXT(" keeps free movement throughout the hold"), bFreeMovement);
                }
                Combat->RequestStopAttack();
                const float BeforeRelease = Front->CurrentDurability + Rear->CurrentDurability;
                for (int32 I = 0; I < FMath::CeilToInt((Row.AttackInterval + .1f) * Fps); ++I) { Step(); }
                TestEqual(Label + TEXT(" no damage after release"), Front->CurrentDurability + Rear->CurrentDurability, BeforeRelease);
                {
                    Combat->RequestAttack();
                    for (int32 I = 0; I < 3; ++I) { Step(); }
                    UAnimMontage* Again = Anim->GetCurrentActiveMontage();
                    TestTrue(Label + TEXT(" starts slow again after release"), Again && Anim->Montage_GetEffectivePlayRate(Again) < 1.1f);
                    Combat->RequestStopAttack();
                    for (int32 I = 0; I < Fps / 2; ++I) { Step(); }
                }
                TestFalse(Label + TEXT(" stops the held montage on release"), Held && Anim->Montage_IsActive(Held));
            }
            TestTrue(Label + TEXT(" returns to idle"), Combat->GetAttackState().Phase == EAttackState::Idle);
        }

        // A hold outlasts the entire one-shot clip. Verify the final attached mesh, not just its curve.
        if (!TestTrue(TEXT("Terrain hammer equips"), Combat->InitializeWeapon(TEXT("TerrainHammer")))
            || !TestNotNull(TEXT("Hammer mesh"), Combat->EquippedWeaponMesh.Get())) { return false; }
        const FDDWeaponRow Slam = Combat->GetWeaponData();
        const FDDWeaponCooldownRow* Tuning = Combat->WeaponCooldownTable
            ? Combat->WeaponCooldownTable->FindRow<FDDWeaponCooldownRow>(TEXT("TerrainHammer"), TEXT("SlamTest")) : nullptr;
        if (!TestNotNull(TEXT("Terrain hammer cooldown row"), Tuning)) { return false; }
        ADDArenaZone* Platform = World->SpawnActor<ADDArenaZone>(FVector(300, 0, -138), FRotator::ZeroRotator, Spawn);
        if (!TestNotNull(TEXT("Platform"), Platform)) { return false; }
        if (!Platform->HasActorBegunPlay()) { Platform->DispatchBeginPlay(); }
        UStaticMeshComponent* Tile = Platform->FindComponentByClass<UStaticMeshComponent>();
        UMaterialInterface* BaseMaterial = Tile->GetMaterial(0);
        auto* HammerMID = Cast<UMaterialInstanceDynamic>(Combat->EquippedWeaponMesh->GetMaterial(0));
        if (!TestNotNull(TEXT("Slam hammer color material"), HammerMID)) { return false; }
        auto Tint = [&]() { return HammerMID->K2_GetVectorParameterValue(TEXT("DiffuseColor")); };
        const FLinearColor Ready = Tint();
        TestTrue(TEXT("Ready hammer is green"), Ready.G > .8f && Ready.R < .2f);
        for (int32 I = 0; I < Fps / 5; ++I) { Step(); }
        auto* Preview = Cast<UMaterialInstanceDynamic>(Tile->GetMaterial(0));
        if (!TestNotNull(TEXT("Forward tile has a local aim preview"), Preview)) { return false; }
        const FLinearColor Orange = Preview->K2_GetVectorParameterValue(TEXT("DiffuseColor"));
        TestTrue(TEXT("Preview shows orange without a replicated warning"), !Platform->HasHammerWarning()
            && Orange.R > Orange.G && Orange.G > Orange.B && Orange.G > .15f);
        Attacker->SetActorRotation(FRotator(0,90,0));
        for (int32 I = 0; I < Fps / 5; ++I) { Step(); }
        TestTrue(TEXT("Looking away restores the tile"), Tile->GetMaterial(0) == BaseMaterial);
        Attacker->SetActorRotation(FRotator::ZeroRotator);
        for (int32 I = 0; I < Fps / 5; ++I) { Step(); }
        // Use the actor's frame so the test can move and turn during the slam.
        auto HammerPoint = [&](double LocalZ)
        {
            const FVector Point = Combat->EquippedWeaponMesh->GetComponentTransform().TransformPosition(FVector(0, 0, LocalZ));
            return Attacker->GetActorTransform().InverseTransformPosition(Point);
        };
        auto HeadHeight = [&]() { return HammerPoint(90.).Z; };
        Combat->RequestAttack();
        for (int32 I = 0; I < 2 * Fps; ++I) { Step(); }
        UAnimMontage* Overhead = Anim->GetCurrentActiveMontage();
        const float HoldPosition = Overhead ? Anim->Montage_GetPosition(Overhead) : -1.f;
        const FVector Top = HammerPoint(90.);
        const double Raised = Top.Z;
        double MaxSlamGap = SupportHandGap(SlamGripZ);
        const FVector Grip = HammerPoint(SlamGripZ);
        TestTrue(TEXT("Held hammer stands vertically above the hands"), (Top - Grip).Size2D() < 3. && Top.Z > Grip.Z);
        double MaxSide = FMath::Max(FMath::Abs(Top.Y), FMath::Abs(Grip.Y));
        double PreviousHeight = Raised;
        double FurthestX = Top.X;
        bool bDescending = true;
        TestTrue(TEXT("Warning remains through long hold"), Combat->IsTerrainCharging() && Platform->HasHammerWarning());
        TestTrue(TEXT("Visible warning takes priority over preview"), Tile->GetMaterial(0) != Preview && Tile->GetMaterial(0) != BaseMaterial);
        TestTrue(TEXT("Slam remains overhead"), Raised > 100. && FMath::IsNearlyEqual(HoldPosition, Slam.Windup * .5f, Dt));
        // Turn between two warning updates, then move during the downswing.
        // The strike must still hit the last warning set.
        Attacker->SetActorRotation(FRotator(0,90,0));
        Combat->RequestStopAttack();
        TestFalse(TEXT("Release clears warning"), Platform->HasHammerWarning());
        TestTrue(TEXT("Release immediately turns the hammer red"), Tint().R > .9f && Tint().G < .1f);
        TestTrue(TEXT("No preview during cooldown"), Tile->GetMaterial(0) == BaseMaterial);
        Attacker->SetActorRotation(FRotator::ZeroRotator);
        Attacker->SetActorLocation(FVector(0,150,0));
        int32 StrikeFrame = 0;
        while (StrikeFrame < Fps && Platform->GetZoneData().State != EZoneState::Collapsed)
        {
            Step();
            ++StrikeFrame;
            MaxSlamGap = FMath::Max(MaxSlamGap, SupportHandGap(SlamGripZ));
            const FVector Head = HammerPoint(90.);
            MaxSide = FMath::Max3(MaxSide, FMath::Abs(Head.Y), FMath::Abs(HammerPoint(SlamGripZ).Y));
            FurthestX = FMath::Max(FurthestX, Head.X);
            bDescending &= Head.Z <= PreviousHeight + 1.;
            PreviousHeight = Head.Z;
        }
        AddInfo(FString::Printf(TEXT("Slam @ %d fps: hold %.3fs, head %.1f -> %.1f, impact %.3fs after release"),
            Fps, HoldPosition, Raised, HeadHeight(), StrikeFrame * Dt));
        TestTrue(TEXT("Warned platform breaks on contact"), FMath::IsNearlyEqual(StrikeFrame * Dt, Slam.Windup * .5f, Dt + KINDA_SMALL_NUMBER)
            && Platform->GetZoneData().State == EZoneState::Collapsed && HeadHeight() < -30.);
        const double ImpactX = HammerPoint(90.).X;
        const double Pullback = FurthestX - ImpactX;
        AddInfo(FString::Printf(TEXT("Vertical slam @ %d fps: lateral drift %.2f cm, pullback %.2f cm"), Fps, MaxSide, Pullback));
        TestTrue(TEXT("Slam drops straight down in front"), bDescending && MaxSide < 4. && Pullback < 18. && ImpactX > 60.);
        AddInfo(FString::Printf(TEXT("Slam support grip gap %.2f cm"), MaxSlamGap));
        TestTrue(TEXT("Both hands grip the hammer through hold and impact"), MaxSlamGap < GripToleranceCm);
        // After contact the head should recover without a second downward swing.
        double PeakHeight = HeadHeight(), Drop = 0.;
        const int32 ReadyFrame = FMath::CeilToInt(FMath::Max3(Tuning->CooldownSeconds, Slam.AttackInterval,
            Slam.Windup * .5f + Slam.ActiveTime + Slam.Recovery) * Fps);
        for (int32 I = StrikeFrame + 1; I < ReadyFrame; ++I)
        {
            Step();
            if (I == ReadyFrame / 2) { TestTrue(TEXT("Hammer transitions through yellow"), Tint().R > .65f && Tint().G > .65f); }
            if ((I - StrikeFrame) * Dt <= .6f)
            {
                PeakHeight = FMath::Max(PeakHeight, HeadHeight());
                Drop = FMath::Max(Drop, PeakHeight - HeadHeight());
            }
        }
        AddInfo(FString::Printf(TEXT("Slam cooldown %.2fs, maximum return dip %.2fcm"), Tuning->CooldownSeconds, Drop));
        TestTrue(TEXT("Slam returns without a second dip"), Drop < 4.);
        Attacker->SetActorLocation(FVector::ZeroVector);
        Platform->ResetZone();
        Combat->RequestAttack();
        TestFalse(TEXT("Re-press rejected until cooldown expires"), Combat->IsTerrainCharging() || Platform->HasHammerWarning());
        Step(); Step();
        TestTrue(TEXT("Green returns when the cooldown ends"), Tint().Equals(Ready, .01f));
        Combat->RequestAttack();
        TestTrue(TEXT("Can charge again after cooldown"), Combat->IsTerrainCharging());
        for (int32 I = 0; I < Fps / 2; ++I) { Step(); }
        Combat->CancelAttack();
        for (int32 I = 0; I < Fps; ++I) { Step(); }
        TestTrue(TEXT("Cancel clears held slam"), !Platform->HasHammerWarning() && Platform->GetZoneData().State != EZoneState::Collapsed
            && HeadHeight() < 80. && Combat->CanAttack());
        // A changed table value must affect the next attack without rebuilding.
        UDataTable* OverrideTable = NewObject<UDataTable>(Combat);
        OverrideTable->RowStruct = FDDWeaponCooldownRow::StaticStruct();
        FDDWeaponCooldownRow Longer;
        Longer.CooldownSeconds = 4.f;
        OverrideTable->AddRow(TEXT("TerrainHammer"), Longer);
        Combat->WeaponCooldownTable = OverrideTable;
        Combat->RequestAttack();
        Combat->RequestStopAttack();
        for (int32 I = 0; I < FMath::RoundToInt(Slam.Windup * Fps) - 1; ++I) { Step(); }
        TestTrue(TEXT("Tap winds up before impact"), Platform->GetZoneData().State != EZoneState::Collapsed);
        Step(); Step();
        TestTrue(TEXT("Both hands grip on a quick slam"), SupportHandGap(SlamGripZ) < GripToleranceCm);
        TestTrue(TEXT("Tap still lands"), Platform->GetZoneData().State == EZoneState::Collapsed && HeadHeight() < -30.);
        for (int32 I = 0; I < 3 * Fps; ++I) { Step(); }
        TestFalse(TEXT("Custom four-second cooldown still active after three seconds"), Combat->CanAttack());

        if (!TestTrue(TEXT("Charge shield equips"), Combat->InitializeWeapon(TEXT("ChargeShield")))) { return false; }
        UStaticMeshComponent* Shield = Combat->EquippedWeaponMesh.Get();
        if (!Shield || !Shield->GetStaticMesh()) { AddError(TEXT("Missing shield mesh")); return false; }
        const FVector MeshCenter = Shield->GetStaticMesh()->GetBoundingBox().GetCenter();
        auto ShieldOffset = [&]()
        {
            return Attacker->GetActorTransform().InverseTransformPosition(Shield->GetComponentTransform().TransformPosition(MeshCenter));
        };
        const FVector Center = Shield->GetRelativeTransform().TransformPosition(MeshCenter);
        const FVector Palm(38.6, -27.8, 30.4);
        const double AlongArm = FVector::DotProduct(Center, Palm) / Palm.SizeSquared();
        TestTrue(TEXT("Shield center lies on the left forearm"),
            Shield->GetAttachSocketName() == TEXT("lowerarm_l") && AlongArm > .2 && AlongArm < .85);
        Front->InitializeArmor(TEXT("Medium"));
        Front->GetOwner()->SetActorLocation(FVector(180.,0.,0.));
        UCharacterMovementComponent* Movement = Attacker->GetCharacterMovement();
        const float Walk = Movement->MaxWalkSpeed, Accel = Movement->MaxAcceleration;
        Combat->RequestAttack();
        TestTrue(TEXT("Charge increases speed and acceleration"), Walk > 0.f && Accel > 0.f
            && FMath::IsNearlyEqual(Movement->MaxWalkSpeed, Walk * 2.f, .01f)
            && FMath::IsNearlyEqual(Movement->MaxAcceleration, Accel * 1.8f, .01f));
        const FDDWeaponRow Rush = Combat->GetWeaponData();
        if (!TestNotNull(TEXT("Shield rush animation"), Rush.AttackAnimation.Get())) { return false; }
        // Feed the locomotion graph forward input while advancing the test pawn
        // manually. The isolated world has no floor for a full physics step.
        const int32 RushFrames = FMath::CeilToInt(2.5f * Rush.AttackAnimation->GetPlayLength() * Fps);
        bool bBraced = true;
        float MinStride = 0.f, MaxStride = 0.f;
        for (int32 I = 0; I < RushFrames; ++I)
        {
            Movement->AddInputVector(FVector::ForwardVector);
            Movement->TickComponent(0.f, LEVELTICK_All, nullptr);
            Movement->Velocity = FVector(Movement->MaxWalkSpeed, 0, 0);
            Attacker->AddActorWorldOffset(Movement->Velocity * Dt);
            Step();
            if (I < Fps / 5) { continue; }
            const FVector Offset = ShieldOffset();
            bBraced &= Offset.X > 45. && FMath::Abs(Offset.Y) < 26. && Offset.Z > 18.
                && FVector::DotProduct(Shield->GetComponentQuat().GetAxisY(), Attacker->GetActorForwardVector()) > .85
                && Shield->GetComponentQuat().GetAxisZ().Z > .30;
            const float Stride = (Mesh->GetSocketLocation(TEXT("foot_l")) - Mesh->GetSocketLocation(TEXT("foot_r"))).X;
            MinStride = FMath::Min(MinStride, Stride);
            MaxStride = FMath::Max(MaxStride, Stride);
        }
        UAnimMontage* Charge = Anim->GetCurrentActiveMontage();
        TestTrue(TEXT("Shield brace loops on the upper body"), Charge && Charge->GetFirstAnimReference() == Rush.AttackAnimation.Get()
            && Anim->Montage_IsPlaying(Charge) && !Rush.AttackAnimation->HasRootMotion());
        TestTrue(TEXT("Shield covers the chest without flipping over through successive loops"), bBraced);
        TestTrue(TEXT("Both legs continue to run during the charge"), MinStride < -10.f && MaxStride > 10.f);
        TestTrue(TEXT("Forearm shield reaches a target straight ahead"), Front->CurrentDurability < Front->MaxDurability);
        UProceduralMeshComponent* Trail = FDDSpinTestAccess::ChargeTrail(Combat);
        if (!TestNotNull(TEXT("Active rush trail"), Trail)) { return false; }
        const FProcMeshSection* Section = Trail->GetProcMeshSection(0);
        TestTrue(TEXT("Rush has visible geometry with no collision"), Trail->IsVisible() && Section
            && !Section->ProcIndexBuffer.IsEmpty() && Trail->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        Combat->RequestStopAttack();
        TestTrue(TEXT("Release restores movement and hides trail"), !Trail->IsVisible()
            && FMath::IsNearlyEqual(Movement->MaxWalkSpeed, Walk) && FMath::IsNearlyEqual(Movement->MaxAcceleration, Accel));
        Movement->Velocity = FVector::ZeroVector;
        Movement->TickComponent(0.f, LEVELTICK_All, nullptr);
        for (int32 I = 0; I < Fps / 4; ++I) { Step(); }
        TestFalse(TEXT("Shield brace ends on release"), Charge && Anim->Montage_IsActive(Charge));
        TestTrue(TEXT("Shield returns to the left side"), ShieldOffset().Y < -30.);
    }
    return !HasAnyErrors();
}
#endif
