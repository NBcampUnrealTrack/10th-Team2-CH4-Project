// 26/12/10 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDLockLobbySubsystem.h"

// Engine include
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"

// Online include
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystemUtils.h"

// Subsystem include
#include "Lobby/SubSystem/DDCloseLobbySubsystem.h"
#include "Lobby/SubSystem/DDHideLobbySubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDLobbyLock, Log, All);

// Subsystem Methods
//
// Initialize
void UDDLockLobbySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UDDCloseLobbySubsystem>();
	PreLoginHandle = FGameModeEvents::OnGameModePreLoginEvent().AddUObject(this, &ThisClass::OnGameModePreLogin);
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::OnPostLoadMap);
}
//
// Deinitialize
void UDDLockLobbySubsystem::Deinitialize()
{
	FGameModeEvents::OnGameModePreLoginEvent().Remove(PreLoginHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	if (bUpdatePending)
	{
		if (const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld()))
		{
			Sessions->ClearOnUpdateSessionCompleteDelegate_Handle(UpdateCompleteHandle);
		}
	}
	Super::Deinitialize();
}

// Lobby Methods
//
// Lock Lobby
bool UDDLockLobbySubsystem::LockSession(APlayerController* Player)
{
	return RequestLock(Player, true);
}
//
// Unlock Lobby
bool UDDLockLobbySubsystem::UnlockSession(APlayerController* Player)
{
	return RequestLock(Player, false);
}

// Lock Helper Methods
//
// Request Lock Update
bool UDDLockLobbySubsystem::RequestLock(APlayerController* Player, bool bLock)
{
	// PlayerController validation
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// Duplicate request check. Steam handles one session update at a time.
	if (bUpdatePending || GetGameInstance()->GetSubsystem<UDDHideLobbySubsystem>()->IsUpdating())
	{
		return false;
	}

	// State check
	if (bLocked == bLock)
	{
		UE_LOG(LogDDLobbyLock, Warning, TEXT("The lobby is already %s."), bLock ? TEXT("locked") : TEXT("unlocked"));
		return false;
	}

	// Host validation
	if (!GetGameInstance()->GetSubsystem<UDDCloseLobbySubsystem>()->IsHostingSession())
	{
		UE_LOG(LogDDLobbyLock, Warning, TEXT("Lock/Unlock rejected: the local player is not hosting."));
		return false;
	}

	// Session validation
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld());
	const FOnlineSessionSettings* Current = Sessions.IsValid() ? Sessions->GetSessionSettings(NAME_GameSession) : nullptr;
	if (!Current)
	{
		return false;
	}

	// Copy the current settings so the capacity and the hidden state are kept.
	FOnlineSessionSettings Updated = *Current;
	if (bLock)
	{
		// Save the join settings for Unlock.
		bSavedShouldAdvertise = Current->bShouldAdvertise;
		bSavedAllowInvites = Current->bAllowInvites;
		bSavedAllowJoinInProgress = Current->bAllowJoinInProgress;
		bSavedAllowJoinViaPresence = Current->bAllowJoinViaPresence;

		Updated.bShouldAdvertise = false;
		Updated.bAllowInvites = false;
		Updated.bAllowJoinInProgress = false;
		Updated.bAllowJoinViaPresence = false;
	}
	else
	{
		Updated.bShouldAdvertise = bSavedShouldAdvertise;
		Updated.bAllowInvites = bSavedAllowInvites;
		Updated.bAllowJoinInProgress = bSavedAllowJoinInProgress;
		Updated.bAllowJoinViaPresence = bSavedAllowJoinViaPresence;
	}

	bUpdatePending = true;
	bLockedBeforeRequest = bLocked;
	bLocked = bLock;
	UpdateCompleteHandle = Sessions->AddOnUpdateSessionCompleteDelegate_Handle(
		FOnUpdateSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnUpdateSessionComplete));

	if (!Sessions->UpdateSession(NAME_GameSession, Updated, true))
	{
		Sessions->ClearOnUpdateSessionCompleteDelegate_Handle(UpdateCompleteHandle);
		bUpdatePending = false;
		bLocked = bLockedBeforeRequest;
		return false;
	}
	return true;
}
//
// Update Complete Callback
void UDDLockLobbySubsystem::OnUpdateSessionComplete(FName SessionName, bool bWasSuccessful)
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

	// A failed update leaves the Steam lobby as it was, so the login gate follows it back.
	if (!bWasSuccessful)
	{
		bLocked = bLockedBeforeRequest;
	}

	UE_LOG(LogDDLobbyLock, Display, TEXT("Lock update %s. Lobby is %s."), bWasSuccessful ? TEXT("succeeded") : TEXT("failed"),
		   bLocked ? TEXT("locked") : TEXT("unlocked"));
	OnLobbyLockCompleted.Broadcast(bWasSuccessful, bLocked);
}
//
// Login Gate
void UDDLockLobbySubsystem::OnGameModePreLogin(AGameModeBase* GameMode, const FUniqueNetIdRepl& NewPlayer, FString& ErrorMessage)
{
	// Steam settings stop new players from finding the lobby. This also rejects anyone who connects anyway.
	if (!bLocked || !ErrorMessage.IsEmpty() || !GameMode || GameMode->GetGameInstance() != GetGameInstance())
	{
		return;
	}

	ErrorMessage = TEXT("The lobby is locked.");
	UE_LOG(LogDDLobbyLock, Display, TEXT("Rejected a login while the lobby is locked."));
}
//
// Lock Reset
void UDDLockLobbySubsystem::OnPostLoadMap(UWorld* LoadedWorld)
{
	// Back on a standalone map, the locked lobby is gone. A new lobby starts unlocked.
	if (LoadedWorld && LoadedWorld->GetGameInstance() == GetGameInstance() && LoadedWorld->GetNetMode() == NM_Standalone)
	{
		bLocked = false;
	}
}
