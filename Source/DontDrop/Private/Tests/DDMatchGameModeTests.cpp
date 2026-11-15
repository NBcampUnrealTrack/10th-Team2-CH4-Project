#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "System/DDGameState.h"
#include "System/DDMatchGameMode.h"
#include "System/DDMatchTravelSubsystem.h"
#include "TimerManager.h"
#include "Character/DontDropPlayerController.h"
#include "System/DDLobbyGameMode.h"
#include "Camera/CameraActor.h"
#include "GameFramework/PlayerStart.h"
#include "UObject/UnrealType.h"

struct FDDMatchTestAccess
{
	static void PollController(ADontDropPlayerController* PC) { PC->PollArenaState(); }
	static float ReturnDelay(ADDMatchGameMode* Mode) { return Mode->GetWorldTimerManager().GetTimerRemaining(Mode->ReturnLobbyTimer); }
	static void SetState(ADDMatchGameMode* Mode, ADDGameState* State) { Mode->GameState = State; }
	static void Flush(ADDMatchGameMode* Mode) { Mode->ProcessPendingEliminations(); }
	static void ClearReady(ADDMatchGameMode* Mode) { Mode->ReadyPawns.Reset(); }
	static void SetRoster(ADDMatchGameMode* Mode, const TArray<FString>& Keys) { Mode->ExpectedParticipantKeys = Keys; }
	static void SetupAutoStart(ADDMatchGameMode* Mode, int32 Count)
	{
		Mode->PIETestPlayerCount = Count;
		Mode->SetupPIEAutoStart();
	}
	static void TryAutoStart(ADDMatchGameMode* Mode) { Mode->TryPIEAutoStart(); }
	static bool HasAutoStartTimer(ADDMatchGameMode* Mode)
	{
		return Mode->GetWorldTimerManager().TimerExists(Mode->PIEStartTimer);
	}
};

namespace
{
	struct FMatchWorld
	{
		UWorld* World;
		ADDMatchGameMode* Mode;
		ADDGameState* State;
		TArray<APlayerController*> Controllers;

		FMatchWorld(int32 PlayerCount)
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			Mode = World->SpawnActor<ADDMatchGameMode>();
			State = World->SpawnActor<ADDGameState>();
			World->SetGameState(State);
			FDDMatchTestAccess::SetState(Mode, State);
			for (int32 Index = 0; Index < PlayerCount; ++Index)
			{
				APlayerController* PC = World->SpawnActor<APlayerController>();
				if (!PC->PlayerState) PC->PlayerState = World->SpawnActor<APlayerState>();
				PC->PlayerState->SetPlayerId(Index + 10);
				PC->PlayerState->SetPlayerName(FString::Printf(TEXT("Player%d"), Index));
				PC->PlayerState->SetIsSpectator(false);
				PC->PlayerState->SetIsOnlyASpectator(false);
				PC->Possess(World->SpawnActor<APawn>());
				Controllers.Add(PC);
				Mode->ReportPlayerReady(PC, PC->GetPawn());
			}
		}

