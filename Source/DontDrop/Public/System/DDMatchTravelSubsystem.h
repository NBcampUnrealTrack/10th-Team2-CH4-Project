#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Types/DDMatchTypes.h"
#include "DDMatchTravelSubsystem.generated.h"

class APlayerState;

// Server-local handoff: GameInstance survives travel; never stores world actor pointers.
UCLASS()
class DONTDROP_API UDDMatchTravelSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	// Lobby calls this after every selected player is ready, BEFORE ServerTravel.
	UFUNCTION(BlueprintCallable, Category = "Match|Lobby")
	bool PrepareMatchFromLobby(const TArray<APlayerState*>& ReadyParticipants);
	UFUNCTION(BlueprintCallable, Category = "Match|Lobby")
	void ClearPendingMatch();
	const TArray<FString>& GetExpectedParticipants() const { return ExpectedParticipants; }
	const FGuid& GetMatchId() const { return MatchId; }
	static FString GetParticipantKey(const APlayerState* Player);
    void RetainConnectedParticipants(const TArray<FString>& Connected) { ExpectedParticipants.RemoveAll([&](const FString& Key) { return !Connected.Contains(Key); }); }
    void FinalizeSeries() { for (FPlayerMatchResult& Player : Standings) Player.FinalRank = Player.Rank; }
    void RecordRound(const FMatchResult& Result);
    const TArray<FPlayerMatchResult>& GetStandings() const { return Standings; }
    const TArray<FName>& GetRoundMaps() const { return RoundMaps; }
    int32 GetRoundIndex() const { return RoundIndex; }
    void SetRoundIndex(int32 Index) { RoundIndex = Index; }
private:
    FGuid MatchId;
    TArray<FPlayerMatchResult> Standings;
    int32 LastScoredRound = INDEX_NONE;
    TArray<FName> RoundMaps;
    int32 RoundIndex = 0;
	UPROPERTY(Transient)
	TArray<FString> ExpectedParticipants;
};
