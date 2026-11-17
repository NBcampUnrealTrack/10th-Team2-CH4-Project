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


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLobbySearchCompleted, bool, bSuccess, const TArray<FBlueprintSessionResult>&, Results);

UCLASS()
class DONTDROP_API UDDFindLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methtods
public:

	// Lobby Methods
	//
	// Find Lobby
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session")
	bool FindAdvancedSessions(APlayerController* Player);
	//
	// Get Steam Friend
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session")
	bool GetSteamFriends(APlayerController* Player);
	//
	// Find All Friend Lobby
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session")
	bool FindAllFriendSessions(APlayerController* Player);
	//
	// Find All Lobby
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session")
	bool FindAllSessions(APlayerController* Player);
	//
	// Check All Search Complete
	void CheckAllSessionsSearchComplete();



	// Getter Methods
	//
	// GetSessions
	UFUNCTION(BlueprintPure, Category = "Lobby|Session")
	TArray<FBlueprintSessionResult> GetSessions() const { return FoundSessions; }

	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session")
	FOnLobbySearchCompleted OnLobbySearchCompleted;

protected:


	// Lobby Methods
	// 
	// Find Friend Lobby
	bool FindFriendSessions(APlayerController* Player, int32 FriendIndex);
	//
	// Next Friend
	void FindNextFriendSession();



	// Friend Session Serch Callback Methods
	//
	// Friend Session Serch Success Callback
	UFUNCTION()
	void OnFindFriendSessionSuccess(const TArray<FBlueprintSessionResult>& Results);
	//
	// Friend Session Serch Failure Callback
	UFUNCTION()
	void OnFindFriendSessionFailure(const TArray<FBlueprintSessionResult>& Results);



	// Find Callback Methods
	//
	// Find Success Callback
	UFUNCTION()
	void OnFindSessionsSuccess(const TArray<FBlueprintSessionResult>& Results);
	//
	// Find Failure Callback
	UFUNCTION()
	void OnFindSessionsFailure(const TArray<FBlueprintSessionResult>& Results);



	// Friend Callback Methods
	//
	// Frind Success Callback
	UFUNCTION()
	void OnGetFriendsSuccess(const TArray<FBPFriendInfo>& Rresults);
	//
	// Friend Failure Callback
	UFUNCTION()
	void OnGetFriendsFailure(const TArray<FBPFriendInfo>& Results);



	// Properties
public:

protected:

	// Friend Properties
	//
	// Friend List
	UPROPERTY()
	TArray<FBPFriendInfo> FoundFriends;
	//
	// Friend Search Proxy
	UPROPERTY()
	TObjectPtr<UObject> GetFriendProxy;

	// Friend Sessions Properties
	//
	// Friend Sessions Search Proxy
	UPROPERTY()
	TObjectPtr<UObject> FindFriendSessionProxy;
	//
	// Friend Sessions Controller
	UPROPERTY()
	TObjectPtr<APlayerController> FriendSessionSearchController;
	//
	// Get Sessions Friends
	UPROPERTY()
	TArray<int32> FoundSessionFriendIndices;
	//
	// Friend Sessions Search Index
	int32 CurrentFriendSearchIndex = INDEX_NONE;
	//
	// All Friend Sessions Search Data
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
	bool bAnySearchFailed = false;
};
