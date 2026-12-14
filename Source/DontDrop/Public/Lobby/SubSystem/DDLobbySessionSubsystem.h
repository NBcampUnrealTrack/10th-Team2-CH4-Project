// 26/12/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// Online include
#include "FindSessionsCallbackProxy.h"

// Engine include
#include "Engine/EngineBaseTypes.h"

// Type include
#include "Lobby/Enums/DDLobbyEnums.h"

// UHT include
#include "DDLobbySessionSubsystem.generated.h"

class APlayerController;
class UDDGameInstance;
class UNetDriver;

// Same signatures as UDDGameInstance's session delegates, so UI handlers can be rebound unchanged.
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDDLobbySessionCreated, bool /*bSuccess*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnDDLobbySessionsFound, bool /*bSuccess*/, const TArray<FBlueprintSessionResult>& /*Results*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDDLobbySessionJoined, bool /*bSuccess*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDDLobbyConnectFailed, EFailConnect /*Reason*/);

// Entry point the UI calls for sessions. Replaces UDDGameInstance::Request* and the BP session graph
// (BP_DDGameInstance) with the Make/Find/Join/Quit/Close subsystems.
// Only requests started here are reported here; debug commands that call the subsystems directly are ignored.
// UDDLobbySettings::bUseLobbySessions = false forwards to UDDGameInstance (BP session graph) instead.
UCLASS()
class DONTDROP_API UDDLobbySessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methods
public:
	// Subsystem Methods
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Request Methods (local player)
	//
	// Create a lobby, then open the lobby level as a listen server.
	bool RequestCreateSession(const FString& RoomName);
	//
	// Public and friend DD lobbies, duplicates removed.
	bool RequestFindSessions();
	//
	// Join a search result. The join travels to the host on success.
	bool RequestJoinSession(const FBlueprintSessionResult& SessionResult);
	//
	// Host: close the lobby for everyone. Guest: leave. Both return to the main menu.
	bool RequestLeaveSession();
	//
	// Ignore results that arrive after this call. A created lobby is closed again.
	void CancelPendingRequest();
	//
	// Request state
	bool IsRequestPending() const { return bCreatePending || bFindPending || bJoinPending; }

	// Properties
public:
	FOnDDLobbySessionCreated OnCreateSessionComplete;
	FOnDDLobbySessionsFound OnFindSessionsComplete;
	FOnDDLobbySessionJoined OnJoinSessionComplete;
	//
	// Connection lost, travel failed or the host refused the join (full, locked, started).
	FOnDDLobbyConnectFailed OnConnectFailed;

	// Methods
private:
	// Subsystem Callbacks
	UFUNCTION()
	void HandleCreateCompleted(bool bSuccess);

	UFUNCTION()
	void HandleFindCompleted(bool bSuccess, const TArray<FBlueprintSessionResult>& Results);

	UFUNCTION()
	void HandleJoinCompleted(bool bSuccess);

	// Engine Callbacks
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);

	// Helpers
	UDDGameInstance* GetSystemGameInstance() const;
	APlayerController* GetLocalPlayerController() const;
	bool IsOwnWorld(const UWorld* World) const;

	// Properties
private:
	bool bRequestCancelled = false;
	bool bCreatePending = false;
	bool bFindPending = false;
	bool bJoinPending = false;

	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
	FDelegateHandle SystemCreateHandle;
	FDelegateHandle SystemFindHandle;
	FDelegateHandle SystemJoinHandle;
};
