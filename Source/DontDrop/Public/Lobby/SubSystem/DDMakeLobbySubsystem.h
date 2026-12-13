// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// UHT include
#include "DDMakeLobbySubsystem.generated.h"

// Delegate
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLobbyCreateCompleted, bool, bSuccess);

UCLASS()
class DONTDROP_API UDDMakeLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methods
  public:
	// Lobby Methods
	//
	// Make Lobby. Advertises the DD filter, room name and player count (UDDLobbySettings keys).
	// bOpenListenLevel false leaves the travel to the caller (see OpenListenLevel).
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Make")
	bool MakeLobby(APlayerController* Player, int32 MaxPlayers = 6, const FString& RoomName = TEXT(""), bool bOpenListenLevel = true);
	//
	// Open the lobby level (UDDLobbySettings::LobbyLevel, current map if unset) as a listen server.
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Make")
	bool OpenListenLevel();
	//
	// Request in progress
	bool IsMaking() const { return AdvancedSessionProxy != nullptr; }

  protected:
	// Make Callback Methods
	//
	// Success Callback
	UFUNCTION()
	void OnAdvancedSessionSuccess();
	//
	// Failure Callback
	UFUNCTION()
	void OnAdvancedSessionFailure();

	// Properties
  public:
	// Make Complete
	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session|Make")
	FOnLobbyCreateCompleted OnLobbyCreateCompleted;

  protected:
	// Make Properties
	//
	// Advanced Sessions Proxy
	UPROPERTY()
	TObjectPtr<UObject> AdvancedSessionProxy;
	//
	// Travel after success
	bool bOpenAfterCreate = true;
};
