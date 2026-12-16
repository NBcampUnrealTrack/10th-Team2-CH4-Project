// 26/12/10 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDHideLobbySubsystem.h"

// Engine include
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

// Online include
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystemUtils.h"

// Subsystem include
#include "Lobby/SubSystem/DDCloseLobbySubsystem.h"
#include "Lobby/SubSystem/DDLockLobbySubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDLobbyHide, Log, All);

// Subsystem Methods
//
// Initialize
void UDDHideLobbySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UDDCloseLobbySubsystem>();
}

// Lobby Methods
//
// Hide Lobby
bool UDDHideLobbySubsystem::HideSession(APlayerController* Player)
{
	return RequestVisibility(Player, true);
}
//
// Show Lobby
bool UDDHideLobbySubsystem::ShowSession(APlayerController* Player)
{
	return RequestVisibility(Player, false);
}

// Getter Methods
//
// Hidden State
bool UDDHideLobbySubsystem::IsSessionHidden() const
{
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld());
	const FOnlineSessionSettings* Settings = Sessions.IsValid() ? Sessions->GetSessionSettings(NAME_GameSession) : nullptr;
	return Settings && Settings->bAllowJoinViaPresenceFriendsOnly;
}

// Hide Helper Methods
//
// Request Visibility Update
bool UDDHideLobbySubsystem::RequestVisibility(APlayerController* Player, bool bHide)
{
	// PlayerController validation
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// Duplicate request check. Steam handles one session update at a time.
	if (bUpdatePending || GetGameInstance()->GetSubsystem<UDDLockLobbySubsystem>()->IsUpdating())
	{
		return false;
	}

	// Host validation
	if (!GetGameInstance()->GetSubsystem<UDDCloseLobbySubsystem>()->IsHostingSession())
	{
		UE_LOG(LogDDLobbyHide, Warning, TEXT("Hide/Show rejected: the local player is not hosting."));
		return false;
	}

	// Session validation
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld());
	const FOnlineSessionSettings* Current = Sessions.IsValid() ? Sessions->GetSessionSettings(NAME_GameSession) : nullptr;
	if (!Current)
	{
		return false;
	}

	// Copy the current settings so the capacity and the lock state are kept.
	// Steam turns a friends only lobby into the FriendsOnly lobby type, which public search does not list.
	FOnlineSessionSettings Updated = *Current;
	Updated.bAllowJoinViaPresenceFriendsOnly = bHide;

	bUpdatePending = true;
	bRequestedHidden = bHide;
	UpdateCompleteHandle = Sessions->AddOnUpdateSessionCompleteDelegate_Handle(
		FOnUpdateSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnUpdateSessionComplete));

	if (!Sessions->UpdateSession(NAME_GameSession, Updated, true))
	{
		Sessions->ClearOnUpdateSessionCompleteDelegate_Handle(UpdateCompleteHandle);
		bUpdatePending = false;
		return false;
	}
	return true;
}
//
// Update Complete Callback
void UDDHideLobbySubsystem::OnUpdateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (SessionName != NAME_GameSession || !bUpdatePending)
	{
		return;
	}

	if (const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld()))
	{
		Sessions->ClearOnUpdateSessionCompleteDelegate_Handle(UpdateCompleteHandle);
	}
	bUpdatePending = false;

	UE_LOG(LogDDLobbyHide, Display, TEXT("%s lobby: %s."), bRequestedHidden ? TEXT("Hide") : TEXT("Show"),
		   bWasSuccessful ? TEXT("succeeded") : TEXT("failed"));
	OnLobbyHideCompleted.Broadcast(bWasSuccessful, bWasSuccessful ? bRequestedHidden : IsSessionHidden());
}
