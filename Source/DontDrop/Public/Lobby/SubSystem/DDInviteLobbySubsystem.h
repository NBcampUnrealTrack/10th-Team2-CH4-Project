// 26/12/07 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// Online include
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"

// UHT include
#include "DDInviteLobbySubsystem.generated.h"

UCLASS()
class DONTDROP_API UDDInviteLobbySubsystem : public UGameInstanceSubsystem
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

	// Invite Methods
	//
	// Show Steam Invite Overlay
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Invite")
	bool ShowSteamInviteUI(APlayerController* Player);

  private:
	// Invite Flow Methods
	//
	// Invite Accepted
	void OnInviteAccepted(bool bSuccess, int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult);
	//
	// Join Invited Lobby
	void JoinInvitedSession();

	// Invite Callback Methods
	//
	// Previous Session Left Callback
	UFUNCTION()
	void OnPreviousSessionLeft(bool bSuccess);
	//
	// Invited Session Joined Callback
	UFUNCTION()
	void OnInvitedSessionJoined(bool bSuccess);

	// Properties
	//
	// Session Interface
	IOnlineSessionPtr Sessions;
	//
	// Invite Accepted Handle
	FDelegateHandle InviteAcceptedHandle;
	//
	// Invited Local Player
	TWeakObjectPtr<ULocalPlayer> InvitedPlayer;
	//
	// Pending Invite
	TOptional<FOnlineSessionSearchResult> PendingInvite;
};
