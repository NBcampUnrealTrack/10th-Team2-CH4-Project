# 3-round series UI contract

The server shuffles `/Game/Level/L_Arena1`, `L_Arena2`, and `L_Arena3` when the lobby starts. Each map is played once. `GameLevelName` no longer selects the series map.

Flow: lobby -> round 1 -> round result -> round 2 -> round result -> round 3 -> round result -> final result -> lobby.

Subscribe to `ADDGameState::OnMatchStateUpdated` (Blueprint) or `OnMatchStateChanged` (C++). Immediately call `GetMatchData()` after subscribing, since replication may precede widget creation. Unsubscribe when the widget is removed. The last round result and final result use the same map and can use the same existing Result screen; react to the state update even if no new widget is created.

| Match data | UI use |
| --- | --- |
| `RoundNumber`, `TotalRounds` | Display round 1/3, 2/3, 3/3 |
| `RoundId` | Existing internal elimination validation; not the series display number |
| `Phase == Result` | Round result, including round 3 |
| `Phase == FinalResult` | Final series result |
| `Result.Players` | Round placements/points, or cumulative standings in FinalResult |
| `Standings` | Cumulative points and kills, available from the first settlement onward |
| `Result.bIsFinal` | True only in FinalResult |
| `PhaseEndServerTime` | Countdown: max(0, end time - GameState server world time) |

`FPlayerMatchResult.Points` is the per-round score. `TotalScore` is the cumulative series score (also included in each round result). `FinalRank` is INDEX_NONE until FinalResult, then contains the final placement in both Standings and Result.Players. Standings.Rank is the current cumulative placement. Kills is per-round in round results and cumulative in standings/final results. Final-result UI must use TotalScore and FinalRank. The server keys accumulation by `ParticipantKey` (online unique ID; unique player name for offline tests), not by map-local actor pointers. Do not change offline names during a series.

Default scoring is 10/6/3 points for places 1/2/3, zero for other places, and 2 points per credited kill. Configure `PlacementPoints` and `PointsPerKill` consistently on all arena GameModes. Ties in cumulative points use cumulative kills, then shared rank. Existing kill attribution rules still apply.

No result widget implementation is added. The server automatically advances after `ResultDisplayDuration` (default 10 seconds); final results use `FinalResultDisplayDuration` (default 10 seconds). Server-side integrations can call `RequestAdvanceResult()` instead. This function is authority-only, not a client RPC; do not call GameMode directly from remote-client widgets.

Eliminated participants rejoin the next round as players. Disconnected players keep their earned standings but are removed from the next map's expected roster. With fewer than two connected participants at advancement, the series proceeds to final results early.

Editor validation: start from L_MainMenu with at least two participants; finish each round; verify distinct arena maps, RoundNumber 1/2/3, eliminated-player respawn, round-3 result before final result, cumulative points, and lobby return. Each arena must use the intended DDMatchGameMode-derived Blueprint and valid arena/spawn setup.
