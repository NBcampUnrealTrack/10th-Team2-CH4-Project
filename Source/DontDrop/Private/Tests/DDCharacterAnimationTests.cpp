#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Character/DontDropCharacter.h"
#include "Combat/CombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDCharacterAnimationTest, "DontDrop.Character.CombatAnimation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDDCharacterAnimationTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    UClass* Class = LoadClass<ADontDropCharacter>(nullptr, TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter.BP_DontDropCharacter_C"));
    ADontDropCharacter* C = Class ? World->SpawnActor<ADontDropCharacter>(Class) : nullptr;
    if (TestNotNull(TEXT("Character spawns"), C))
    {
        TestTrue(TEXT("Mesh uses animation blueprint"), C->GetMesh()->GetAnimationMode() == EAnimationMode::AnimationBlueprint);
        TestNotNull(TEXT("Animation blueprint assigned"), C->GetMesh()->GetAnimClass());
        UCombatComponent* Combat = C->FindComponentByClass<UCombatComponent>();
        if (TestNotNull(TEXT("Combat component preserved"), Combat))
        {
            TestTrue(TEXT("Server equipment initialization preserved"), Combat->InitializeWeapon(Combat->DefaultWeaponID));
            Combat->RequestCombatBlock(true);
            C->Tick(.016f);
            TestTrue(TEXT("Guard does not replace ABP with single node playback"), C->GetMesh()->GetAnimationMode() == EAnimationMode::AnimationBlueprint);
            Combat->RequestCombatBlock(false);
            Combat->RequestAttack();
            C->Tick(.016f);
            TestTrue(TEXT("Attack does not replace ABP with single node playback"), C->GetMesh()->GetAnimationMode() == EAnimationMode::AnimationBlueprint);
        }
    }
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return !HasAnyErrors();
}
#endif
