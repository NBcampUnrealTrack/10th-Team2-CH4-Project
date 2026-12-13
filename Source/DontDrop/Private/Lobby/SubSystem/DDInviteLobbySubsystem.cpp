// 26/12/07 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDInviteLobbySubsystem.h"

// Online include
#include "FindSessionsCallbackProxy.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "OnlineSubsystemUtils.h"

// Engine include
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"

// Subsystem include
#include "Lobby/SubSystem/DDCloseLobbySubsystem.h"
#include "Lobby/SubSystem/DDJoinLobbySubsystem.h"
#include "Lobby/SubSystem/DDQuitLobbySubsystem.h"

// GameInstance include
#include "Lobby/GameInstance/DDLobbyInstance.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDLobbyInvite, Log, All);

// Subsystem Methods
//
// Initialize
void UDDInviteLobbySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UDDJoinLobbySubsystem>();
	Collection.InitializeDependency<UDDQuitLobbySubsystem>();
	Collection.InitializeDependency<UDDCloseLobbySubsystem>();

	IOnlineSubsystem* Online = Online::GetSubsystem(GetWorld());
	if (Online && Online->GetSubsystemName() == FName(TEXT("STEAM")))
	{
		Sessions = Online->GetSessionInterface();
	}
	if (Sessions.IsValid())
	{
		InviteAcceptedHandle = Sessions->AddOnSessionUserInviteAcceptedDelegate_Handle(
			FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &ThisClass::OnInviteAccepted));
		UE_LOG(LogDDLobbyInvite, Display, TEXT("Listening for accepted Steam invites."));
	}
}
//
// Deinitialize
void UDDInviteLobbySubsystem::Deinitialize()
{
	if (Sessions.IsValid())
	{
		Sessions->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteAcceptedHandle);
		Sessions.Reset();
	}
	if (auto* Quit = GetGameInstance()->GetSubsystem<UDDQuitLobbySubsystem>())
	{
		Quit->OnLobbyLeaveCompleted.RemoveAll(this);
	}
	if (auto* Close = GetGameInstance()->GetSubsystem<UDDCloseLobbySubsystem>())
	{
		Close->OnLobbyCloseCompleted.RemoveAll(this);
	}
	if (auto* Join = GetGameInstance()->GetSubsystem<UDDJoinLobbySubsystem>())
	{
		Join->OnLobbyJoinCompleted.RemoveAll(this);
	}
	PendingInvite.Reset();
	InvitedPlayer.Reset();
	Super::Deinitialize();
}

// Invite Methods
//
// Show Steam Invite Overlay
// Open the overlay for the local player and the active Steam lobby.
bool UDDInviteLobbySubsystem::ShowSteamInviteUI(APlayerController* Player)
{
	if (!IsValid(Player) || Player->GetGameInstance() != GetGameInstance() || !Player->GetLocalPlayer() ||
		!Sessions.IsValid() || !Sessions->GetNamedSession(NAME_GameSession))
	{
		UE_LOG(LogDDLobbyInvite, Warning, TEXT("Invite UI requires a local player in an active Steam session."));
		return false;
	}
	IOnlineSubsystem* Online = Online::GetSubsystem(GetWorld());
	IOnlineExternalUIPtr UI = Online ? Online->GetExternalUIInterface() : nullptr;
	return UI.IsValid() && UI->ShowInviteUI(Player->GetLocalPlayer()->GetControllerId(), NAME_GameSession);
}

