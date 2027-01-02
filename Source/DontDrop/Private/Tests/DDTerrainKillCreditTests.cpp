#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Character/DontDropCharacter.h"
#include "Combat/CombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Map/DDArenaZone.h"
#include "Map/DDFallDetector.h"
#include "System/DDGameState.h"
#include "System/DDMatchGameMode.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDTerrainKillCreditTest, "DontDrop.Combat.TerrainKillCredit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDTerrainKillCreditTest::RunTest(const FString& Parameters)
{
    UClass* CharacterClass = LoadClass<ADontDropCharacter>(nullptr,
        TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter.BP_DontDropCharacter_C"));
    UClass* ModeClass = LoadClass<ADDMatchGameMode>(nullptr,
        TEXT("/Game/Blueprint/System/BP_DDMatchGameMode.BP_DDMatchGameMode_C"));
    if (!TestNotNull(TEXT("Playable character Blueprint"), CharacterClass)
        || !TestNotNull(TEXT("Match game mode Blueprint"), ModeClass)) { return false; }

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
    Context.OwningGameInstance = Instance;
    World->SetGameInstance(Instance);
    Instance->Init();
    ON_SCOPE_EXIT
    {
        Instance->Shutdown();
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    World->GetWorldSettings()->DefaultGameMode = ModeClass;
    World->SetGameMode(FURL());
    World->InitializeActorsForPlay(FURL());
    ADDMatchGameMode* Mode = World->GetAuthGameMode<ADDMatchGameMode>();
    ADDGameState* State = World->GetGameState<ADDGameState>();
    if (!TestNotNull(TEXT("Match game mode"), Mode) || !TestNotNull(TEXT("Match game state"), State)) { return false; }

    // Start straight away on the tiles below instead of waiting for a built arena and its intro.
    for (const TCHAR* Name : { TEXT("bPlayIntro"), TEXT("bRequireReadyArena") })
    {
        const FBoolProperty* Property = FindFProperty<FBoolProperty>(ModeClass, Name);
        if (!TestNotNull(Name, Property)) { return false; }
        Property->SetPropertyValue_InContainer(Mode, false);
    }
    const FFloatProperty* WindowProperty = FindFProperty<FFloatProperty>(ModeClass, TEXT("KillCreditWindowSeconds"));
    if (!TestNotNull(TEXT("Kill credit window"), WindowProperty)) { return false; }
    const double Window = WindowProperty->GetPropertyValue_InContainer(Mode);
    World->BeginPlay();

    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    // 200 cm square tiles with their top face at Z = 0.
    auto AddTile = [&](double X, double Y)
    {
        ADDArenaZone* Tile = World->SpawnActor<ADDArenaZone>(FVector(X, Y, -25.), FRotator::ZeroRotator, Spawn);
        Tile->SetActorScale3D(FVector(2., 2., .5));
        return Tile;
    };
    AddTile(0., 0.);
    ADDArenaZone* Near = AddTile(200., 0.);
    ADDArenaZone* Far = AddTile(400., 0.);
    ADDArenaZone* Side = AddTile(200., 200.);
    AddTile(0., -700.);
    World->SpawnActor<ADDFallDetector>();

    const double Standing = CharacterClass->GetDefaultObject<ADontDropCharacter>()
        ->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.;
    struct FPlayer
    {
        APlayerController* Controller;
        ADontDropCharacter* Pawn;
        UCombatComponent* Combat;
        APlayerState* State;
    };
    int32 NextId = 100;
    auto AddPlayer = [&](double X, double Y, double Lift = 0.)
    {
        FPlayer Player;
        Player.Pawn = World->SpawnActor<ADontDropCharacter>(CharacterClass, FVector(X, Y, Standing + Lift), FRotator::ZeroRotator, Spawn);
        Player.Controller = World->SpawnActor<APlayerController>();
        Player.Controller->Possess(Player.Pawn);
        Player.State = Player.Controller->PlayerState;
        Player.State->SetPlayerId(NextId);
        Player.State->SetPlayerName(FString::Printf(TEXT("Player%d"), NextId++));
        Player.Combat = Player.Pawn->FindComponentByClass<UCombatComponent>();
        return Player;
    };
    const FPlayer Hammer = AddPlayer(0., 0.);
    const FPlayer Spare = AddPlayer(0., -700.);          // Keeps the round going after the others are out.
    const FPlayer OnFarTile = AddPlayer(400., 0.);
    const FPlayer Jumper = AddPlayer(150., -50., 120.);
    const FPlayer Beside = AddPlayer(200., 130.);        // Leans over the broken tile from an intact one.
    const FPlayer TerrainInTime = AddPlayer(150., 50.);
    const FPlayer TerrainTooLate = AddPlayer(250., 50.);
    const FPlayer MeleeInTime = AddPlayer(-50., -700.);
    const FPlayer MeleeTooLate = AddPlayer(50., -700.);
    if (!TestTrue(TEXT("Terrain hammer equips"), Hammer.Combat->InitializeWeapon(TEXT("TerrainHammer")))) { return false; }
    for (const FPlayer& Player : { Hammer, Spare, OnFarTile, Jumper, Beside, TerrainInTime, TerrainTooLate, MeleeInTime, MeleeTooLate })
    {
        Mode->ReportPlayerReady(Player.Controller, Player.Pawn);
    }
    if (!TestTrue(TEXT("Round starts"), Mode->RequestStartRound() && Mode->IsRoundInProgress())) { return false; }
    // These stay in place so the test decides exactly when they fall.
    for (const FPlayer& Player : { Jumper, TerrainInTime, TerrainTooLate, MeleeInTime, MeleeTooLate })
    {
        Player.Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
    }

    constexpr float Dt = 1.f / 60.f;
    auto Step = [&]() { ++GFrameCounter; World->Tick(LEVELTICK_All, Dt); };
    auto Now = [&]() { return State->GetServerWorldTimeSeconds(); };
    auto Result = [&](const FPlayer& Player)
    {
        const FMatchStateData Data = State->GetMatchData();
        const FPlayerMatchResult* Found = Data.Players.FindByPredicate(
            [&](const FPlayerMatchResult& Entry) { return Entry.PlayerId == Player.State->GetPlayerId(); });
        return Found ? *Found : FPlayerMatchResult();
    };
    const int32 HammerId = Hammer.State->GetPlayerId();

    for (int32 I = 0; I < 15; ++I) { Step(); }
    Hammer.Combat->RequestAttack();
    for (int32 I = 0; I < 60; ++I) { Step(); }
    if (!TestTrue(TEXT("Both tiles ahead are targeted"), Near->HasHammerWarning() && Far->HasHammerWarning())) { return false; }
    APlayerState* Attacker = nullptr;
    double HitTime = 0.;
    TestFalse(TEXT("Aiming alone gives no credit"), OnFarTile.Combat->GetLastHitInfo(Attacker, HitTime));
    Hammer.Combat->RequestStopAttack();
    for (int32 I = 0; I < 180 && Near->GetZoneData().State != EZoneState::Collapsed; ++I) { Step(); }
    if (!TestTrue(TEXT("Only the targeted tiles break"), Near->GetZoneData().State == EZoneState::Collapsed
        && Far->GetZoneData().State == EZoneState::Collapsed && Side->GetZoneData().State != EZoneState::Collapsed)) { return false; }

    // A melee hit at the same moment is the reference for the credit duration.
    const double StrikeTime = Now();
    for (const FPlayer& Player : { MeleeInTime, MeleeTooLate }) { Player.Combat->RecordLastHit(Hammer.State); }
    for (const FPlayer& Player : { OnFarTile, Jumper, TerrainInTime, TerrainTooLate })
    {
        TestTrue(FString::Printf(TEXT("%s is credited from the moment the tile breaks"), *Player.State->GetPlayerName()),
            Player.Combat->GetLastHitInfo(Attacker, HitTime) && Attacker == Hammer.State && FMath::IsNearlyEqual(HitTime, StrikeTime, double(Dt)));
    }
    TestFalse(TEXT("A player on the next tile is not credited"), Beside.Combat->GetLastHitInfo(Attacker, HitTime));
    TestFalse(TEXT("The attacker is not credited"), Hammer.Combat->GetLastHitInfo(Attacker, HitTime));

    // Real falls, reported by the arena's fall detector.
    Jumper.Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    while (Now() < StrikeTime + Window - .1 && !(Result(OnFarTile).bEliminated && Result(Jumper).bEliminated)) { Step(); }
    AddInfo(FString::Printf(TEXT("Window %.2fs, both fallen players out %.2fs after the strike"), Window, Now() - StrikeTime));
    TestTrue(TEXT("Falling from the broken tile counts as a kill"), Result(OnFarTile).bEliminated && Result(OnFarTile).KillerPlayerId == HammerId);
    TestTrue(TEXT("Jumping as the tile breaks still counts"), Result(Jumper).bEliminated && Result(Jumper).KillerPlayerId == HammerId);

    while (Now() < StrikeTime + Window - .1) { Step(); }
    for (const FPlayer& Player : { TerrainInTime, MeleeInTime, Beside })
    {
        Mode->RequestElimination(Player.State, EEliminationReason::Fall, Mode->GetRoundId());
    }
    while (Now() < StrikeTime + Window + .1) { Step(); }
    for (const FPlayer& Player : { TerrainTooLate, MeleeTooLate })
    {
        Mode->RequestElimination(Player.State, EEliminationReason::Fall, Mode->GetRoundId());
    }
    for (int32 I = 0; I < 3; ++I) { Step(); }
    for (const FPlayer& Player : { TerrainInTime, MeleeInTime, Beside, TerrainTooLate, MeleeTooLate })
    {
        TestTrue(FString::Printf(TEXT("%s is out"), *Player.State->GetPlayerName()), Result(Player).bEliminated);
    }
    TestEqual(TEXT("Melee credit just inside the window"), Result(MeleeInTime).KillerPlayerId, HammerId);
    TestEqual(TEXT("Terrain credit just inside the window"), Result(TerrainInTime).KillerPlayerId, HammerId);
    TestEqual(TEXT("Melee credit expires after the window"), Result(MeleeTooLate).KillerPlayerId, int32(INDEX_NONE));
    TestEqual(TEXT("Terrain credit expires after the window"), Result(TerrainTooLate).KillerPlayerId, int32(INDEX_NONE));
    TestEqual(TEXT("Falling from an intact tile is nobody's kill"), Result(Beside).KillerPlayerId, int32(INDEX_NONE));
    TestTrue(TEXT("Round continues for the survivors"), Mode->IsRoundInProgress() && !Result(Hammer).bEliminated && !Result(Spare).bEliminated);
    return !HasAnyErrors();
}
#endif
