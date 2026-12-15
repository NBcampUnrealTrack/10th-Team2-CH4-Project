// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// Advanced Sessions include
#include "BlueprintDataDefinitions.h"

// UHT include
#include "DDFindLobbySubsystem.generated.h"

// Delegate
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLobbySearchCompleted, bool, bSuccess, const TArray<FBlueprintSessionResult>&, Results);

UCLASS()
class DONTDROP_API UDDFindLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methods
  public:
	// Lobby Methods
	//
	// Find Public Lobby
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Find")
	bool FindAdvancedSessions(APlayerController* Player);
	//
	// Get Steam Friends
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Find")
	bool GetSteamFriends(APlayerController* Player);
	//
	// Find All Friend Lobbies
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Find")
	bool FindAllFriendSessions(APlayerController* Player);
	//
	// Find All Lobbies
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Find")
	bool FindAllSessions(APlayerController* Player);
	//
	// Check All Search Complete
	void CheckAllSessionsSearchComplete();

	// Getter Methods
	//
	// Get Sessions
	UFUNCTION(BlueprintPure, Category = "Lobby|Session|Find")
	TArray<FBlueprintSessionResult> GetSessions() const
	{
		return FoundSessions;
	}

  private:
	// Search Start Methods
	//
	// Search State
	bool IsSearchInProgress() const;
	//
	// Public Search
	bool StartPublicSearch(APlayerController* Player);
	//
	// Friends List Request
	bool StartFriendsListRequest(APlayerController* Player);
	//
	// Friend Lobby Search
	bool StartFriendSessionSearch(APlayerController* Player);
	//
	// Friend Lobby Search After Friends List
	void BeginAllFriendSessionSearch();

  protected:
	// Friend Lobby Methods
	//
	// Find Friend Lobby
	bool FindFriendSessions(APlayerController* Player, int32 FriendIndex);
	//
	// Next Friend
	void FindNextFriendSession();

	// Callback Methods
	//
	// Friend Session Search Success Callback
	UFUNCTION()
	void OnFindFriendSessionSuccess(const TArray<FBlueprintSessionResult>& Results);
	//
	// Friend Session Search Failure Callback
	UFUNCTION()
	void OnFindFriendSessionFailure(const TArray<FBlueprintSessionResult>& Results);
	//
	// Find Success Callback
	UFUNCTION()
	void OnFindSessionsSuccess(const TArray<FBlueprintSessionResult>& Results);
	//
	// Find Failure Callback
	UFUNCTION()
	void OnFindSessionsFailure(const TArray<FBlueprintSessionResult>& Results);
	//
	// Friends Success Callback
	UFUNCTION()
	void OnGetFriendsSuccess(const TArray<FBPFriendInfo>& Results);
	//
	// Friends Failure Callback
	UFUNCTION()
	void OnGetFriendsFailure(const TArray<FBPFriendInfo>& Results);

	// Properties
  public:
	// Find Complete
	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session|Find")
	FOnLobbySearchCompleted OnLobbySearchCompleted;

  protected:
	// Friend Properties
	//
	// Friend List
	UPROPERTY()
	TArray<FBPFriendInfo> FoundFriends;
	//
	// Friend List Proxy
	UPROPERTY()
	TObjectPtr<UObject> GetFriendProxy;

	// Friend Session Properties
	//
	// Friend Session Search Proxy
	UPROPERTY()
	TObjectPtr<UObject> FindFriendSessionProxy;
	//
	// Friend Session Search Controller
	UPROPERTY()
	TObjectPtr<APlayerController> FriendSessionSearchController;
	//
	// Friend Index Per Found Session (INDEX_NONE for public results)
	UPROPERTY()
	TArray<int32> FoundSessionFriendIndices;
	//
	// Friend Session Search Index
	int32 CurrentFriendSearchIndex = INDEX_NONE;
	//
	// All Friend Sessions Search State
	bool bSearchingAllFriendSessions = false;

	// Find Properties
	//
	// Find Proxy
	UPROPERTY()
	TObjectPtr<UObject> FindSessionsProxy;
	//
	// Find Result
	UPROPERTY()
	TArray<FBlueprintSessionResult> FoundSessions;

	// All Search Properties
	//
	// All Search State
	bool bSearchingAllSessions = false;
	//
	// Public Search Complete
	bool bPublicSearchComplete = false;
	//
	// Friend Search Complete
	bool bFriendSearchComplete = false;
	//
	// Any Search Failed
	bool bAnySearchFailed = false;
	//
	// Friend Search Deferred
	// Steam runs one search at a time, so the friend lobby search waits for the public search.
	bool bFriendSearchDeferred = false;
	//
	// Friends Without Lobby
	// Offline friends are reported as failures too, so this is counted, not treated as a failure.
	int32 FriendSearchNoLobbyCount = 0;
};
