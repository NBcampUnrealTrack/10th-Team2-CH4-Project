// 26/11/13 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDFindLobbySubsystem.h"

// Controller include
#include "GameFramework/PlayerController.h"

// BFL include
#include "Lobby/BlueprintFunctionLibrary/DDBFLGetProxy.h"

// Session filter include
#include "AdvancedSessionsLibrary.h"
#include "Lobby/BlueprintFunctionLibrary/DDSessionPropertyHelpers.h"
#include "OnlineSessionSettings.h"
#include "Lobby/Settings/DDLobbySettings.h"

namespace
{
// App 480 is shared by many projects. Keep only lobbies advertising the DD filter (UDDLobbySettings).
bool IsDDSession(const FBlueprintSessionResult& Result)
{
	const UDDLobbySettings& Settings = UDDLobbySettings::Get();
	if (Settings.SessionFilterKey.IsNone())
	{
		return true;
	}
	FString Value;
	return Result.OnlineResult.Session.SessionSettings.Get(Settings.SessionFilterKey, Value) && Value == Settings.SessionFilterValue;
}
} // namespace

// Lobby Methods
//
// Find Public Lobby
bool UDDFindLobbySubsystem::FindAdvancedSessions(APlayerController* Player)
{
	return !IsSearchInProgress() && StartPublicSearch(Player);
}
//
// Get Steam Friends
bool UDDFindLobbySubsystem::GetSteamFriends(APlayerController* Player)
{
	return !IsSearchInProgress() && StartFriendsListRequest(Player);
}
//
// Find All Friend Lobbies
bool UDDFindLobbySubsystem::FindAllFriendSessions(APlayerController* Player)
{
	return !IsSearchInProgress() && StartFriendSessionSearch(Player);
}
//
// Find All Lobbies
bool UDDFindLobbySubsystem::FindAllSessions(APlayerController* Player)
{
	// PlayerController validation
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// Duplicate search check
	if (IsSearchInProgress())
	{
		return false;
	}

	// Reset search results
	FoundSessions.Reset();
	FoundSessionFriendIndices.Reset();
	FoundFriends.Reset();
	bAnySearchFailed = false;
	bFriendSearchDeferred = false;
	FriendSearchNoLobbyCount = 0;

	// Reset search state
	bSearchingAllSessions = true;
	bPublicSearchComplete = false;
	bFriendSearchComplete = false;

	// Controller used by the friend lobby search
	FriendSessionSearchController = Player;

	// Start the public lobby search
	if (!StartPublicSearch(Player))
	{
		bAnySearchFailed = true;
		bPublicSearchComplete = true;
	}

	// Start the Steam friends list request
	if (!StartFriendsListRequest(Player))
	{
		bAnySearchFailed = true;
		bFriendSearchComplete = true;
	}

	// Both requests may have failed synchronously
	CheckAllSessionsSearchComplete();

	return true;
}
//
// Check All Search Complete
void UDDFindLobbySubsystem::CheckAllSessionsSearchComplete()
{
	if (!bSearchingAllSessions)
	{
		return;
	}

	if (!bPublicSearchComplete || !bFriendSearchComplete)
	{
		return;
	}

	// All searches complete
	bSearchingAllSessions = false;
	UE_LOG(LogTemp, Display, TEXT("Lobby search finished: %d sessions, %d of %d friends without a lobby, failed=%d"),
		   FoundSessions.Num(), FriendSearchNoLobbyCount, FoundFriends.Num(), bAnySearchFailed ? 1 : 0);
	OnLobbySearchCompleted.Broadcast(!bAnySearchFailed, FoundSessions);
}

