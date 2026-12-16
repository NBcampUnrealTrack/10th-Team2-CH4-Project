// 26/12/09 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// UHT include
#include "DDCloseLobbySubsystem.generated.h"

// Delegate
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLobbyCloseCompleted, bool, bSuccess);

UCLASS()
class DONTDROP_API UDDCloseLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methods
  public:
	// Lobby Methods
	//
	// Close Lobby
	// Host only. bReturnToMainMenu = false only releases the session, for flows that travel elsewhere right after.
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Close")
	bool CloseSession(APlayerController* Player, bool bReturnToMainMenu = true);

	// Getter Methods
	//
	// Host State
	// The session decides when there is one. Without a session, a listen server still counts as the host.
	UFUNCTION(BlueprintPure, Category = "Lobby|Session|Close")
	bool IsHostingSession() const;

  protected:
	// Close Callback Methods
	//
	// Success Callback
	UFUNCTION()
	void OnCloseSessionSuccess();
	//
	// Failure Callback
	UFUNCTION()
	void OnCloseSessionFailure();

  private:
	// Close Helper Methods
	//
	// Finish Close
	void FinishClose(bool bSuccess);

	// Properties
  public:
	// Close Complete
	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session|Close")
	FOnLobbyCloseCompleted OnLobbyCloseCompleted;

  protected:
	// Close Properties
	//
	// Close Proxy
	UPROPERTY()
	TObjectPtr<UObject> CloseSessionProxy;
	//
	// Return To Main Menu After Close
	bool bReturnAfterClose = false;
};
