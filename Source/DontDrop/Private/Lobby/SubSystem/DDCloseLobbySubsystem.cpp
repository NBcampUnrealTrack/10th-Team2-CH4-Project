// 26/12/09 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDCloseLobbySubsystem.h"

// Engine include
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

// Online include
#include "Interfaces/OnlineIdentityInterface.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystemUtils.h"

// BFL include
#include "Lobby/BlueprintFunctionLibrary/DDBFLGetProxy.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDLobbyClose, Log, All);

// Lobby Methods
//
// Close Lobby
bool UDDCloseLobbySubsystem::CloseSession(APlayerController* Player, bool bReturnToMainMenu)
{
	// PlayerController validation
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// Duplicate request check
	if (CloseSessionProxy)
	{
		return false;
	}

	// Host validation. Guests leave through UDDQuitLobbySubsystem::LeaveSession.
	if (!IsHostingSession())
	{
		UE_LOG(LogDDLobbyClose, Warning, TEXT("Close rejected: the local player is not hosting. Use Leave instead."));
		return false;
	}

	bReturnAfterClose = bReturnToMainMenu;

	// Without an online session there is nothing to destroy, so only the listen server is closed.
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld());
	if (!Sessions.IsValid() || !Sessions->GetNamedSession(NAME_GameSession))
	{
		if (bReturnToMainMenu)
		{
			FinishClose(true);
			return true;
		}
		bReturnAfterClose = false;
		return false;
	}

	// Destroy the hosted session and report completion through the close callbacks.
	return UDDBFLGetProxy::StartSessionProxy(
		TEXT("/Script/OnlineSubsystemUtils.DestroySessionCallbackProxy"), TEXT("DestroySession"), Player, this,
		GET_FUNCTION_NAME_CHECKED(UDDCloseLobbySubsystem, OnCloseSessionSuccess),
		GET_FUNCTION_NAME_CHECKED(UDDCloseLobbySubsystem, OnCloseSessionFailure), CloseSessionProxy);
}

// Getter Methods
//
// Host State
bool UDDCloseLobbySubsystem::IsHostingSession() const
{
	const UWorld* World = GetWorld();
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(World);
	const bool bListenServer = World && World->GetNetMode() == NM_ListenServer;
	if (const FNamedOnlineSession* Session = Sessions.IsValid() ? Sessions->GetNamedSession(NAME_GameSession) : nullptr)
	{
		// Steam OSS does not set bHosting on created lobbies, so also compare the lobby owner with the local user.
		if (Session->bHosting || bListenServer)
		{
			return true;
		}
		const IOnlineIdentityPtr Identity = Online::GetIdentityInterface(World);
		const FUniqueNetIdPtr LocalId = Identity.IsValid() ? Identity->GetUniquePlayerId(0) : nullptr;
		return LocalId.IsValid() && Session->OwningUserId.IsValid() && *LocalId == *Session->OwningUserId;
	}
	return bListenServer;
}

// Close Callback Methods
//
// Success Callback
void UDDCloseLobbySubsystem::OnCloseSessionSuccess()
{
	FinishClose(true);
}
//
// Failure Callback
void UDDCloseLobbySubsystem::OnCloseSessionFailure()
{
	FinishClose(false);
}

// Close Helper Methods
//
// Finish Close
void UDDCloseLobbySubsystem::FinishClose(bool bSuccess)
{
	CloseSessionProxy = nullptr;
	const bool bReturn = bReturnAfterClose;
	bReturnAfterClose = false;

	OnLobbyCloseCompleted.Broadcast(bSuccess);

	// DestroySession only releases the Steam lobby. The listen server keeps running until the host travels away.
	// ReturnToMainMenu sends the guests back first, then returns the host. Travel even if destroy failed:
	// UDDQuitLobbySubsystem cleans up the stale session once the main menu map loads.
	UWorld* World = GetWorld();
	if (bReturn && World && World->GetNetMode() != NM_Standalone)
	{
		UE_LOG(LogDDLobbyClose, Display, TEXT("Closing the lobby and returning the guests to the main menu."));
		GetGameInstance()->ReturnToMainMenu();
	}
}
