// 26/11/13 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDJoinLobbySubsystem.h"

// Subsystem include
#include "Lobby/SubSystem/DDFindLobbySubsystem.h"

// Controller include
#include "GameFramework/PlayerController.h"

// BFL include
#include "Lobby/BlueprintFunctionLibrary/DDBFLGetProxy.h"

// Lobby Methods
//
// Join Lobby By Search Index
bool UDDJoinLobbySubsystem::JoinSession(APlayerController* Player, int32 SessionIndex)
{
	// PlayerController validation
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// Find subsystem validation
	UDDFindLobbySubsystem* FindSubsystem =
		GetGameInstance()->GetSubsystem<UDDFindLobbySubsystem>();

	if (!IsValid(FindSubsystem))
	{
		return false;
	}

	// Get session results
	const TArray<FBlueprintSessionResult> SessionList =
		FindSubsystem->GetSessions();

	// Session index validation
	if (!SessionList.IsValidIndex(SessionIndex))
	{
		return false;
	}

	return JoinSessionResult(Player, SessionList[SessionIndex]);
}
//
// Join Lobby By Result
bool UDDJoinLobbySubsystem::JoinSessionResult(APlayerController* Player, const FBlueprintSessionResult& Result)
{
	return UDDBFLGetProxy::StartSessionProxy(
		TEXT("/Script/OnlineSubsystemUtils.JoinSessionCallbackProxy"), TEXT("JoinSession"), Player, this,
		GET_FUNCTION_NAME_CHECKED(UDDJoinLobbySubsystem, OnJoinSessionSuccess),
		GET_FUNCTION_NAME_CHECKED(UDDJoinLobbySubsystem, OnJoinSessionFailure), JoinSessionProxy,
		[&Result](const FDDSessionProxyParams& Params)
		{
			return Params.SetStruct(TEXT("SearchResult"), Result);
		});
}

// Join Callback Methods
//
// Success Callback
void UDDJoinLobbySubsystem::OnJoinSessionSuccess()
{
	JoinSessionProxy = nullptr;
	OnLobbyJoinCompleted.Broadcast(true);
}
//
// Failure Callback
void UDDJoinLobbySubsystem::OnJoinSessionFailure()
{
	JoinSessionProxy = nullptr;
	OnLobbyJoinCompleted.Broadcast(false);
}