// Search Start Methods
//
// Search State
bool UDDFindLobbySubsystem::IsSearchInProgress() const
{
	return bSearchingAllSessions || bSearchingAllFriendSessions || FindSessionsProxy || GetFriendProxy || FindFriendSessionProxy;
}
//
// Public Search
bool UDDFindLobbySubsystem::StartPublicSearch(APlayerController* Player)
{
	// Search up to 100 online sessions.
	return UDDBFLGetProxy::StartSessionProxy(
		TEXT("/Script/AdvancedSessions.FindSessionsCallbackProxyAdvanced"), TEXT("FindSessionsAdvanced"), Player, this,
		GET_FUNCTION_NAME_CHECKED(UDDFindLobbySubsystem, OnFindSessionsSuccess),
		GET_FUNCTION_NAME_CHECKED(UDDFindLobbySubsystem, OnFindSessionsFailure), FindSessionsProxy,
		[](const FDDSessionProxyParams& Params)
		{
			// Ask Steam for DD lobbies only. IsDDSession checks the results again.
			const UDDLobbySettings& Settings = UDDLobbySettings::Get();
			TArray<FSessionsSearchSetting> Filters;
			if (!Settings.SessionFilterKey.IsNone())
			{
				Filters.Add(DDSessionProperty::MakeSearch(
					DDSessionProperty::MakeString(Settings.SessionFilterKey, Settings.SessionFilterValue),
					EOnlineComparisonOpRedux::Equals));
			}

			// Lobbies only. AllServers adds a dedicated server search, which returns other app 480 (Spacewar) games.
			return Params.SetInt(TEXT("MaxResults"), 100) && Params.SetBool(TEXT("bUseLAN"), false) &&
				   Params.SetEnum(TEXT("ServerTypeToSearch"), static_cast<int64>(EBPServerPresenceSearchType::ClientServersOnly)) &&
				   Params.SetStructArray(TEXT("Filters"), Filters);
		});
}
//
// Friends List Request
bool UDDFindLobbySubsystem::StartFriendsListRequest(APlayerController* Player)
{
	// Read the Steam friends list for subsequent friend session searches.
	return UDDBFLGetProxy::StartSessionProxy(
		TEXT("/Script/AdvancedSessions.GetFriendsCallbackProxy"), TEXT("GetAndStoreFriendsList"), Player, this,
		GET_FUNCTION_NAME_CHECKED(UDDFindLobbySubsystem, OnGetFriendsSuccess),
		GET_FUNCTION_NAME_CHECKED(UDDFindLobbySubsystem, OnGetFriendsFailure), GetFriendProxy);
}
//
// Friend Lobby Search
bool UDDFindLobbySubsystem::StartFriendSessionSearch(APlayerController* Player)
{
	// PlayerController validation
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// Duplicate search check
	if (bSearchingAllFriendSessions || FindFriendSessionProxy)
	{
		return false;
	}

	// Friends list check
	if (FoundFriends.IsEmpty())
	{
		return false;
	}

	// Start from the first friend
	FriendSessionSearchController = Player;
	CurrentFriendSearchIndex = 0;
	bSearchingAllFriendSessions = true;

	FindNextFriendSession();
	return true;
}
//
// Friend Lobby Search After Friends List
void UDDFindLobbySubsystem::BeginAllFriendSessionSearch()
{
	if (FoundFriends.IsEmpty() || !StartFriendSessionSearch(FriendSessionSearchController))
	{
		bAnySearchFailed |= !FoundFriends.IsEmpty();
		bFriendSearchComplete = true;
	}
}

// Friend Lobby Methods
//
// Find Friend Lobby
bool UDDFindLobbySubsystem::FindFriendSessions(APlayerController* Player, int32 FriendIndex)
{
	// PlayerController validation
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// Friend index validation
	if (!FoundFriends.IsValidIndex(FriendIndex))
	{
		return false;
	}

	// Duplicate search check
	if (FindFriendSessionProxy)
	{
		return false;
	}

	const FBPFriendInfo& Friend = FoundFriends[FriendIndex];

	// Steam ID validation
	if (!Friend.UniqueNetId.IsValid())
	{
		return false;
	}

	// Friend being searched
	CurrentFriendSearchIndex = FriendIndex;

	// A single friend search starts with fresh friend indices
	if (!bSearchingAllFriendSessions)
	{
		FoundSessionFriendIndices.Reset();
	}

	// Look up the session using the selected friend ID.
	return UDDBFLGetProxy::StartSessionProxy(
		TEXT("/Script/AdvancedSessions.FindFriendSessionCallbackProxy"), TEXT("FindFriendSession"), Player, this,
		GET_FUNCTION_NAME_CHECKED(UDDFindLobbySubsystem, OnFindFriendSessionSuccess),
		GET_FUNCTION_NAME_CHECKED(UDDFindLobbySubsystem, OnFindFriendSessionFailure), FindFriendSessionProxy,
		[&Friend](const FDDSessionProxyParams& Params)
		{
			return Params.SetStruct(TEXT("FriendUniqueNetId"), Friend.UniqueNetId);
		});
}
//
// Next Friend
void UDDFindLobbySubsystem::FindNextFriendSession()
{
	if (!bSearchingAllFriendSessions)
	{
		return;
	}

	// PlayerController validation
	if (!IsValid(FriendSessionSearchController))
	{
		bAnySearchFailed = true;
		bSearchingAllFriendSessions = false;
		FriendSessionSearchController = nullptr;
		CurrentFriendSearchIndex = INDEX_NONE;

		// Friend search complete
		bFriendSearchComplete = true;
		CheckAllSessionsSearchComplete();

		return;
	}

	// Find the next searchable friend
	while (CurrentFriendSearchIndex < FoundFriends.Num())
	{
		const FBPFriendInfo& Friend = FoundFriends[CurrentFriendSearchIndex];

		// Skip friends without a valid Steam ID
		if (!Friend.UniqueNetId.IsValid())
		{
			++CurrentFriendSearchIndex;
			continue;
		}

		// The callback continues with the next friend
		if (FindFriendSessions(FriendSessionSearchController, CurrentFriendSearchIndex))
		{
			return;
		}

		// Could not start this search, move on to the next friend
		bAnySearchFailed = true;
		++CurrentFriendSearchIndex;
	}

	// Every friend searched
	bSearchingAllFriendSessions = false;
	FriendSessionSearchController = nullptr;
	CurrentFriendSearchIndex = INDEX_NONE;

	// Friend search complete
	bFriendSearchComplete = true;
	CheckAllSessionsSearchComplete();
}

