// 26/12/10 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// UHT include
#include "DDHideLobbySubsystem.generated.h"

// Delegate
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLobbyHideCompleted, bool, bSuccess, bool, bHidden);

UCLASS()
class DONTDROP_API UDDHideLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methods
  public:
	// Subsystem Methods
	//
	// Initialize
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// Lobby Methods
	//
	// Hide Lobby
	// Host only. Removes the lobby from public search. Invites and friend list joins keep working.
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Hide")
	bool HideSession(APlayerController* Player);
	//
	// Show Lobby
	// Host only. Lists the lobby in public search again.
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Hide")
	bool ShowSession(APlayerController* Player);

	// Getter Methods
	//
	// Hidden State
	UFUNCTION(BlueprintPure, Category = "Lobby|Session|Hide")
	bool IsSessionHidden() const;
	//
	// Update State
	bool IsUpdating() const
	{
		return bUpdatePending;
	}

  private:
	// Hide Helper Methods
	//
	// Request Visibility Update
	bool RequestVisibility(APlayerController* Player, bool bHide);
	//
	// Update Complete Callback
	void OnUpdateSessionComplete(FName SessionName, bool bWasSuccessful);

	// Properties
  public:
	// Hide Complete
	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session|Hide")
	FOnLobbyHideCompleted OnLobbyHideCompleted;

  private:
	// Hide Properties
	//
	// Update Pending
	bool bUpdatePending = false;
	//
	// Requested Hidden State
	bool bRequestedHidden = false;
	//
	// Update Complete Handle
	FDelegateHandle UpdateCompleteHandle;
};
