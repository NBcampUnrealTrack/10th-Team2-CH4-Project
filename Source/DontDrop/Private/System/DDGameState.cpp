#include "System/DDGameState.h"
#include "Net/UnrealNetwork.h"

FMatchStateData ADDGameState::GetMatchData() const
{
    return MatchData;
}

FShrinkStateData ADDGameState::GetShrinkData() const
{
    return ShrinkData;
}

void ADDGameState::SetMatchData(const FMatchStateData& InMatchData)
{
	if (!HasAuthority()) return;
	MatchData = InMatchData;
	ForceNetUpdate();
	OnRep_MatchData();
}

void ADDGameState::SetShrinkData(const FShrinkStateData& InShrinkData)
{
	if (!HasAuthority()) return;
	ShrinkData = InShrinkData;
	ForceNetUpdate();
	OnRep_ShrinkData();
}

void ADDGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADDGameState, MatchData);
	DOREPLIFETIME(ADDGameState, ShrinkData);
}

void ADDGameState::OnRep_MatchData()
{
	OnMatchStateChanged.Broadcast(MatchData);
	OnMatchStateUpdated.Broadcast(MatchData);
}

void ADDGameState::OnRep_ShrinkData()
{
	OnShrinkStateChanged.Broadcast(ShrinkData);
	OnShrinkStateUpdated.Broadcast(ShrinkData);
}