// Callback Methods
//
// Friend Session Search Success Callback
void UDDFindLobbySubsystem::OnFindFriendSessionSuccess(const TArray<FBlueprintSessionResult>& Results)
{
	const int32 FriendIndex = CurrentFriendSearchIndex;

	for (const FBlueprintSessionResult& Result : Results)
	{
		if (!IsDDSession(Result))
		{
			continue;
		}
		FoundSessions.Add(Result);
		FoundSessionFriendIndices.Add(FriendIndex);
	}

	FindFriendSessionProxy = nullptr;

	if (bSearchingAllFriendSessions)
	{
		++CurrentFriendSearchIndex;
		FindNextFriendSession();
	}
	else
	{
		CurrentFriendSearchIndex = INDEX_NONE;
	}
}
//
// Friend Session Search Failure Callback
void UDDFindLobbySubsystem::OnFindFriendSessionFailure(const TArray<FBlueprintSessionResult>& Results)
{
	FindFriendSessionProxy = nullptr;

	// AdvancedSessions also reports a friend who is not in a lobby as a failure, so count it instead of failing the search.
	++FriendSearchNoLobbyCount;

	if (bSearchingAllFriendSessions)
	{
		++CurrentFriendSearchIndex;
		FindNextFriendSession();
	}
	else
	{
		CurrentFriendSearchIndex = INDEX_NONE;
	}
}
//
// Find Success Callback
void UDDFindLobbySubsystem::OnFindSessionsSuccess(const TArray<FBlueprintSessionResult>& Results)
{
	for (const FBlueprintSessionResult& Result : Results)
	{
		if (!IsDDSession(Result))
		{
			continue;
		}
		FoundSessions.Add(Result);
		FoundSessionFriendIndices.Add(INDEX_NONE);
	}

	FindSessionsProxy = nullptr;

	// Public search complete during a combined search
	if (bSearchingAllSessions)
	{
		bPublicSearchComplete = true;
		if (bFriendSearchDeferred)
		{
			bFriendSearchDeferred = false;
			BeginAllFriendSessionSearch();
		}
		CheckAllSessionsSearchComplete();
	}
}
//
// Find Failure Callback
void UDDFindLobbySubsystem::OnFindSessionsFailure(const TArray<FBlueprintSessionResult>& Results)
{
	FindSessionsProxy = nullptr;
	bAnySearchFailed = true;

	// Public search complete during a combined search
	if (bSearchingAllSessions)
	{
		bPublicSearchComplete = true;
		if (bFriendSearchDeferred)
		{
			bFriendSearchDeferred = false;
			BeginAllFriendSessionSearch();
		}
		CheckAllSessionsSearchComplete();
	}
}
//
// Friends Success Callback
void UDDFindLobbySubsystem::OnGetFriendsSuccess(const TArray<FBPFriendInfo>& Results)
{
	FoundFriends = Results;

	GetFriendProxy = nullptr;

	// Friend lobbies are searched only during a combined search
	if (!bSearchingAllSessions)
	{
		return;
	}

	// Steam rejects a friend search while another search is pending, so wait for the public search to finish.
	if (!bPublicSearchComplete)
	{
		bFriendSearchDeferred = true;
		return;
	}

	BeginAllFriendSessionSearch();
	CheckAllSessionsSearchComplete();
}
//
// Friends Failure Callback
void UDDFindLobbySubsystem::OnGetFriendsFailure(const TArray<FBPFriendInfo>& Results)
{
	FoundFriends.Reset();
	GetFriendProxy = nullptr;

	if (bSearchingAllSessions)
	{
		bAnySearchFailed = true;
		bFriendSearchComplete = true;
		CheckAllSessionsSearchComplete();
	}
}
