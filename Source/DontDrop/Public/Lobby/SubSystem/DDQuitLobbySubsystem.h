// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// UHT include
#include "DDQuitLobbySubsystem.generated.h"

// Delegate
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLobbyLeaveCompleted, bool, bSuccess);

UCLASS()
class DONTDROP_API UDDQuitLobbySubsystem : public UGameInstanceSubsystem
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
	// Leave Lobby
	// Guest only. bReturnToMainMenu = false only releases the session, for flows that travel elsewhere right after.
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Quit")
	bool LeaveSession(APlayerController* Player, bool bReturnToMainMenu = true);

  protected:
	// Leave Callback Methods
	//
	// Success Callback
	UFUNCTION()
	void OnLeaveSessionSuccess();
	//
	// Failure Callback
	UFUNCTION()
	void OnLeaveSessionFailure();

  private:
	// Leave Helper Methods
	//
	// Finish Leave
	void FinishLeave(bool bSuccess);
	//
	// Stale Session Cleanup
	void OnPostLoadMap(UWorld* LoadedWorld);

	// Properties
  public:
	// Leave Complete
	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session|Quit")
	FOnLobbyLeaveCompleted OnLobbyLeaveCompleted;

  protected:
	// Leave Properties
	//
	// Leave Proxy
	UPROPERTY()
	TObjectPtr<UObject> LeaveSessionProxy;
	//
	// Return To Main Menu After Leave
	bool bReturnAfterLeave = false;

  private:
	// Map Load Properties
	//
	// Post Load Map Handle
	FDelegateHandle PostLoadMapHandle;
};
