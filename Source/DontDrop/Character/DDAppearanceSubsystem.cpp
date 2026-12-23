#include "DDAppearanceSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "System/DDMatchTravelSubsystem.h"

void UDDAppearanceSubsystem::Save(const APlayerState* PlayerState, FDDSavedAppearance&& Appearance)
{
	const FString Key = UDDMatchTravelSubsystem::GetParticipantKey(PlayerState);
	if (!Key.IsEmpty()) SavedAppearances.Add(Key, MoveTemp(Appearance));
}

const FDDSavedAppearance* UDDAppearanceSubsystem::Find(const APlayerState* PlayerState) const
{
	const FString Key = UDDMatchTravelSubsystem::GetParticipantKey(PlayerState);
	return Key.IsEmpty() ? nullptr : SavedAppearances.Find(Key);
}
