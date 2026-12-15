// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// UHT include
#include "DDJoinLobbySubsystem.generated.h"

// Forward Declare
struct FBlueprintSessionResult;

// Delegate
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLobbyJoinCompleted, bool, bSuccess);

UCLASS()
class DONTDROP_API UDDJoinLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methods
  public:
	// Lobby Methods
	//
	// Join Lobby By Search Index
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session|Join")
	bool JoinSession(APlayerController* Player, int32 SessionIndex);
	//
	// Join Lobby By Result
	// Shared join path for a search result or an accepted invite.
	bool JoinSessionResult(APlayerController* Player, const FBlueprintSessionResult& Result);

	// Getter Methods
	//
	// Join State
	bool IsJoining() const
	{
		return JoinSessionProxy != nullptr;
	}

  protected:
	// Join Callback Methods
	//
	// Success Callback
	UFUNCTION()
	void OnJoinSessionSuccess();
	//
	// Failure Callback
	UFUNCTION()
	void OnJoinSessionFailure();

	// Properties
  public:
	// Join Complete
	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session|Join")
	FOnLobbyJoinCompleted OnLobbyJoinCompleted;

  protected:
	// Join Properties
	//
	// Join Proxy
	UPROPERTY()
	TObjectPtr<UObject> JoinSessionProxy;
};
