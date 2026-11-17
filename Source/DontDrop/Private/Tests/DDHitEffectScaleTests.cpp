#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/DDCombatTypes.h"
#include "Combat/ArmorComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDHitEffectScaleTest, "DontDrop.Combat.HitEffectDamageScale",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDHitEffectScaleTest::RunTest(const FString& Parameters)
{
    FDDHitEffectScaleSettings Settings;
    TestEqual(TEXT("Spin damage"), Settings.Evaluate(20.f), .6f);
    TestEqual(TEXT("Reference damage"), Settings.Evaluate(100.f), 1.f);
    TestEqual(TEXT("Heavy damage"), Settings.Evaluate(200.f), 1.4f);
    TestEqual(TEXT("Maximum"), Settings.Evaluate(300.f), 1.7f);
    TestEqual(TEXT("Overflow clamped"), Settings.Evaluate(10000.f), 1.7f);
    TestEqual(TEXT("Zero remains visible"), Settings.Evaluate(0.f), .6f);
    TestEqual(TEXT("Reduced guard hit"), Settings.Evaluate(50.f), .75f);
    Settings.ArmorBreakMultiplier = 1.2f;
    TestEqual(TEXT("Optional break emphasis"), Settings.Evaluate(100.f, true), 1.2f);
    TestEqual(TEXT("Break emphasis remains capped"), Settings.Evaluate(300.f, true), 1.7f);

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    AActor* Owner = World->SpawnActor<AActor>();
    UArmorComponent* Armor = NewObject<UArmorComponent>(Owner);
    Armor->RegisterComponent();
    Armor->ArmorTable = NewObject<UDataTable>(Armor);
    Armor->ArmorTable->RowStruct = FDDArmorRow::StaticStruct();
    Armor->ArmorTable->AddRow(TEXT("Medium"), FDDArmorRow());
    Armor->InitializeArmor(TEXT("Medium"));
    Armor->ApplyDurabilityDamage(280.f);
    const float Before = Armor->CurrentDurability;
    Armor->ApplyDurabilityDamage(200.f);
    TestEqual(TEXT("Overkill uses only remaining durability"), Settings.Evaluate(Before - Armor->CurrentDurability), .6f);
    TestEqual(TEXT("Overflow still damages body"), Armor->GetPreHitSnapshot().BodyAccumulatedDamage, 180.f);
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}
#endif
