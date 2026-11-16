#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/Pawn.h"
#include "Character/DontDropPlayerController.h"
#include "System/DDLobbyGameMode.h"
#include "Combat/CombatComponent.h"
#include "Combat/ArmorComponent.h"
#include "Combat/CombatEquipmentInterface.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDLobbyWeaponTest, "DontDrop.Lobby.WeaponSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDLobbyWeaponTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
    World->SetGameInstance(Instance);
    World->GetWorldSettings()->DefaultGameMode = ADDLobbyGameMode::StaticClass();
    World->SetGameMode(FURL());
    World->InitializeActorsForPlay(FURL());
    ADDLobbyGameMode* Mode = World->GetAuthGameMode<ADDLobbyGameMode>();
    if (!TestNotNull(TEXT("Lobby game mode"), Mode))
    {
        GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
    }
    Mode->LobbyWeaponTable = NewObject<UDataTable>(Mode);
    Mode->LobbyWeaponTable->RowStruct = FDDWeaponRow::StaticStruct();
    Mode->LobbyWeaponTable->AddRow(TEXT("WoodHammer"), FDDWeaponRow());
    FDDWeaponRow Bad; Bad.Range = -1.f;
    Mode->LobbyWeaponTable->AddRow(TEXT("Broken"), Bad);
    ADontDropPlayerController* PC = World->SpawnActor<ADontDropPlayerController>();
    TestTrue(TEXT("Selection works without lobby pawn"),
        Mode->TryApplyLobbyWeaponSelection(PC, TEXT("WoodHammer")) == EDDLobbyWeaponResult::Success);
    TestTrue(TEXT("Unknown ID rejected"),
        Mode->TryApplyLobbyWeaponSelection(PC, TEXT("Missing")) == EDDLobbyWeaponResult::InvalidWeaponID);
    TestTrue(TEXT("Malformed row rejected"),
        Mode->TryApplyLobbyWeaponSelection(PC, TEXT("Broken")) == EDDLobbyWeaponResult::InvalidWeaponID);
    TestEqual(TEXT("Failure preserves accepted selection"), PC->GetSelectedLobbyWeaponID(), FName(TEXT("WoodHammer")));
    TestTrue(TEXT("Null player rejected"),
        Mode->TryApplyLobbyWeaponSelection(nullptr, TEXT("WoodHammer")) == EDDLobbyWeaponResult::InvalidPlayer);

    ADontDropPlayerController* Replacement = World->SpawnActor<ADontDropPlayerController>();
    PC->SeamlessTravelTo(Replacement);
    TestEqual(TEXT("Selection transfers to replacement controller"), Replacement->GetSelectedLobbyWeaponID(), FName(TEXT("WoodHammer")));
    UClass* CharacterClass = LoadClass<APawn>(nullptr, TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter.BP_DontDropCharacter_C"));
    if (!TestNotNull(TEXT("Character Blueprint loads"), CharacterClass))
    {
        GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
    }
    APawn* Pawn = World->SpawnActor<APawn>(CharacterClass);
    UCombatComponent* Combat = Pawn->FindComponentByClass<UCombatComponent>();
    TestTrue(TEXT("Character implements equipment interface"), Pawn->GetClass()->ImplementsInterface(UCombatEquipmentInterface::StaticClass()));
    Combat->WeaponTable = Mode->LobbyWeaponTable;
    Replacement->Possess(Pawn);
    Mode->LobbyArmorTable = NewObject<UDataTable>(Mode);
    Mode->LobbyArmorTable->RowStruct = FDDArmorRow::StaticStruct();
    Mode->LobbyArmorTable->AddRow(TEXT("Light"), FDDArmorRow());
    FDDArmorRow Heavy; Heavy.ArmorType = EDDArmorType::Heavy; Heavy.HelmetWeight = 15.f;
    Mode->LobbyArmorTable->AddRow(TEXT("Heavy"), Heavy);
    UArmorComponent* Armor = Pawn->FindComponentByClass<UArmorComponent>();
    Armor->ArmorTable = Mode->LobbyArmorTable;
    Armor->InitializeArmor(TEXT("Light"));
    TestTrue(TEXT("Confirm saves both slots without a lobby pawn"),
        Mode->TryInitializeEquipment(PC, TEXT("WoodHammer"), TEXT("Heavy")) == EDDLobbyWeaponResult::Success);
    TestTrue(TEXT("Unknown armor rejected"),
        Mode->TryInitializeEquipment(PC, TEXT("WoodHammer"), TEXT("Missing")) == EDDLobbyWeaponResult::InvalidArmorID);
    TestEqual(TEXT("Failed confirmation preserves armor selection"), PC->GetSelectedLobbyArmorID(), FName(TEXT("Heavy")));
    Replacement->UnPossess();
    PC->SeamlessTravelTo(Replacement);
    Replacement->Possess(Pawn);
    World->GetTimerManager().Tick(0.1f);
    TestEqual(TEXT("Selected weapon applied after possession"), Combat->WeaponID, FName(TEXT("WoodHammer")));
    TestEqual(TEXT("Both-slot selection transfers and equips armor"), Armor->ArmorID, FName(TEXT("Heavy")));
    TestEqual(TEXT("Armor row data is applied"), Armor->GetArmorData().HelmetWeight, Heavy.HelmetWeight);
    TestTrue(TEXT("Invalid confirmation cannot change current slots"),
        Mode->TryInitializeEquipment(Replacement, TEXT("Missing"), TEXT("Light")) == EDDLobbyWeaponResult::InvalidWeaponID);
    TestEqual(TEXT("Failed confirmation leaves current armor intact"), Armor->ArmorID, FName(TEXT("Heavy")));
    TestTrue(TEXT("Valid confirmation applies immediately"),
        Mode->TryInitializeEquipment(Replacement, TEXT("WoodHammer"), TEXT("Light")) == EDDLobbyWeaponResult::Success);
    TestEqual(TEXT("Confirmed armor applied"), Armor->ArmorID, FName(TEXT("Light")));
    TestFalse(TEXT("Interface rejects invalid armor before changing weapon"),
        ICombatEquipmentInterface::Execute_InitializeCombatEquipment(Pawn, TEXT("WoodHammer"), TEXT("Missing")));
    TestEqual(TEXT("Interface rejection preserves equipped armor"), Armor->ArmorID, FName(TEXT("Light")));
    PC->Destroy(); Replacement->Destroy();
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
