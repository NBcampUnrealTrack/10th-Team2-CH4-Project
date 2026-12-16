// 26/11/13 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDQuitLobbySubsystem.h"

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

// BFL include
#include "Lobby/BlueprintFunctionLibrary/DDBFLGetProxy.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDLobbyQuit, Log, All);

// Subsystem Methods
//
// Initialize
void UDDQuitLobbySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UDDCloseLobbySubsystem>();
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::OnPostLoadMap);
}
//
// Deinitialize
void UDDQuitLobbySubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	Super::Deinitialize();
}

// Lobby Methods
//
// Leave Lobby
bool UDDQuitLobbySubsystem::LeaveSession(APlayerController* Player, bool bReturnToMainMenu)
{
	// PlayerController validation
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// Duplicate request check
	if (LeaveSessionProxy)
	{
		return false;
	}

	// Guest validation. The host closes the lobby through UDDCloseLobbySubsystem::CloseSession.
	if (GetGameInstance()->GetSubsystem<UDDCloseLobbySubsystem>()->IsHostingSession())
	{
		UE_LOG(LogDDLobbyQuit, Warning, TEXT("Leave rejected: the local player is hosting. Use Close instead."));
		return false;
	}

	bReturnAfterLeave = bReturnToMainMenu;

	// Without an online session there is nothing to destroy, so only the network game is left.
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld());
	if (!Sessions.IsValid() || !Sessions->GetNamedSession(NAME_GameSession))
	{
		const UWorld* World = GetWorld();
		if (bReturnToMainMenu && World && World->GetNetMode() != NM_Standalone)
		{
			FinishLeave(true);
			return true;
		}
		bReturnAfterLeave = false;
		return false;
	}

	// Destroy the local session and report completion through the leave callbacks.
	return UDDBFLGetProxy::StartSessionProxy(
		TEXT("/Script/OnlineSubsystemUtils.DestroySessionCallbackProxy"), TEXT("DestroySession"), Player, this,
		GET_FUNCTION_NAME_CHECKED(UDDQuitLobbySubsystem, OnLeaveSessionSuccess),
		GET_FUNCTION_NAME_CHECKED(UDDQuitLobbySubsystem, OnLeaveSessionFailure), LeaveSessionProxy);
}

// Leave Callback Methods
//
// Success Callback
void UDDQuitLobbySubsystem::OnLeaveSessionSuccess()
{
	FinishLeave(true);
}
//
// Failure Callback
void UDDQuitLobbySubsystem::OnLeaveSessionFailure()
{
	FinishLeave(false);
}

// Leave Helper Methods
//
// Finish Leave
void UDDQuitLobbySubsystem::FinishLeave(bool bSuccess)
{
	LeaveSessionProxy = nullptr;
	const bool bReturn = bReturnAfterLeave;
	bReturnAfterLeave = false;

	OnLobbyLeaveCompleted.Broadcast(bSuccess);

	// DestroySession only releases the Steam lobby. The net connection stays open until the guest travels away.
	// Travel even if destroy failed: the stale session is cleaned up once the main menu map loads.
	UWorld* World = GetWorld();
	if (bReturn && World && World->GetNetMode() != NM_Standalone)
	{
		UE_LOG(LogDDLobbyQuit, Display, TEXT("Leaving the network game (net mode %d)."), static_cast<int32>(World->GetNetMode()));
		GetGameInstance()->ReturnToMainMenu();
	}
}
//
// Stale Session Cleanup
void UDDQuitLobbySubsystem::OnPostLoadMap(UWorld* LoadedWorld)
{
	// A standalone world means we are no longer hosting or connected, so any remaining session is stale.
	// This covers guests sent back by a closing host and failed connections (e.g. OutdatedClient).
	if (!LoadedWorld || LoadedWorld->GetGameInstance() != GetGameInstance() || LoadedWorld->GetNetMode() != NM_Standalone ||
		LeaveSessionProxy)
	{
		return;
	}

	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(LoadedWorld);
	const FNamedOnlineSession* Session = Sessions.IsValid() ? Sessions->GetNamedSession(NAME_GameSession) : nullptr;
	if (!Session || Session->SessionState == EOnlineSessionState::Destroying)
	{
		return;
	}

	UE_LOG(LogDDLobbyQuit, Display, TEXT("Destroying stale session %s after returning to a standalone map."), *Session->GetSessionIdStr());
	Sessions->DestroySession(NAME_GameSession);
}
