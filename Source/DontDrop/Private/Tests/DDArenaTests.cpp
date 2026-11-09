#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Map/DDArenaManager.h"
#include "Map/DDArenaZone.h"
#include "System/DDGameState.h"
#include "System/DDMatchGameMode.h"
#include "TimerManager.h"

struct FDDArenaTestAccess
{
	static void SetRing(ADDArenaZone* Zone, int32 Index) { Zone->RingIndex = Index; }
	static void KeepCenter(ADDArenaManager* Manager) { Manager->bKeepInnermostRing = true; }
	static void Advance(ADDArenaManager* Manager, float Time) { Manager->AdvanceShrinkAt(Time); }
	static bool HasTimer(ADDArenaManager* Manager) { return Manager->GetWorldTimerManager().TimerExists(Manager->StageTimer); }
	static UStaticMeshComponent* Mesh(ADDArenaZone* Zone) { return Zone->PlatformMesh; }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDArenaShrinkTest, "DontDrop.Arena.TimedShrink",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDArenaShrinkTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
	Context.OwningGameInstance = Instance;
	World->SetGameInstance(Instance);
	FURL URL;
	URL.AddOption(TEXT("game=/Script/DontDrop.DDMatchGameMode"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	ADDMatchGameMode* Mode = World->GetAuthGameMode<ADDMatchGameMode>();
	ADDGameState* State = World->GetGameState<ADDGameState>();
	if (!TestNotNull(TEXT("Actual authoritative GameMode"), Mode) || !TestNotNull(TEXT("GameState created"), State))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	TArray<APlayerController*> Players;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		APlayerController* PC = World->SpawnActor<APlayerController>();
		if (!PC->PlayerState) PC->PlayerState = World->SpawnActor<APlayerState>();
		PC->PlayerState->SetPlayerId(Index);
		PC->Possess(World->SpawnActor<APawn>());
		Players.Add(PC);
		Mode->ReportPlayerReady(PC, PC->GetPawn());
	}
	ADDArenaZone* OuterA = World->SpawnActor<ADDArenaZone>();
	ADDArenaZone* OuterB = World->SpawnActor<ADDArenaZone>();
	ADDArenaZone* Inner = World->SpawnActor<ADDArenaZone>();
	ADDArenaZone* Center = World->SpawnActor<ADDArenaZone>();
	FDDArenaTestAccess::SetRing(Inner, 1);
	FDDArenaTestAccess::SetRing(Center, 2);
	ADDArenaManager* Manager = World->SpawnActor<ADDArenaManager>();
	FDDArenaTestAccess::KeepCenter(Manager);
	TestTrue(TEXT("Discover and initialize manager on round start"), Mode->RequestStartRound());
	const float FirstCollapse = State->GetShrinkData().CollapseServerTime;
	TestTrue(TEXT("Shrink starts waiting"), State->GetShrinkData().Phase == EShrinkPhase::Waiting);
	TestEqual(TEXT("First ring"), State->GetShrinkData().TargetRingIndex, 0);
	TestTrue(TEXT("Server stage timer scheduled"), FDDArenaTestAccess::HasTimer(Manager));
	Manager->StartShrink(500.0f);
	TestEqual(TEXT("Duplicate start does not shift deadline"), State->GetShrinkData().CollapseServerTime, FirstCollapse);

	FDDArenaTestAccess::Advance(Manager, FirstCollapse - 3.0f);
	TestTrue(TEXT("First ring warns"), OuterA->GetZoneData().State == EZoneState::Warning);
	TestTrue(TEXT("Same index warns together"), OuterB->GetZoneData().State == EZoneState::Warning);
	TestTrue(TEXT("Warning remains solid"), FDDArenaTestAccess::Mesh(OuterA)->GetCollisionEnabled() != ECollisionEnabled::NoCollision);
	FDDArenaTestAccess::Advance(Manager, FirstCollapse);
	TestTrue(TEXT("Outer ring collapses together"), OuterA->GetZoneData().State == EZoneState::Collapsed && OuterB->GetZoneData().State == EZoneState::Collapsed);
	TestFalse(TEXT("Collapsed mesh is invisible"), FDDArenaTestAccess::Mesh(OuterA)->IsVisible());
	TestTrue(TEXT("Collapsed mesh has no collision"), FDDArenaTestAccess::Mesh(OuterA)->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestTrue(TEXT("Inner still active"), Inner->GetZoneData().State == EZoneState::Active);
	TestEqual(TEXT("Next deadline uses fixed schedule"), State->GetShrinkData().CollapseServerTime, FirstCollapse + 13.0f);

	// A late callback catches up without changing the schedule, while preserving center.
	FDDArenaTestAccess::Advance(Manager, FirstCollapse + 100.0f);
	TestTrue(TEXT("Inner collapses after late frame"), Inner->GetZoneData().State == EZoneState::Collapsed);
	TestTrue(TEXT("Center remains active"), Center->GetZoneData().State == EZoneState::Active);
	TestTrue(TEXT("Schedule finished"), State->GetShrinkData().Phase == EShrinkPhase::Finished);
	TestFalse(TEXT("No timer after completion"), FDDArenaTestAccess::HasTimer(Manager));
	TestTrue(TEXT("Arena can reset"), Manager->ResetArena());
	TestTrue(TEXT("Reset restores platform visibility"), FDDArenaTestAccess::Mesh(OuterA)->IsVisible());
	TestTrue(TEXT("Reset restores collision"), FDDArenaTestAccess::Mesh(OuterA)->GetCollisionEnabled() != ECollisionEnabled::NoCollision);

	Manager->StartShrink(State->GetServerWorldTimeSeconds());
	FDDArenaTestAccess::Advance(Manager, State->GetShrinkData().CollapseServerTime - 3.0f);
	Manager->StopShrink();
	TestTrue(TEXT("Stop clears warning"), OuterA->GetZoneData().State == EZoneState::Active);
	FDDArenaTestAccess::Advance(Manager, FirstCollapse + 1000.0f);
	TestTrue(TEXT("Stopped callback cannot collapse"), OuterA->GetZoneData().State == EZoneState::Active);
	TestEqual(TEXT("Stop clears UI deadline"), State->GetShrinkData().CollapseServerTime, -1.0f);

	Manager->StartShrink(State->GetServerWorldTimeSeconds());
	Mode->RequestElimination(Players[0]->PlayerState, EEliminationReason::Fall, Mode->GetRoundId());
	World->GetTimerManager().Tick(0.1f);
	TestTrue(TEXT("Match finishes"), State->GetMatchData().Result.bIsFinal);
	TestFalse(TEXT("Match finish cancels arena timer"), FDDArenaTestAccess::HasTimer(Manager));
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