		~FMatchWorld()
		{
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}
		APlayerState* Player(int32 Index) const { return Controllers[Index]->PlayerState; }
		bool Fall(int32 Index) { return Mode->RequestElimination(Player(Index), EEliminationReason::Fall, Mode->GetRoundId()); }
		void Flush() { FDDMatchTestAccess::Flush(Mode); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDSoloMatchTest, "DontDrop.Match.SoloLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDInitialCameraTest, "DontDrop.Match.InitialPawnCamera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDLobbyResetTest, "DontDrop.Match.LobbySpectatorReset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDDLobbyResetTest::RunTest(const FString& Parameters)
{
	FMatchWorld Match(0);
	UClass* PCClass = LoadClass<ADontDropPlayerController>(nullptr,
		TEXT("/Game/Characters/Blueprint/BP_DontDropPlayerController.BP_DontDropPlayerController_C"));
	if (!TestNotNull(TEXT("Project controller class exists"), PCClass)) return false;
	ADDLobbyGameMode* Lobby = Match.World->SpawnActor<ADDLobbyGameMode>();
	Lobby->PlayerControllerClass = PCClass;
	Lobby->ReplaySpectatorPlayerControllerClass = APlayerController::StaticClass();
	TestNotNull(TEXT("Lobby has a character class configured"), Lobby->GetDefaultPawnClassForController(nullptr));
	// Use a plain pawn in this rules test, independent of equipment/animation assets.
	FindFProperty<FClassProperty>(ADDLobbyGameMode::StaticClass(), TEXT("LobbyCharacterClass"))->SetObjectPropertyValue_InContainer(Lobby, APawn::StaticClass());
	Match.World->SpawnActor<APlayerStart>();
	ACameraActor* Camera = Match.World->SpawnActor<ACameraActor>();
	Camera->Tags.Add(TEXT("LobbyCamera"));
	for (int32 Index = 0; Index < 2; ++Index)
	{
		ADontDropPlayerController* PC = Match.World->SpawnActor<ADontDropPlayerController>(PCClass);
		if (!PC->PlayerState) PC->PlayerState = Match.World->SpawnActor<APlayerState>();
		PC->PlayerState->SetPlayerId(10 + Index);
		PC->PlayerState->SetPlayerName(FString::Printf(TEXT("Returning%d"), Index));
		PC->StartSpectatingOnly();
		PC->bAutoManageActiveCameraTarget = false;
		TestTrue(TEXT("Fixture starts as eliminated spectator"), PC->PlayerState->IsOnlyASpectator());
		TestEqual(TEXT("Eliminated player gets the configured lobby controller before flags reset"),
			Lobby->GetPlayerControllerClassToSpawnForSeamlessTravel(PC).Get(), PCClass);
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreMoveInput(true);
		Lobby->HandleStartingNewPlayer_Implementation(PC);
		TestFalse(TEXT("Returning player is eligible for lobby roster"), PC->PlayerState->IsOnlyASpectator());
		TestFalse(TEXT("Spectator flag cleared"), PC->PlayerState->IsSpectator());
		TestEqual(TEXT("Survivors and returning spectators use the same lobby controller class"),
			Lobby->GetPlayerControllerClassToSpawnForSeamlessTravel(PC).Get(), PCClass);
		TestTrue(TEXT("Free spectator state ended"), PC->IsInState(NAME_Playing));
		TestNull(TEXT("No free-flying spectator pawn remains"), PC->GetSpectatorPawn());
		TestNotNull(TEXT("Lobby spawns a controlled pawn"), static_cast<APawn*>(PC->GetPawn()));
		TestEqual(TEXT("Lobby follows own pawn rather than fixed camera"), PC->GetViewTarget(), static_cast<AActor*>(PC->GetPawn()));
		TestFalse(TEXT("Lobby clears stacked movement locks"), PC->IsMoveInputIgnored());
		FDDMatchTestAccess::PollController(PC);
		TestFalse(TEXT("Arena polling cannot re-lock lobby input"), PC->IsMoveInputIgnored());
		APawn* OldLobbyPawn = PC->GetPawn();
		PC->UnPossess();
		PC->ClientEnterLobby();
		PC->SetIgnoreMoveInput(true);
		APawn* LatePawn = Match.World->SpawnActor<APawn>();
		PC->Possess(LatePawn);
		PC->AcknowledgePossession(LatePawn);
		TestFalse(TEXT("Late pawn acknowledgement restores movement"), PC->IsMoveInputIgnored());
		TestEqual(TEXT("Late pawn becomes view target"), PC->GetViewTarget(), static_cast<AActor*>(LatePawn));
		OldLobbyPawn->Destroy();
		Match.Mode->ReportPlayerReady(PC, PC->GetPawn());
	}
	TestTrue(TEXT("Previously eliminated players can start the next match"), Match.Mode->RequestStartRound());
	return true;
}

bool FDDInitialCameraTest::RunTest(const FString& Parameters)
{
	FMatchWorld Match(0);
	UClass* ControllerClass = LoadClass<ADontDropPlayerController>(nullptr,
		TEXT("/Game/Characters/Blueprint/BP_DontDropPlayerController.BP_DontDropPlayerController_C"));
	if (!TestNotNull(TEXT("Project player controller BP exists"), ControllerClass)) return false;
	ADontDropPlayerController* PC = Match.World->SpawnActor<ADontDropPlayerController>(ControllerClass);
	if (!TestNotNull(TEXT("Controller spawned"), PC)) return false;
	PC->ChangeState(NAME_Playing);
	PC->ChangeState(NAME_Spectating);
	TestTrue(TEXT("Initial spectating state preserves automatic pawn camera"), PC->bAutoManageActiveCameraTarget);
	APawn* Pawn = Match.World->SpawnActor<APawn>();
	PC->Possess(Pawn);
	TestTrue(TEXT("Possession selects own pawn as camera target"), PC->GetViewTarget() == Pawn);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDPIEStartTest, "DontDrop.Match.PIEAutoStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDReadySpectatorTest, "DontDrop.Match.ReadinessAndSpectating",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDReadySpectatorTest::RunTest(const FString& Parameters)
{
	FMatchWorld Match(3);
	FDDMatchTestAccess::SetRoster(Match.Mode, {
		UDDMatchTravelSubsystem::GetParticipantKey(Match.Player(0)),
		UDDMatchTravelSubsystem::GetParticipantKey(Match.Player(1)), TEXT("name:MissingPlayer") });
	TestFalse(TEXT("Unrelated third player cannot replace missing expected player"), Match.Mode->RequestStartRound());
	FDDMatchTestAccess::SetRoster(Match.Mode, {
		UDDMatchTravelSubsystem::GetParticipantKey(Match.Player(0)),
		UDDMatchTravelSubsystem::GetParticipantKey(Match.Player(1)),
		UDDMatchTravelSubsystem::GetParticipantKey(Match.Player(2)) });
	FDDMatchTestAccess::ClearReady(Match.Mode);
	TestFalse(TEXT("Spawned pawns alone are not ready"), Match.Mode->RequestStartRound());
	Match.Mode->ReportPlayerReady(Match.Controllers[0], Match.Controllers[1]->GetPawn());
	TestFalse(TEXT("Cannot acknowledge another player's pawn"), Match.Mode->RequestStartRound());
	for (int32 Index = 0; Index < 2; ++Index) Match.Mode->ReportPlayerReady(Match.Controllers[Index], Match.Controllers[Index]->GetPawn());
	TestFalse(TEXT("Wait for final client acknowledgement"), Match.Mode->RequestStartRound());
	Match.Mode->ReportPlayerReady(Match.Controllers[2], Match.Controllers[2]->GetPawn());
	TestTrue(TEXT("All expected ready participants can start"), Match.Mode->RequestStartRound());
	TWeakObjectPtr<APawn> EliminatedPawn = Match.Controllers[0]->GetPawn();
	Match.Fall(0);
	Match.Flush();
	TestFalse(TEXT("Eliminated pawn removed"), EliminatedPawn.IsValid());
	TestTrue(TEXT("Eliminated player enters spectating"), Match.Player(0)->IsOnlyASpectator());
	TestTrue(TEXT("Spectator follows a survivor"), Match.Controllers[0]->GetViewTarget() == Match.Controllers[1]->GetPawn()
		|| Match.Controllers[0]->GetViewTarget() == Match.Controllers[2]->GetPawn());
	AActor* FirstTarget = Match.Controllers[0]->GetViewTarget();
	Match.Mode->UpdateSpectatorView(Match.Controllers[0], true);
	TestTrue(TEXT("Spectator can cycle target"), Match.Controllers[0]->GetViewTarget() != FirstTarget);
	Match.Mode->RestartPlayer(Match.Controllers[0]);
	TestNull(TEXT("Eliminated player cannot respawn mid-round"), Match.Controllers[0]->GetPawn());
	TestTrue(TEXT("Live elimination is published before final result"), Match.State->GetMatchData().Players[0].bEliminated);
	Match.Fall(1);
	Match.Flush();
	TestEqual(TEXT("Third player wins"), Match.State->GetMatchData().Result.WinnerPlayerId, 12);
	TestEqual(TEXT("Spectator retargets when watched player is eliminated"), Match.Controllers[0]->GetViewTarget(), static_cast<AActor*>(Match.Controllers[2]->GetPawn()));
	return true;
}

bool FDDPIEStartTest::RunTest(const FString& Parameters)
{
	{
		FMatchWorld Match(2);
		FDDMatchTestAccess::SetupAutoStart(Match.Mode, 3);
		FDDMatchTestAccess::ClearReady(Match.Mode);
		FDDMatchTestAccess::TryAutoStart(Match.Mode);
		TestFalse(TEXT("Rosterless normal game still waits for readiness"), Match.Mode->IsRoundInProgress());
		for (APlayerController* PC : Match.Controllers) Match.Mode->ReportPlayerReady(PC, PC->GetPawn());
		FDDMatchTestAccess::TryAutoStart(Match.Mode);
		TestTrue(TEXT("Normal game starts with two ready players and no roster"), Match.Mode->IsRoundInProgress());
		TestFalse(TEXT("Normal game clears start timer after starting"), FDDMatchTestAccess::HasAutoStartTimer(Match.Mode));
	}
	{
		FMatchWorld Match(1);
		FDDMatchTestAccess::SetupAutoStart(Match.Mode, 1);
		TestTrue(TEXT("Temporary rosterless auto-start schedules a timer in normal games"), FDDMatchTestAccess::HasAutoStartTimer(Match.Mode));
		FDDMatchTestAccess::TryAutoStart(Match.Mode);
		TestFalse(TEXT("Normal game waits for minimum population"), Match.Mode->IsRoundInProgress());
		TestFalse(TEXT("Normal game still needs two players"), Match.Mode->RequestStartRound());
		Match.World->WorldType = EWorldType::PIE;
		FDDMatchTestAccess::SetupAutoStart(Match.Mode, 1);
		TestTrue(TEXT("PIE schedules a readiness timer"), FDDMatchTestAccess::HasAutoStartTimer(Match.Mode));
		APawn* Pawn = Match.Controllers[0]->GetPawn();
		Match.Controllers[0]->UnPossess();
		FDDMatchTestAccess::TryAutoStart(Match.Mode);
		TestFalse(TEXT("PIE waits for pawn spawn"), Match.Mode->IsRoundInProgress());
		Match.Controllers[0]->Possess(Pawn);
		FDDMatchTestAccess::TryAutoStart(Match.Mode);
		TestTrue(TEXT("Readiness callback starts solo PIE"), Match.Mode->IsRoundInProgress());
		TestFalse(TEXT("Start cancels readiness timer"), FDDMatchTestAccess::HasAutoStartTimer(Match.Mode));
		TestEqual(TEXT("Solo test is not immediately finished"), Match.State->GetMatchData().Phase, EMatchPhase::Playing);
		Match.World->WorldType = EWorldType::Game;
	}
	{
		FMatchWorld Match(2);
		Match.World->WorldType = EWorldType::PIE;
		FDDMatchTestAccess::SetupAutoStart(Match.Mode, 3);
		FDDMatchTestAccess::TryAutoStart(Match.Mode);
		TestFalse(TEXT("Waits for configured participant count"), Match.Mode->IsRoundInProgress());
		FDDMatchTestAccess::SetupAutoStart(Match.Mode, 2);
		FDDMatchTestAccess::TryAutoStart(Match.Mode);
		TestTrue(TEXT("Starts when two players are ready"), Match.Mode->IsRoundInProgress());
		TestFalse(TEXT("No repeated start timer"), FDDMatchTestAccess::HasAutoStartTimer(Match.Mode));
		Match.World->WorldType = EWorldType::Game;
	}
	return true;
}

bool FDDSoloMatchTest::RunTest(const FString& Parameters)
{
	{
		FMatchWorld Match(1);
		TestFalse(TEXT("One player cannot start"), Match.Mode->RequestStartRound());
	}
	{
		FMatchWorld Match(4);
		int32 Notifications = 0;
		Match.State->OnMatchStateChanged.AddLambda([&Notifications](const FMatchStateData&) { ++Notifications; });
		TestTrue(TEXT("Ready participants can start on a static arena"), Match.Mode->RequestStartRound());
		TestEqual(TEXT("Start publishes population"), Match.State->GetMatchData().AlivePlayerCount, 4);
		TestFalse(TEXT("Cannot start twice"), Match.Mode->RequestStartRound());
		APlayerController* LatePlayer = Match.World->SpawnActor<APlayerController>();
		LatePlayer->PlayerState = Match.World->SpawnActor<APlayerState>();
		Match.Mode->HandleStartingNewPlayer_Implementation(LatePlayer);
		TestTrue(TEXT("Late arrivals spectate"), LatePlayer->PlayerState->IsOnlyASpectator());
		TestFalse(TEXT("Reject stale round"), Match.Mode->RequestElimination(Match.Player(0), EEliminationReason::Fall, 0));
		APlayerState* Outsider = Match.World->SpawnActor<APlayerState>();
		TestFalse(TEXT("Reject nonparticipant"), Match.Mode->RequestElimination(Outsider, EEliminationReason::Fall, Match.Mode->GetRoundId()));
		TestTrue(TEXT("First fall accepted"), Match.Fall(0));
		TestFalse(TEXT("Duplicate rejected"), Match.Fall(0));
		TestTrue(TEXT("Second simultaneous fall accepted"), Match.Fall(1));
		TestEqual(TEXT("Requests are deferred"), Match.State->GetMatchData().AlivePlayerCount, 4);
		Match.Flush();
		TestEqual(TEXT("Two survive batch"), Match.State->GetMatchData().AlivePlayerCount, 2);
		TestTrue(TEXT("Game continues"), Match.Mode->IsRoundInProgress());
		TestFalse(TEXT("Eliminated player cannot be eliminated twice"), Match.Fall(0));
		TestTrue(TEXT("Next fall accepted"), Match.Fall(2));
		Match.Flush();
		const FMatchStateData Data = Match.State->GetMatchData();
		TestTrue(TEXT("Result is final"), Data.Result.bIsFinal);
		TestTrue(TEXT("Result starts a ten-second lobby return timer"), FMath::IsNearlyEqual(FDDMatchTestAccess::ReturnDelay(Match.Mode), 10.f, .01f));
		TestTrue(TEXT("Clients receive lobby return deadline"), FMath::IsNearlyEqual(Data.PhaseEndServerTime - Match.State->GetServerWorldTimeSeconds(), 10.f, .01f));
		TestEqual(TEXT("Last survivor wins"), Data.Result.WinnerPlayerId, 13);
		TestEqual(TEXT("All participant results retained"), Data.Result.Players.Num(), 4);
		if (Data.Result.Players.Num() == 4)
		{
			TestEqual(TEXT("Winner rank"), Data.Result.Players[0].Rank, 1);
			TestEqual(TEXT("Runner up rank"), Data.Result.Players[1].Rank, 2);
			TestEqual(TEXT("Shared third A"), Data.Result.Players[2].Rank, 3);
			TestEqual(TEXT("Shared third B"), Data.Result.Players[3].Rank, 3);
		}
		TestFalse(TEXT("Finished result cannot change"), Match.Fall(3));
		TestTrue(TEXT("Listen server receives local notifications"), Notifications >= 3);
		Match.State->OnMatchStateChanged.Clear();
	}
	{
		FMatchWorld Match(2);
		TestTrue(TEXT("Draw round starts"), Match.Mode->RequestStartRound());
		Match.Fall(0);
		Match.Fall(1);
		Match.Flush();
		const FMatchStateData Data = Match.State->GetMatchData();
		TestTrue(TEXT("Simultaneous final falls draw"), Data.Result.bDraw && Data.Result.bIsFinal);
		TestEqual(TEXT("Draw has no winner"), Data.Result.WinnerPlayerId, INDEX_NONE);
		TestEqual(TEXT("Draw has no survivors"), Data.AlivePlayerCount, 0);
	}
	{
		FMatchWorld Match(2);
		Match.Mode->RequestStartRound();
		Match.Fall(0);
		Match.Mode->Logout(Match.Controllers[0]);
		// Result snapshots must remain valid after the disconnected PlayerState is destroyed.
		APlayerState* DisconnectedPlayer = Match.Player(0);
		TestTrue(TEXT("Disconnected PlayerState destroyed"), DisconnectedPlayer->Destroy());
		TestFalse(TEXT("Destroyed PlayerState is invalid"), IsValid(DisconnectedPlayer));
		Match.Flush();
		const FMatchResult Result = Match.State->GetMatchData().Result;
		TestEqual(TEXT("Disconnect leaves other player winning"), Result.WinnerPlayerId, 11);
		if (TestEqual(TEXT("Disconnected participant retained"), Result.Players.Num(), 2))
		{
			TestTrue(TEXT("Disconnect after queued fall is preserved"), Result.Players[1].bDisconnected);
			TestEqual(TEXT("Disconnected name preserved"), Result.Players[1].PlayerName, FString(TEXT("Player0")));
		}
	}
	return true;
}

#endif