// Invite Flow Methods
//
// Invite Accepted
// Use the lobby selected in Steam, independently of the public search results.
void UDDInviteLobbySubsystem::OnInviteAccepted(bool bSuccess, int32 ControllerId, FUniqueNetIdPtr UserId,
										   const FOnlineSessionSearchResult& InviteResult)
{
	// The System GameInstance (BP_DDGameInstance) joins invites in its own graph. Joining here too would race it.
	if (!GetGameInstance()->IsA<UDDLobbyInstance>())
	{
		UE_LOG(LogDDLobbyInvite, Verbose, TEXT("Invite left to the active GameInstance (%s)."), *GetNameSafe(GetGameInstance()->GetClass()));
		return;
	}
	if (!bSuccess || !InviteResult.IsValid())
	{
		UE_LOG(LogDDLobbyInvite, Warning, TEXT("Steam returned an invalid invite."));
		return;
	}
	UGameInstance* Instance = GetGameInstance();
	ULocalPlayer* LocalPlayer = UserId.IsValid() ? Instance->FindLocalPlayerFromUniqueNetId(UserId) : nullptr;
	if (!LocalPlayer)
	{
		LocalPlayer = Instance->FindLocalPlayerFromControllerId(ControllerId);
	}
	APlayerController* Player = LocalPlayer ? LocalPlayer->GetPlayerController(GetWorld()) : nullptr;
	if (!IsValid(Player) || PendingInvite.IsSet() || Instance->GetSubsystem<UDDJoinLobbySubsystem>()->IsJoining())
	{
		UE_LOG(LogDDLobbyInvite, Warning, TEXT("Cannot process invite: local player unavailable or another join pending."));
		return;
	}

	FNamedOnlineSession* Current = Sessions->GetNamedSession(NAME_GameSession);
	if (Current && Current->GetSessionIdStr() == InviteResult.GetSessionIdStr())
	{
		UE_LOG(LogDDLobbyInvite, Display, TEXT("Already in the invited lobby %s."), *InviteResult.GetSessionIdStr());
		return;
	}
	UE_LOG(LogDDLobbyInvite, Display, TEXT("Accepted Steam invite to lobby %s."), *InviteResult.GetSessionIdStr());
	PendingInvite = InviteResult;
	InvitedPlayer = LocalPlayer;
	if (!Current)
	{
		JoinInvitedSession();
		return;
	}

	// Steam needs the local GameSession slot freed before joining another lobby.
	// Release only: joining the invited lobby travels the player afterwards.
	auto* Close = Instance->GetSubsystem<UDDCloseLobbySubsystem>();
	if (Close->IsHostingSession())
	{
		Close->OnLobbyCloseCompleted.AddDynamic(this, &ThisClass::OnPreviousSessionLeft);
		if (!Close->CloseSession(Player, false))
		{
			OnPreviousSessionLeft(false);
		}
		return;
	}

	auto* Quit = Instance->GetSubsystem<UDDQuitLobbySubsystem>();
	Quit->OnLobbyLeaveCompleted.AddDynamic(this, &ThisClass::OnPreviousSessionLeft);
	if (!Quit->LeaveSession(Player, false))
	{
		OnPreviousSessionLeft(false);
	}
}
//
// Join Invited Lobby
void UDDInviteLobbySubsystem::JoinInvitedSession()
{
	auto* Join = GetGameInstance()->GetSubsystem<UDDJoinLobbySubsystem>();
	APlayerController* Player = InvitedPlayer.IsValid() ? InvitedPlayer->GetPlayerController(GetWorld()) : nullptr;
	FBlueprintSessionResult Result;
	Result.OnlineResult = PendingInvite.GetValue();
	Join->OnLobbyJoinCompleted.AddDynamic(this, &ThisClass::OnInvitedSessionJoined);
	if (!Join->JoinSessionResult(Player, Result))
	{
		OnInvitedSessionJoined(false);
	}
}

// Invite Callback Methods
//
// Previous Session Left Callback
void UDDInviteLobbySubsystem::OnPreviousSessionLeft(bool bSuccess)
{
	GetGameInstance()->GetSubsystem<UDDQuitLobbySubsystem>()->OnLobbyLeaveCompleted.RemoveAll(this);
	GetGameInstance()->GetSubsystem<UDDCloseLobbySubsystem>()->OnLobbyCloseCompleted.RemoveAll(this);
	if (bSuccess)
	{
		JoinInvitedSession();
		return;
	}
	UE_LOG(LogDDLobbyInvite, Warning, TEXT("Cannot join invited lobby: previous session could not be released."));
	PendingInvite.Reset();
	InvitedPlayer.Reset();
}
//
// Invited Session Joined Callback
void UDDInviteLobbySubsystem::OnInvitedSessionJoined(bool bSuccess)
{
	GetGameInstance()->GetSubsystem<UDDJoinLobbySubsystem>()->OnLobbyJoinCompleted.RemoveAll(this);
	UE_LOG(LogDDLobbyInvite, Display, TEXT("Invited lobby %s: %s."), *PendingInvite->GetSessionIdStr(),
		   bSuccess ? TEXT("join succeeded, starting travel") : TEXT("join failed"));
	PendingInvite.Reset();
	InvitedPlayer.Reset();
}
