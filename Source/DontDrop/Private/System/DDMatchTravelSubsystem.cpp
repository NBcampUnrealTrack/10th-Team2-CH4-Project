#include "System/DDMatchTravelSubsystem.h"
#include "Engine/World.h"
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
	ExpectedParticipants = MoveTemp(Keys);
	return true;
}

void UDDMatchTravelSubsystem::ClearPendingMatch()
{
	if (GetWorld() && GetWorld()->GetNetMode() != NM_Client) ExpectedParticipants.Reset();
}
