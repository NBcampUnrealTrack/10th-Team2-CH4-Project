#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Character/DontDropCharacter.h"
#include "Combat/ChargeMovementComponent.h"
#include "Combat/CombatComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDChargeMovementTest, "DontDrop.Combat.ChargeMovement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDChargeMovementTest::RunTest(const FString& Parameters)
{
    UClass* Class = LoadClass<ADontDropCharacter>(nullptr,
        TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter.BP_DontDropCharacter_C"));
    if (!TestNotNull(TEXT("Player Blueprint"), Class)) { return false; }
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    World->InitializeActorsForPlay(FURL());
    ADontDropCharacter* Pawn = World->SpawnActor<ADontDropCharacter>(Class);
    APlayerController* Controller = World->SpawnActor<APlayerController>();
    if (!Pawn || !Controller) { AddError(TEXT("Cannot spawn charge test pawn")); return false; }
    Controller->Possess(Pawn);
    if (!Pawn->HasActorBegunPlay()) { Pawn->DispatchBeginPlay(); }
    UCharacterMovementComponent* Movement = Pawn->GetCharacterMovement();
    Movement->SetMovementMode(MOVE_Walking);
    UCombatComponent* Combat = Pawn->FindComponentByClass<UCombatComponent>();
    UChargeMovementComponent* Rush = Pawn->FindComponentByClass<UChargeMovementComponent>();
    if (!Combat || !Rush || !Combat->InitializeWeapon(TEXT("ChargeShield")))
    {
        AddError(TEXT("Cannot initialize shield"));
        return false;
    }

    const float Walk = Movement->MaxWalkSpeed;
    const float Brake = Movement->BrakingDecelerationWalking;
    const float Friction = Movement->GroundFriction;
    for (const int32 Fps : {30, 60})
    {
        const bool bFromRest = Fps == 60;
        const float Dt = 1.f / Fps;
        const double Entry = bFromRest ? 0. : Walk;
        Movement->Velocity = FVector(Entry, 0., 70.);
        Pawn->AddMovementInput(FVector::RightVector, 1.f);
        Combat->RequestAttack();
        TestTrue(TEXT("Entry halves horizontal speed only"), Rush->IsCharging()
            && Movement->Velocity.Equals(FVector(Entry * .5, 0., 70.)) && Pawn->GetPendingMovementInputVector().IsNearlyZero());
        TestTrue(TEXT("Top speed uses weighted walk speed"), FMath::IsNearlyEqual(Movement->MaxWalkSpeed, Walk * 2.f));
        Controller->SetControlRotation(FRotator(27., 90., 0.));
        Rush->HandleMovementInput(1.f);
        bool bSmooth = true;
        double LastInput = 0.;
        for (int32 Frame = 0; Frame < 2 * Fps; ++Frame)
        {
            World->Tick(LEVELTICK_TimeOnly, Dt);
            Combat->TickComponent(Dt, LEVELTICK_All, nullptr);
            Rush->TickComponent(Dt, LEVELTICK_All, nullptr);
            const FVector Input = Pawn->ConsumeMovementInputVector();
            bSmooth &= FMath::IsNearlyZero(Input.Z) && Input.Size() >= LastInput - .0001 && Input.Size() <= 1.0001;
            if (Frame == Fps / 4) { bSmooth &= Input.Size() < .45; }
            LastInput = Input.Size();
        }
        TestTrue(TEXT("Drive eases to full strength without extra phase input"), bSmooth && LastInput > .999);
        TestTrue(TEXT("Steering preserves vertical look"), FMath::IsNearlyEqual(Controller->GetControlRotation().Pitch, 27., .01));
        TestTrue(TEXT("Active transition does not halve speed again"), FMath::IsNearlyEqual(Movement->Velocity.X, Entry * .5, .01));

        const FVector FullSpeed(Movement->MaxWalkSpeed, 0., 0.);
        Movement->Velocity = FullSpeed;
        if (bFromRest) { Combat->CancelAttack(); }
        else { Combat->RequestStopAttack(); }
        TestTrue(TEXT("Exit restores walk cap and steering"), FMath::IsNearlyEqual(Movement->MaxWalkSpeed, Walk)
            && Movement->bOrientRotationToMovement && !Movement->bUseControllerDesiredRotation);
        if (!bFromRest)
        {
            Movement->CalcVelocity(Dt, Movement->GroundFriction, false, Movement->BrakingDecelerationWalking);
            const double CoastSpeed = Movement->Velocity.Size2D();
            Movement->Velocity = FullSpeed;
            Movement->CalcVelocity(Dt, Friction, false, Brake);
            TestTrue(TEXT("Release carries more momentum than ordinary braking"), CoastSpeed > Movement->Velocity.Size2D());
            Rush->TickComponent(.5f, LEVELTICK_All, nullptr);
        }
        TestTrue(TEXT("Cancel restores braking immediately, release restores it after the coast"),
            FMath::IsNearlyEqual(Movement->BrakingDecelerationWalking, Brake) && FMath::IsNearlyEqual(Movement->GroundFriction, Friction));
    }
    // Exercise CharacterMovement itself. Its analog speed cap and braking must
    // preserve the ramp on the ground, not just produce the right input values.
    AActor* Floor = World->SpawnActor<AActor>();
    UBoxComponent* Ground = NewObject<UBoxComponent>(Floor);
    Floor->SetRootComponent(Ground);
    Ground->SetBoxExtent(FVector(10000., 10000., 10.));
    Ground->SetCollisionProfileName(TEXT("BlockAll"));
    Ground->RegisterComponent();
    Floor->SetActorLocation(FVector(0., 0., -Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 12.));
    constexpr float Dt = 1.f / 60.f;
    Controller->SetControlRotation(FRotator::ZeroRotator);
    Movement->Velocity = FVector::ZeroVector;
    Movement->SetMovementMode(MOVE_Walking);
    auto StepOnFloor = [&]()
    {
        World->Tick(LEVELTICK_TimeOnly, Dt);
        Combat->TickComponent(Dt, LEVELTICK_All, nullptr);
        Rush->TickComponent(Dt, LEVELTICK_All, nullptr);
        Movement->TickComponent(Dt, LEVELTICK_All, nullptr);
        return Movement->Velocity.Size2D();
    };
    Combat->RequestAttack();
    double Early = 0., Middle = 0., Peak = 0.;
    for (int32 Frame = 1; Frame <= 100; ++Frame)
    {
        const double Speed = StepOnFloor();
        if (Frame == 18) { Early = Speed; }
        if (Frame == 42) { Middle = Speed; }
        Peak = FMath::Max(Peak, Speed);
    }
    Combat->RequestStopAttack();
    const FVector Release = Pawn->GetActorLocation();
    for (int32 Frame = 0; Frame < 24; ++Frame) { StepOnFloor(); }
    const double Coast = FVector::Dist2D(Release, Pawn->GetActorLocation());
    AddInfo(FString::Printf(TEXT("DD Balance: walk %.1f, 0.3s %.1f, 0.7s %.1f, peak %.1f cm/s, coast %.1f cm"),
        Walk, Early, Middle, Peak, Coast));
    TestTrue(TEXT("Ground acceleration rises gradually to twice walk speed"), Early > 0. && Early < Walk * .6
        && Middle > Early && Middle < Peak && FMath::IsNearlyEqual(Peak, 2. * Walk, 1.));
    TestTrue(TEXT("Voluntary release coasts across the floor"), Coast > Walk * .08 && Movement->IsMovingOnGround());
    return !HasAnyErrors();
}
#endif
