#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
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
	static FString GetParticipantKey(const APlayerState* Player);
private:
	UPROPERTY(Transient)
	TArray<FString> ExpectedParticipants;
};
