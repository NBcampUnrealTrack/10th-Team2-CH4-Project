#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Character/DontDropCharacter.h"
#include "Combat/DDCombatTypes.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"

struct FDDCharacterAnimationTestAccess
{
    static void Update(ADontDropCharacter* C, const FDDAttackState& State, bool Block, float Delta, double Time)
    { C->UpdateCombatAnimation(State, Block, Delta, Time); }
    static UAnimSequence* Attack(ADontDropCharacter* C) { return C->CombatAttackAnimation; }
    static UAnimSequence* Enter(ADontDropCharacter* C) { return C->CombatGuardEnterAnimation; }
    static UAnimSequence* Loop(ADontDropCharacter* C) { return C->CombatGuardLoopAnimation; }
    static UAnimSequence* Exit(ADontDropCharacter* C) { return C->CombatGuardExitAnimation; }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDCharacterAnimationTest, "DontDrop.Character.CombatAnimation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDDCharacterAnimationTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    UClass* Class = LoadClass<ADontDropCharacter>(nullptr, TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter.BP_DontDropCharacter_C"));
    ADontDropCharacter* C = Class ? World->SpawnActor<ADontDropCharacter>(Class) : nullptr;
    if (TestNotNull(TEXT("Imported character spawns"), C))
    {
        using A = FDDCharacterAnimationTestAccess;
        const bool Ready = A::Attack(C) && A::Enter(C) && A::Loop(C) && A::Exit(C);
        TestTrue(TEXT("All four animation assets assigned"), Ready);
        if (Ready)
        {
            FDDAttackState State;
            auto Current = [&]() -> UAnimationAsset* { auto* I = C->GetMesh()->GetSingleNodeInstance(); return I ? I->GetCurrentAsset() : nullptr; };
            A::Update(C, State, true, 10.f, 0);
            TestTrue(TEXT("Guard starts with enter animation"), Current() == A::Enter(C));
            A::Update(C, State, true, .1f, 0);
            TestTrue(TEXT("Held guard transitions to loop"), Current() == A::Loop(C));
            A::Update(C, State, false, 10.f, 0);
            TestTrue(TEXT("Release plays exit"), Current() == A::Exit(C));
            A::Update(C, State, false, .1f, 0);
            TestTrue(TEXT("Guard exit restores locomotion"), C->GetMesh()->GetAnimationMode() == EAnimationMode::AnimationBlueprint);
            State.Phase = EAttackState::Active; State.Duration = 2.f; State.ServerStartTime = 10.;
            A::Update(C, State, false, .1f, 11.);
            TestTrue(TEXT("Approved attack plays sequence"), Current() == A::Attack(C));
            TestEqual(TEXT("Attack pose matches replicated time"), C->GetMesh()->GetSingleNodeInstance()->GetCurrentTime(), A::Attack(C)->GetPlayLength() * .5f);
            State.Duration = 0;
            A::Update(C, State, false, .1f, 100.);
            TestTrue(TEXT("Held spin keeps playing"), Current() == A::Attack(C));
            State.Phase = EAttackState::Idle;
            A::Update(C, State, false, .1f, 101.);
            TestTrue(TEXT("Attack release/cancel restores locomotion"), C->GetMesh()->GetAnimationMode() == EAnimationMode::AnimationBlueprint);
            A::Update(C, State, true, .01f, 101.);
            A::Update(C, State, false, .01f, 101.);
            TestTrue(TEXT("Early release interrupts guard enter"), Current() == A::Exit(C));
            A::Update(C, State, true, .01f, 101.);
            TestTrue(TEXT("Repress interrupts guard exit"), Current() == A::Enter(C));
        }
    }
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
