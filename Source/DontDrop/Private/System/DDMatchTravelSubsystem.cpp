#include "System/DDMatchTravelSubsystem.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "GameFramework/PlayerState.h"

FString UDDMatchTravelSubsystem::GetParticipantKey(const APlayerState* Player)
{
	if (!IsValid(Player)) return FString();
	if (Player->GetUniqueId().IsValid()) return TEXT("net:") + Player->GetUniqueId().ToString();
	// Offline/LAN: names must be unique and preserved across travel.
	return Player->GetPlayerName().IsEmpty() ? FString() : TEXT("name:") + Player->GetPlayerName();
}

bool UDDMatchTravelSubsystem::PrepareMatchFromLobby(const TArray<APlayerState*>& ReadyParticipants)
{
	if (!GetWorld() || GetWorld()->GetNetMode() == NM_Client || ReadyParticipants.Num() < 2) return false;
	TArray<FString> Keys;
	for (const APlayerState* Player : ReadyParticipants)
	{
		if (!IsValid(Player) || Player->GetWorld() != GetWorld() || Player->IsOnlyASpectator()) return false;
		const FString Key = GetParticipantKey(Player);
		if (Key.IsEmpty() || Keys.Contains(Key)) return false;
		Keys.Add(Key);
	}
	RoundMaps = { TEXT("/Game/Level/L_Arena1"), TEXT("/Game/Level/L_Arena2"), TEXT("/Game/Level/L_Arena3") };
    for (const FName Map : RoundMaps)
    {
        FString Package;
        if (!FPackageName::SearchForPackageOnDisk(Map.ToString(), &Package)) { ClearPendingMatch(); return false; }
    }
    for (int32 Index = RoundMaps.Num() - 1; Index > 0; --Index)
        RoundMaps.Swap(Index, FMath::RandRange(0, Index));
    RoundIndex = 0; Standings.Reset(); LastScoredRound = INDEX_NONE;
    ExpectedParticipants = MoveTemp(Keys);
    MatchId = FGuid::NewGuid();
	return true;
}

void UDDMatchTravelSubsystem::ClearPendingMatch()
{
	if (GetWorld() && GetWorld()->GetNetMode() != NM_Client) { ExpectedParticipants.Reset(); RoundMaps.Reset(); RoundIndex = 0; Standings.Reset(); LastScoredRound = INDEX_NONE; MatchId.Invalidate(); }
}

void UDDMatchTravelSubsystem::RecordRound(const FMatchResult& Result)
{
    if (!GetWorld() || GetWorld()->GetNetMode() == NM_Client || LastScoredRound == RoundIndex) return;
    LastScoredRound = RoundIndex;
    for (const FPlayerMatchResult& Player : Result.Players)
    {
        FPlayerMatchResult* Total = Standings.FindByPredicate([&](const FPlayerMatchResult& Entry) { return Entry.ParticipantKey == Player.ParticipantKey; });
        if (!Total)
        {
            FPlayerMatchResult Entry;
            Entry.ParticipantKey = Player.ParticipantKey;
            Total = &Standings.Add_GetRef(Entry);
        }
        Total->PlayerId = Player.PlayerId;
        Total->PlayerName = Player.PlayerName;
        Total->TotalScore += Player.Points;
        Total->Kills += Player.Kills;
    }
    Standings.Sort([](const FPlayerMatchResult& A, const FPlayerMatchResult& B) {
        return A.TotalScore == B.TotalScore ? A.Kills > B.Kills : A.TotalScore > B.TotalScore;
    });
    for (int32 Index = 0; Index < Standings.Num(); ++Index)
        Standings[Index].Rank = Index > 0 && Standings[Index].TotalScore == Standings[Index-1].TotalScore && Standings[Index].Kills == Standings[Index-1].Kills ? Standings[Index-1].Rank : Index + 1;
}
