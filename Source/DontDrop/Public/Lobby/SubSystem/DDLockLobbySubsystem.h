// 26/12/10 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// UHT include
#include "DDLockLobbySubsystem.generated.h"

// Forward Declare
class AGameModeBase;
struct FUniqueNetIdRepl;

// Delegate
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLobbyLockCompleted, bool, bSuccess, bool, bLocked);

UCLASS()
class DONTDROP_API UDDLockLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methods
  public:
	// Subsystem Methods
	//
	// Initialize
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	//
	// Deinitialize
	virtual void Deinitialize() override;

	// Lobby Methods
	//
	// Lock Lobby
	// Host only. Blocks every new join: public search, invites, friend list joins and direct connections.
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Lock")
	bool LockSession(APlayerController* Player);
	//
	// Unlock Lobby
	// Host only. Restores the join settings saved when the lobby was locked.
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Lock")
	bool UnlockSession(APlayerController* Player);

	// Getter Methods
	//
	// Locked State
	UFUNCTION(BlueprintPure, Category = "Lobby|Session|Lock")
	bool IsSessionLocked() const
	{
		return bLocked;
	}
	//
	// Update State
	bool IsUpdating() const
	{
		return bUpdatePending;
	}

  private:
	// Lock Helper Methods
	//
	// Request Lock Update
	bool RequestLock(APlayerController* Player, bool bLock);
	//
	// Update Complete Callback
	void OnUpdateSessionComplete(FName SessionName, bool bWasSuccessful);
	//
	// Login Gate
	void OnGameModePreLogin(AGameModeBase* GameMode, const FUniqueNetIdRepl& NewPlayer, FString& ErrorMessage);
	//
	// Lock Reset
	void OnPostLoadMap(UWorld* LoadedWorld);

	// Properties
  public:
	// Lock Complete
	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session|Lock")
	FOnLobbyLockCompleted OnLobbyLockCompleted;

  private:
	// Lock Properties
	//
	// Locked State
	// Set when the request starts, so the login gate closes before Steam confirms the update.
	bool bLocked = false;
	//
	// Update Pending
	bool bUpdatePending = false;
	//
	// Locked State Before Request
	bool bLockedBeforeRequest = false;
	//
	// Join Settings Saved By Lock
	bool bSavedShouldAdvertise = true;
	bool bSavedAllowInvites = true;
	bool bSavedAllowJoinInProgress = true;
	bool bSavedAllowJoinViaPresence = true;

	// Handle Properties
	//
	// Update Complete Handle
	FDelegateHandle UpdateCompleteHandle;
	//
	// Pre Login Handle
	FDelegateHandle PreLoginHandle;
	//
	// Post Load Map Handle
	FDelegateHandle PostLoadMapHandle;
};
