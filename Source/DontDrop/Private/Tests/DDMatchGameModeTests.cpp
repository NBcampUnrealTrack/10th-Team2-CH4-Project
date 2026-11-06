#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "System/DDGameState.h"
#include "System/DDMatchGameMode.h"
#include "TimerManager.h"

struct FDDMatchTestAccess
{
	static void SetState(ADDMatchGameMode* Mode, ADDGameState* State) { Mode->GameState = State; }
	static void Flush(ADDMatchGameMode* Mode) { Mode->ProcessPendingEliminations(); }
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDPIEStartTest, "DontDrop.Match.PIEAutoStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDPIEStartTest::RunTest(const FString& Parameters)
{
	{
		FMatchWorld Match(1);
		FDDMatchTestAccess::SetupAutoStart(Match.Mode, 1);
		TestFalse(TEXT("Normal game has no auto-start timer"), FDDMatchTestAccess::HasAutoStartTimer(Match.Mode));
		FDDMatchTestAccess::TryAutoStart(Match.Mode);
		TestFalse(TEXT("Normal game cannot auto-start"), Match.Mode->IsRoundInProgress());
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
